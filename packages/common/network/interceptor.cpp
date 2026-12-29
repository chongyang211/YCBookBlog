// 通用网络库 —— 内置拦截器实现 + 责任链推进

#include "network/interceptor.h"

// ostringstream 拼日志字符串；this_thread 用于重试退避休眠
#include <sstream>
#include <thread>

namespace http {

// 枚举转标准 HTTP 方法名：日志打印与签名计算都依赖它，保证全库拼写统一
const char* MethodToString(Method m) {
  switch (m) {
    case Method::kGet:    return "GET";
    case Method::kPost:   return "POST";
    case Method::kPut:    return "PUT";
    case Method::kDelete: return "DELETE";
    case Method::kPatch:  return "PATCH";
  }
  return "UNKNOWN";
}

// 责任链的核心推进逻辑（经典手法：递归 Proceed）。
// 每次调用都构造一个 index+1 的新 Chain 交给下一个拦截器，链像函数调用栈
// 一样逐层深入，响应再逐层返回，每一层都有机会改写请求与响应。
Response Chain::Proceed(Request request) {
  // 已越过最后一个拦截器：到达链末端，执行真实网络请求（executor 即 SendWithCpr）
  if (index_ >= interceptors_.size()) {
    return executor_ ? executor_(request) : Response{};
  }
  // 构造"下一环"：请求换成（可能被改写过的）request，位置前进一格
  Chain next(request, interceptors_, index_ + 1, executor_);
  // 把控制权交给当前拦截器，它内部再调 next.Proceed() 继续深入
  return interceptors_[index_]->Intercept(next);
}

namespace interceptor {

namespace {

// 仅用标准库拼接日志（避免引入 fmt 等额外依赖）
// 参数：method 方法名，url 请求地址，status 状态码（0 表示网络失败），
//       elapsed_ms 耗时，body_size 响应体字节数，error 网络层错误
std::string Join(const std::string& method, const std::string& url, int32_t status,
                 long elapsed_ms, size_t body_size, const std::string& error) {
  // 用流拼接，避免多次字符串加法拷贝
  std::ostringstream oss;
  // 第一段：方法 + URL，必有
  oss << method << " " << url;
  // 只有收到响应才有状态码
  if (status > 0) oss << " status=" << status;
  // 耗时与响应体大小
  oss << " elapsed=" << elapsed_ms << "ms size=" << body_size;
  // 网络失败时附错误信息
  if (!error.empty()) oss << " error=" << error;
  return oss.str();
}

}  // namespace

// 日志拦截器：包一层 Proceed，前后各打一条日志，天然能统计下游全链路耗时。
// 在调用方线程执行（同步 Send 时），不额外加锁。
Response LoggingInterceptor::Intercept(Chain& chain) {
  // 只读当前请求
  const Request& req = chain.request();
  // 请求日志：方法 + URL
  if (logger_) logger_("[http] -> " + std::string(MethodToString(req.method)) + " " + req.url);

  // 计时起点：steady_clock 是单调时钟，不受系统时间跳变影响（计时标准手法）
  auto start = std::chrono::steady_clock::now();
  // 放行到下游（鉴权/签名/真实发送），同步等待结果
  Response resp = chain.Proceed();
  // 下游全链路耗时（毫秒）
  long elapsed = static_cast<long>(
      std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - start)
          .count());

  // 响应日志：含状态码、耗时、响应体大小，失败附错误信息
  if (logger_) {
    logger_("[http] <- " + Join(MethodToString(req.method), req.url, resp.status_code, elapsed,
                                resp.body.size(), resp.error));
  }
  // 原样上抛，日志拦截器不改写响应
  return resp;
}

// 公共 Header 拦截器：把配置好的键值合并进请求头
Response HeaderInterceptor::Intercept(Chain& chain) {
  Request req = chain.request();              // 拷一份，避免污染上游调用方持有的 Request
  // 同名键以拦截器配置覆盖
  for (const auto& [k, v] : headers_) req.headers[k] = v;
  // 带改写后的请求继续深入
  return chain.Proceed(req);
}

// Bearer 鉴权拦截器：固定写 Authorization 头
Response BearerAuthInterceptor::Intercept(Chain& chain) {
  Request req = chain.request();
  // 标准 Bearer 方案格式
  req.headers["Authorization"] = "Bearer " + token_;
  return chain.Proceed(req);
}

// 重试拦截器：只兜"网络失败"与"5xx"两类瞬时故障，4xx 属调用方错误不重试。
// 每次重试都从 Proceed 重新走下游链，所以对链上更外层的拦截器完全透明。
Response RetryInterceptor::Intercept(Chain& chain) {
  Response resp;
  // attempt 从 1 计到 max_attempts（总尝试次数，1 即不重试）
  for (int attempt = 1; attempt <= policy_.max_attempts; attempt++) {
    // 放行到下游（真实发送在链末端）
    resp = chain.Proceed();
    // 重试条件：网络层失败，或开启 5xx 重试且状态码 >= 500
    bool should_retry = resp.NetworkFailed() || (policy_.retry_on_5xx && resp.status_code >= 500);
    // 成功/不可重试/次数用尽
    if (!should_retry || attempt == policy_.max_attempts) return resp;

    // 指数退避：delay = base * 2^(attempt-1)，即 200/400/800... 经典手法
    long delay = policy_.base_delay.count() * (1 << (attempt - 1));  // 200/400/800...
    // 封顶，避免退避爆炸
    if (delay > policy_.max_delay_ms) delay = policy_.max_delay_ms;
    // 当前调用线程休眠等待
    std::this_thread::sleep_for(std::chrono::milliseconds(delay));
  }
  // 循环兜底返回（逻辑上不可达）
  return resp;
}

// 签名拦截器：调 signer 计算 (method, path, body) 摘要写入指定 header
Response SigningInterceptor::Intercept(Chain& chain) {
  Request req = chain.request();
  // 用原始 path（而非完整 URL）参与签名，与服务端约定保持一致
  req.headers[header_] = signer_(MethodToString(req.method), req.path, req.body);
  return chain.Proceed(req);
}

}  // namespace interceptor
}  // namespace http

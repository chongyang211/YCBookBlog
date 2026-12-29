// 通用网络库 —— 基础定义层：Method / Request / Response / 重试策略 / 拦截器接口。
//
// 这一层不含任何传输实现（不绑定 cpr/curl），只定义"数据契约 + 拦截点"，
// 因此上层可以替换传输实现，拦截器也能独立单测。
//
// 设计参考：
//   OkHttp  —— 拦截器（Interceptor）责任链，横切关注可插拔
//   Retrofit—— Response<T> 泛型响应，业务结构体直出
//   axios   —— 实例级默认配置 + 链式请求构造

#pragma once

// 标准库依赖：时长、回调、容器、智能指针、可选值，都是基础设施
#include <chrono>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace http {

// HTTP 方法枚举：覆盖常用的五种，传输层据此选择 curl 对应的动词
enum class Method { kGet, kPost, kPut, kDelete, kPatch };

// 查询参数：用 vector 保序（map 会按键重排，丢失请求书写顺序）
using Query = std::vector<std::pair<std::string, std::string>>;
// 请求/响应头：键值对，内部按键排序便于查找与去重
using Headers = std::map<std::string, std::string>;
// multipart 字段：<字段名, 本地文件路径>
using MultipartParts = std::vector<std::pair<std::string, std::string>>;

// 方法转字符串：日志与签名计算使用，实现在 interceptor.cpp
const char* MethodToString(Method m);

/** @brief 请求描述（拦截器可读写它） */
struct Request {
  Method method = Method::kGet;
  std::string url;            // 完整 URL（base_url + path + query）
  std::string path;           // 原始路径（签名类拦截器按 path 计算摘要时使用）
  // 查询参数，vector 保序，发送前拼接进 URL
  Query query;
  // 请求头键值对
  Headers headers;
  // 请求体，非 multipart 请求使用
  std::string body;
  std::string content_type;   // 为空表示无 body
  MultipartParts multipart;   // 非空则按 multipart/form-data 发送（文件上传）
  // 整体请求超时
  std::chrono::milliseconds timeout{std::chrono::seconds(15)};
  // TCP 建连超时
  std::chrono::milliseconds connect_timeout{std::chrono::seconds(5)};
  // 是否校验服务端 SSL 证书
  bool verify_ssl = true;
  // 是否自动跟随 3xx 重定向
  bool follow_redirects = true;
};

/** @brief 统一响应（原始层） */
struct Response {
  int32_t status_code = 0;   // 网络失败为 0
  std::string body;
  Headers headers;           // 响应头
  // 重定向后的最终 URL
  std::string final_url;
  std::string error;         // 网络层错误信息
  // 请求总耗时（毫秒）
  long elapsed_ms = 0;

  // 2xx 且无错误才算业务意义上的成功
  bool Ok() const { return error.empty() && status_code >= 200 && status_code < 300; }
  // 网络层失败（建连失败/超时/DNS 等），与 HTTP 4xx/5xx 区分
  bool NetworkFailed() const { return !error.empty(); }
};

/**
 * @brief 泛型响应（Retrofit 风格）
 *
 * T 需提供 static T FromJson(const nlohmann::json&)
 */
template <typename T>
struct ResponseT {
  // HTTP 状态码，网络失败为 0
  int32_t status_code = 0;
  std::optional<T> data;      // 解析成功时有值
  std::string raw_body;       // 原始响应体（排错用）
  std::string error;          // 网络/HTTP/解析错误
  // HTTP 200 但 FromJson 抛异常
  bool parse_failed = false;

  // 有 data 才算成功，状态码不代表解析成功
  bool IsSuccess() const { return data.has_value(); }
  // 取解析后的业务对象（须先判 IsSuccess）
  const T& Data() const { return *data; }
};

/** @brief 重试策略：仅对“网络失败或 5xx”重试，4xx 是调用方的错，不重试 */
struct RetryPolicy {
  int max_attempts = 1;                                  // 总尝试次数（1 = 不重试）
  std::chrono::milliseconds base_delay{200};             // 首次退避
  int max_delay_ms = 3000;                               // 退避上限（指数增长封顶）
  bool retry_on_5xx = true;                              // 5xx 是否重试
};

/** @brief 可插拔日志（不注入则静默，避免强耦合日志库） */
using Logger = std::function<void(const std::string&)>;

class Chain;

/**
 * @brief 拦截器接口（OkHttp 风格）
 *
 * 典型用途：日志、鉴权、签名、重试、埋点、mock。
 * 处理原则：
 *   - 想改请求：修改 chain.request() 后 Proceed（或构造新 Request 传入）
 *   - 想短路：不调用 Proceed，直接返回 Response（如缓存命中/mock）
 *   - 想改响应：Proceed 之后修改返回的 Response
 */
class Interceptor {
 public:
  // 多态基类必须有虚析构，保证派生类正确释放
  virtual ~Interceptor() = default;
  // 核心处理函数：拿到 Chain 即可改请求、放行或短路返回
  virtual Response Intercept(Chain& chain) = 0;
};
// 统一用 shared_ptr 管理（拦截器可能在多条链上共享）
using InterceptorPtr = std::shared_ptr<Interceptor>;

/**
 * @brief 拦截器责任链：index 递增，走到末尾执行真实网络请求
 *
 * Chain 本身是不可变的"游标"：每次 Proceed 都生成 index+1 的新 Chain，
 * 天然避免拦截器之间互相干扰，也便于重试时从头再走一遍下游。
 */
class Chain {
 public:
  // 构造：持有请求快照、全量拦截器表、当前位置与链末端执行器
  Chain(Request request, std::vector<InterceptorPtr> interceptors, size_t index,
        std::function<Response(const Request&)> executor)
      : request_(std::move(request)),
        interceptors_(std::move(interceptors)),
        index_(index),
        executor_(std::move(executor)) {}

  // 读写当前请求：写它再 Proceed 即实现"改请求"
  Request& request() { return request_; }
  const Request& request() const { return request_; }

  /** @brief 交给下一个拦截器；已是最后一个则发起真实请求 */
  Response Proceed() { return Proceed(request_); }

  /** @brief 用修改后的请求继续（拦截器改写 request 时使用） */
  Response Proceed(Request request);

 private:
  // 本环携带的请求（可能已被上游改写）
  Request request_;
  // 全量拦截器表（与所有环共享）
  std::vector<InterceptorPtr> interceptors_;
  // 下一个要执行的拦截器下标
  size_t index_;
  // 链末端：真实发送函数
  std::function<Response(const Request&)> executor_;
};

}  // namespace http

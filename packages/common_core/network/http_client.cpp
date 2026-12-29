// 通用网络库 —— HTTP 客户端实现（链式构造 + 拦截器链 + cpr 执行）

#include "network/http_client.h"

// 标准库：定长数组（共享锁表）、文件流（下载落盘）、互斥锁、移动语义工具
#include <array>
#include <fstream>
#include <mutex>
#include <utility>

// cpr 是 libcurl 的现代 C++ 封装，负责真正的传输；interceptor 提供责任链
#include "cpr/cpr.h"
#include "network/interceptor.h"

namespace http {
namespace {

// curl share：跨 Session 复用 DNS 缓存 / SSL 会话 / TCP 连接，显著提升短连接性能。
// 只共享安全的三类（DNS / SSL session / 连接池），并用锁保护 curl 对 share 的并发访问。
// 经典手法：Meyers 单例，进程内全局一份，首次调用 Instance() 时才构造。
class CurlShare {
 public:
  // 全局唯一入口：函数内 static 保证只初始化一次且线程安全（C++11 魔术静态）
  static CurlShare& Instance() {
    static CurlShare inst;
    return inst;
  }
  // 拿到裸 share 句柄，供每个 curl easy 句柄挂载（CURLOPT_SHARE）
  CURLSH* handle() { return share_; }

 private:
  CurlShare() {
    // 进程级 curl 初始化，整个程序只应调用一次
    curl_global_init(CURL_GLOBAL_DEFAULT);
    // 创建 share 对象，并声明要跨请求共享的三类数据
    share_ = curl_share_init();
    // 共享 DNS 缓存
    curl_share_setopt(share_, CURLSHOPT_SHARE, CURL_LOCK_DATA_DNS);
    // 共享 SSL 会话（省握手）
    curl_share_setopt(share_, CURLSHOPT_SHARE, CURL_LOCK_DATA_SSL_SESSION);
    // 共享连接池（省建连）
    curl_share_setopt(share_, CURLSHOPT_SHARE, CURL_LOCK_DATA_CONNECT);
    // 注册锁回调：多线程并发读写共享数据时，由 curl 回调这里的加/解锁
    curl_share_setopt(share_, CURLSHOPT_LOCKFUNC, &CurlShare::Lock);
    curl_share_setopt(share_, CURLSHOPT_UNLOCKFUNC, &CurlShare::Unlock);
  }
  // 程序退出（静态对象析构）时清理 share 与全局状态
  ~CurlShare() {
    curl_share_cleanup(share_);
    curl_global_cleanup();
  }
  // 单例禁止拷贝：share 句柄全局只有一份，拷贝没有意义
  CurlShare(const CurlShare&) = delete;
  CurlShare& operator=(const CurlShare&) = delete;

  // curl 访问共享数据前回调：按数据类别取对应的锁加锁
  static void Lock(CURL*, curl_lock_data data, curl_lock_access, void*) { mutexes_[data].lock(); }
  // curl 访问结束后回调解锁，与 Lock 必须成对
  static void Unlock(CURL*, curl_lock_data data, curl_lock_access, void*) {
    mutexes_[data].unlock();
  }

  CURLSH* share_ = nullptr;
  // 每类共享数据一把锁（数组下标即 curl_lock_data 枚举值）
  static std::array<std::mutex, CURL_LOCK_DATA_LAST> mutexes_;
};
// 静态成员的类外定义，值初始化（全部默认构造）
std::array<std::mutex, CURL_LOCK_DATA_LAST> CurlShare::mutexes_{};

// cpr::Response → 统一 Response
// 做一次字段映射，让上层只认自己的类型
Response ToResponse(const cpr::Response& r) {
  Response ret;
  // HTTP 状态码
  ret.status_code = r.status_code;
  // 响应体
  ret.body = r.text;
  // 最终 URL（重定向后）
  ret.final_url = r.url.str();
  // 耗时（秒转毫秒由 cpr 保证）
  ret.elapsed_ms = static_cast<long>(r.elapsed);
  // cpr 的 error 是 optional：有值即网络层失败，message 为空时退化为错误码
  if (r.error) {
    ret.error = r.error.message.empty()
                    ? ("curl error code: " + std::to_string(static_cast<int>(r.error.code)))
                    : r.error.message;
  }
  // 响应头逐条搬进统一 Headers 结构
  for (const auto& [k, v] : r.header) ret.headers[k] = v;
  return ret;
}

// 用 cpr 真正发一次请求（拦截器链的终点）
// Chain 的 executor 最终调到这里
Response SendWithCpr(const Request& req) {
  // 一次请求一个 Session，curl 句柄随其 RAII 生命周期创建销毁
  cpr::Session session;
  // 目标 URL
  session.SetUrl(cpr::Url{req.url});
  // 整体超时
  session.SetTimeout(req.timeout);
  // 建连超时
  session.SetConnectTimeout(req.connect_timeout);
  // 证书校验开关
  session.SetOption(cpr::VerifySsl{req.verify_ssl});
  // 重定向：跟随则最多 3 跳，不跟随则 0 跳（cpr 用最大跳数表达开关）
  session.SetRedirect(cpr::Redirect{req.follow_redirects ? 3L : 0L});

  // 把统一 Headers 转成 cpr 的头容器
  cpr::Header hdr{req.headers.begin(), req.headers.end()};
  // 显式设置的 content_type 优先（会覆盖 headers 里已有的同名项）
  if (!req.content_type.empty()) hdr["Content-Type"] = req.content_type;
  session.SetHeader(hdr);

  if (!req.multipart.empty()) {
    // cpr::Multipart 只有 initializer_list 构造，但 parts 是 public 成员：
    // 用首个 part 初始化，其余 emplace_back，从而支持任意数量的文件字段
    cpr::Multipart mp{{req.multipart.front().first, cpr::File{req.multipart.front().second}}};
    for (size_t i = 1; i < req.multipart.size(); i++) {
      mp.parts.emplace_back(req.multipart[i].first, cpr::File{req.multipart[i].second});
    }
    // 移动语义：把拼好的 multipart 交给 session，避免整块拷贝
    session.SetMultipart(std::move(mp));
  } else if (!req.body.empty()) {
    // 普通 body：有内容才设置（GET 等通常没有）
    session.SetBody(cpr::Body{req.body});
  }

  // 复用 DNS/SSL/连接
  // 把全局 share 挂到本次请求的 curl easy 句柄上
  curl_easy_setopt(session.GetCurlHolder()->handle, CURLOPT_SHARE, CurlShare::Instance().handle());

  // 按 Method 枚举分发到 cpr 对应的动词方法
  switch (req.method) {
    case Method::kGet:    return ToResponse(session.Get());
    case Method::kPost:   return ToResponse(session.Post());
    case Method::kPut:    return ToResponse(session.Put());
    case Method::kDelete: return ToResponse(session.Delete());
    case Method::kPatch:  return ToResponse(session.Patch());
  }
  // 未知方法（理论不可达）：返回空 Response
  return Response{};
}

}  // namespace

// ---------- HttpClient ----------

// 构造：保存 baseURL 与配置，按配置装配内置拦截器
HttpClient::HttpClient(std::string base_url, ClientConfig cfg)
    : base_url_(std::move(base_url)), cfg_(cfg) {
  // 内置拦截器按推荐顺序装配：日志 → 重试（公共 header 在 Execute 中合并）
  // 开了日志开关且给了日志回调，才加日志拦截器
  if (cfg_.enable_logging && cfg_.logger) {
    interceptors_.push_back(std::make_shared<interceptor::LoggingInterceptor>(cfg_.logger));
  }
  // 配置了重试（总次数 > 1）才加重试拦截器
  if (cfg_.retry.max_attempts > 1) {
    interceptors_.push_back(std::make_shared<interceptor::RetryInterceptor>(cfg_.retry));
  }
}

// 拼 URL：path 已是完整 URL 则原样返回；否则去掉 base 尾部多余的 /、
// 保证 path 以 / 开头后拼接，避免出现 "basepath" 或 "base//path"
std::string HttpClient::BuildUrl(const std::string& base_url, const std::string& path) {
  // rfind(...,0)==0 即"以某串开头"的前缀判断手法
  if (path.rfind("http://", 0) == 0 || path.rfind("https://", 0) == 0) return path;
  std::string base = base_url;
  // 去掉 base 尾部所有 /
  while (!base.empty() && base.back() == '/') base.pop_back();
  // path 补上 /
  std::string p = path.empty() ? "" : (path.front() == '/' ? path : "/" + path);
  return base + p;
}

// 查询参数序列化：k=v 用 & 连接，键值都做 URL 编码（防止 & = 空格等破坏结构）
std::string HttpClient::BuildQueryString(const Query& query) {
  std::string qs;
  for (const auto& [k, v] : query) {
    // 第二个参数起补分隔符
    if (!qs.empty()) qs += "&";
    // 编码后拼接
    qs += cpr::util::urlEncode(k) + "=" + cpr::util::urlEncode(v);
  }
  return qs;
}

// 请求执行总入口：补默认值 → 拼 query → 合并默认 header → 组链发送。
// 拦截器与 SendWithCpr 都从这里串起来，同步/异步最终都收敛到本函数。
Response HttpClient::Execute(Request request) {
  // 补全默认配置
  // 请求级未设置（为 0）才用 client 级默认值
  if (request.timeout.count() == 0) request.timeout = cfg_.timeout;
  if (request.connect_timeout.count() == 0) request.connect_timeout = cfg_.connect_timeout;

  // 查询串拼接到 URL（拦截器可继续改写 request）
  if (!request.query.empty()) {
    // 已有 ? 用 & 追加，否则用 ? 开头
    std::string sep = (request.url.find('?') == std::string::npos) ? "?" : "&";
    request.url += sep + BuildQueryString(request.query);
  }
  // 合并 client 级 header（请求级优先）
  // 已有同名键就不覆盖
  for (const auto& [k, v] : default_headers_) {
    if (request.headers.find(k) == request.headers.end()) request.headers[k] = v;
  }

  std::vector<InterceptorPtr> chain_copy = interceptors_;  // 快照，避免执行中被改
  // 组装责任链：index 从 0 开始，链末端 lambda 即真实发送（委托 SendWithCpr）
  Chain chain(request, chain_copy, 0, [](const Request& r) { return SendWithCpr(r); });
  // 从第一个拦截器开始推进整条链
  return chain.Proceed();
}

// 注册自定义拦截器：追加到链尾（先注册的先执行）
void HttpClient::AddInterceptor(InterceptorPtr interceptor) {
  interceptors_.emplace_back(std::move(interceptor));
}

// 清空拦截器（含内置的日志/重试）
void HttpClient::ClearInterceptors() { interceptors_.clear(); }

// 运行中改 baseURL，之后的新请求生效
void HttpClient::SetBaseUrl(const std::string& base_url) { base_url_ = base_url; }

// 设置全局默认 header
void HttpClient::SetDefaultHeader(const std::string& key, const std::string& value) {
  default_headers_[key] = value;
}

// 删除全局默认 header
void HttpClient::RemoveDefaultHeader(const std::string& key) { default_headers_.erase(key); }

// ---------- 链式入口 ----------

// 五个动词入口都只是构造 RequestBuilder，攒参数在 builder 上进行
RequestBuilder HttpClient::Get(const std::string& path) {
  return RequestBuilder(this, Method::kGet, path);
}
RequestBuilder HttpClient::Post(const std::string& path) {
  return RequestBuilder(this, Method::kPost, path);
}
RequestBuilder HttpClient::Put(const std::string& path) {
  return RequestBuilder(this, Method::kPut, path);
}
RequestBuilder HttpClient::Delete(const std::string& path) {
  return RequestBuilder(this, Method::kDelete, path);
}
RequestBuilder HttpClient::Patch(const std::string& path) {
  return RequestBuilder(this, Method::kPatch, path);
}

// ---------- 便捷同步接口 ----------
// 全部是"链式构造 + 立即 Send"的一行封装，兼容旧调用习惯

Response HttpClient::Get(const std::string& path, const Query& query, const Headers& headers) {
  return this->Get(path).Query(query).Headers(headers).Send();
}

Response HttpClient::Post(const std::string& path, const std::string& json_body,
                          const Headers& headers) {
  return Post(path).Json(json_body).Headers(headers).Send();
}

Response HttpClient::Post(const std::string& path, const std::string& body,
                          const std::string& content_type, const Headers& headers) {
  return Post(path).Body(body, content_type).Headers(headers).Send();
}

Response HttpClient::Put(const std::string& path, const std::string& json_body,
                         const Headers& headers) {
  return Put(path).Json(json_body).Headers(headers).Send();
}

Response HttpClient::Delete(const std::string& path, const Query& query, const Headers& headers) {
  return Delete(path).Query(query).Headers(headers).Send();
}

// 下载：不走拦截器链（避免日志拦截器把二进制体塞进日志），直接用 cpr 流式落盘
Response HttpClient::Download(const std::string& path, const std::string& file_path) {
  // 先以二进制方式打开目标文件，打不开直接失败返回
  std::ofstream fp(file_path, std::ios::binary);
  if (!fp.is_open()) return Response{0, "", {}, "", "open file failed: " + file_path, 0};

  // 手工组装请求（不走 RequestBuilder），沿用 client 级默认配置
  Request req;
  req.method = Method::kGet;
  req.path = path;
  req.url = BuildUrl(base_url_, path);
  req.timeout = cfg_.timeout;
  req.connect_timeout = cfg_.connect_timeout;
  req.verify_ssl = cfg_.verify_ssl;
  // 默认头照常带上
  for (const auto& [k, v] : default_headers_) req.headers[k] = v;

  cpr::Session session;
  session.SetUrl(cpr::Url{req.url});
  session.SetTimeout(req.timeout);
  session.SetOption(cpr::VerifySsl{req.verify_ssl});
  cpr::Header hdr{req.headers.begin(), req.headers.end()};
  session.SetHeader(hdr);
  // 同样挂全局 share，下载也吃到连接复用
  curl_easy_setopt(session.GetCurlHolder()->handle, CURLOPT_SHARE, CurlShare::Instance().handle());

  // 流式写入文件流，不占大块内存
  Response ret = ToResponse(session.Download(fp));
  fp.close();
  // 成功后 body 置为落盘路径（调用方约定）
  if (ret.Ok()) ret.body = file_path;  // 成功后 body 置为落盘路径
  return ret;
}

// 异步 GET：任务投到 cpr 线程池，完成后在 cpr 工作线程里回调（回调里勿直接改 UI）
void HttpClient::GetAsync(const std::string& path, const Query& query, const Headers& headers,
                          Callback cb) {
  // lambda 按值捕获参数与回调，复用同步 Get
  auto task = [this, path, query, headers, cb]() { cb(Get(path, query, headers)); };
  cpr::async(std::move(task));
}

// 异步 POST JSON：同 GetAsync 的套路
void HttpClient::PostAsync(const std::string& path, const std::string& json_body,
                           const Headers& headers, Callback cb) {
  auto task = [this, path, json_body, headers, cb]() { cb(Post(path, json_body, headers)); };
  cpr::async(std::move(task));
}

// ---------- RequestBuilder ----------

// 构造：记下发起方 client，并用 client 级默认值初始化请求，
// 之后 builder 上的每个 setter 都是"请求级覆盖"
RequestBuilder::RequestBuilder(HttpClient* client, Method method, std::string path)
    : client_(client) {
  req_.method = method;
  // 动词由入口方法（Get/Post...）决定
  req_.path = path;
  // 原始路径，供签名拦截器使用
  req_.url = HttpClient::BuildUrl(client_->base_url(), path);
  // 立刻拼好完整 URL
  req_.timeout = client_->config().timeout;
  // 以下抄 client 级默认配置
  req_.connect_timeout = client_->config().connect_timeout;
  req_.verify_ssl = client_->config().verify_ssl;
  req_.follow_redirects = client_->config().follow_redirects;
}

// 注意：参数类型写全限定 http::Query / http::Headers ——
// 类内成员函数同名（Query/Headers）会遮蔽命名空间里的类型别名，
// 直接写 Query/Headers 会被解析成成员函数名而编译失败。
RequestBuilder& RequestBuilder::Query(http::Query q) {
  // 整组替换查询参数
  req_.query = std::move(q);
  // 返回自身引用，支持链式调用
  return *this;
}
// 追加/覆盖单个请求头
RequestBuilder& RequestBuilder::Header(const std::string& key, const std::string& value) {
  req_.headers[key] = value;
  return *this;
}
// 批量合并请求头（同名键覆盖）
RequestBuilder& RequestBuilder::Headers(http::Headers h) {
  for (auto& [k, v] : h) req_.headers[k] = std::move(v);
  return *this;
}
// 设置请求体与 Content-Type
RequestBuilder& RequestBuilder::Body(const std::string& body, const std::string& content_type) {
  req_.body = body;
  req_.content_type = content_type;
  return *this;
}
// 快捷设置 JSON 体：等价于 Body(json_str, "application/json")
RequestBuilder& RequestBuilder::Json(const std::string& json_str) {
  return Body(json_str, "application/json");
}
// 设置 multipart 文件字段（上传场景）
RequestBuilder& RequestBuilder::Multipart(MultipartParts parts) {
  req_.multipart = std::move(parts);
  return *this;
}
// 请求级超时覆盖
RequestBuilder& RequestBuilder::Timeout(std::chrono::milliseconds t) {
  req_.timeout = t;
  return *this;
}
// 请求级建连超时覆盖
RequestBuilder& RequestBuilder::ConnectTimeout(std::chrono::milliseconds t) {
  req_.connect_timeout = t;
  return *this;
}
// 请求级证书校验开关
RequestBuilder& RequestBuilder::VerifySsl(bool on) {
  req_.verify_ssl = on;
  return *this;
}

// 同步发送：把攒好的请求交给 client 走拦截器链，阻塞直到拿到响应
Response RequestBuilder::Send() { return client_->Execute(req_); }

// 回调式异步：快照请求后在 cpr 工作线程执行，回调也在该线程触发
void RequestBuilder::SendAsync(std::function<void(Response)> cb) {
  Request snapshot = req_;  // 拷贝快照：builder 通常临时对象，异步执行时已析构
  HttpClient* client = client_;
  // 捕获快照与 client 指针，异步执行完整链路
  cpr::async([client, snapshot, cb]() mutable { cb(client->Execute(snapshot)); });
}

// future 式异步：packaged_task 桥接"结果在哪产生"与"在哪等待"两个线程
std::future<Response> RequestBuilder::SendAsync() {
  Request snapshot = req_;
  // 同上：拷贝快照避免悬空
  HttpClient* client = client_;
  // shared_ptr 包装：lambda 与 future 两侧都要持有它，延长生命周期
  auto task = std::make_shared<std::packaged_task<Response()>>(
      [client, snapshot]() mutable { return client->Execute(snapshot); });
  // 先取 future 供调用方等待
  std::future<Response> fut = task->get_future();
  // 投递到 cpr 线程池执行任务，结果自动写回 future
  cpr::async([task]() { (*task)(); });
  return fut;
}

}  // namespace http

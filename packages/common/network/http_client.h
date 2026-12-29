// 通用 HTTP 客户端 —— 传输层之上的"通用 HTTP 层"
//
// 一次请求的完整链路（从外到内）：
//   RequestBuilder（链式攒参数）
//     → HttpClient::Execute（组装 Request）
//       → Chain（拦截器责任链：日志 → 重试 → 鉴权/签名）
//         → 真实发送（cpr/curl，跨请求复用 DNS / SSL 会话 / TCP 连接）
//       ← Response 沿链回溯，每个拦截器都有机会改写
//     ← Response（或 Response<T>）
//
// 能力：
//   · 链式请求构造（requests/axios 风格）：client.Get("/x").Query(...).Header(...).Send()
//   · 拦截器责任链（OkHttp 风格）：日志/鉴权/签名/重试 可插拔
//   · Response<T> 泛型响应（Retrofit 风格）：业务结构体直出
//   · 跨请求复用 DNS/SSL 会话/连接（curl share，提升短连接性能）
//   · 同步 + 异步（回调 + std::future）
//
// 配置分两级：client 级（拦截器/超时/日志，全实例共享）+ request 级（链式覆盖）。

#pragma once

// 标准库：时长、future（异步）、智能指针（拦截器所有权）、字符串、容器
#include <chrono>
#include <future>
#include <memory>
#include <string>
#include <vector>

// 头文件只依赖基础定义层；传输实现（cpr/curl）只出现在 .cpp 里，保持接口干净
#include "network/http_defs.h"

namespace http {

/** @brief 客户端级配置（一个实例的所有请求共享） */
struct ClientConfig {
  // 默认整体超时
  std::chrono::milliseconds timeout{std::chrono::seconds(15)};
  // 默认建连超时
  std::chrono::milliseconds connect_timeout{std::chrono::seconds(5)};
  // 默认校验 SSL 证书
  bool verify_ssl = true;
  // 默认跟随重定向
  bool follow_redirects = true;
  RetryPolicy retry;                       // 默认不重试（max_attempts=1）
  Logger logger;                           // 为空则静默
  bool enable_logging = false;             // 快捷开关：自动加 LoggingInterceptor
};

class HttpClient;

/**
 * @brief 链式请求构造器（借鉴 requests/axios）
 *
 * 用法：
 *   auto r = client.Get("/v1/user").Query({{"id","1"}}).Header("X-A","b").Timeout(3s).Send();
 */
class RequestBuilder {
 public:
  // 记录发起方 client（Send 时要回调 Execute），并按 method/path 初始化请求
  RequestBuilder(HttpClient* client, Method method, std::string path);

  // 设置查询参数（整组替换）
  RequestBuilder& Query(Query q);
  // 追加单个请求头
  RequestBuilder& Header(const std::string& key, const std::string& value);
  // 批量追加请求头
  RequestBuilder& Headers(Headers h);
  // 设置请求体与类型
  RequestBuilder& Body(const std::string& body, const std::string& content_type = "application/json");
  // 快捷：JSON 请求体
  RequestBuilder& Json(const std::string& json_str);
  RequestBuilder& Multipart(MultipartParts parts);      // 文件上传
  // 请求级覆盖整体超时
  RequestBuilder& Timeout(std::chrono::milliseconds t);
  // 请求级覆盖建连超时
  RequestBuilder& ConnectTimeout(std::chrono::milliseconds t);
  // 请求级开关证书校验
  RequestBuilder& VerifySsl(bool on);

  /** @brief 同步发送（走完整拦截器链） */
  Response Send();

  /**
   * @brief 同步发送并反序列化为 T（T 需提供 static T FromJson(const nlohmann::json&)）
   */
  template <typename T>
  ResponseT<T> SendAs();

  /** @brief 异步发送，回调在 cpr 工作线程执行 */
  void SendAsync(std::function<void(Response)> cb);

  /** @brief 异步发送，返回 std::future（调用方自己决定何时等待） */
  std::future<Response> SendAsync();

 private:
  // 发起方客户端（非拥有指针，生命周期由调用方保证）
  HttpClient* client_ = nullptr;
  // 正在攒装的请求（每个 setter 都在改它）
  Request req_;
};

/**
 * @brief 通用 HTTP 客户端
 *
 * client 级：拦截器、超时、日志配置；
 * request 级：链式覆盖（Query/Header/Body/Timeout）。
 * 线程安全性：本类不加密锁，拦截器表与配置的修改、请求的发起
 * 需调用方自行串行化（当前项目均在主线程使用）。
 */
class HttpClient {
 public:
  // base_url 是所有相对路径的前缀；cfg 决定内置拦截器与默认超时等
  explicit HttpClient(std::string base_url, ClientConfig cfg = {});
  // 析构无特殊清理（curl 全局资源由 CurlShare 单例管理）
  ~HttpClient() = default;
  // 禁止拷贝：内部持有拦截器表与配置，拷贝语义不清晰，需要时传引用或指针
  HttpClient(const HttpClient&) = delete;
  HttpClient& operator=(const HttpClient&) = delete;

  // ---------- 链式入口 ----------
  // 每次调用返回一个独立的 RequestBuilder，攒完参数调 Send 真正发出去
  RequestBuilder Get(const std::string& path);
  RequestBuilder Post(const std::string& path);
  RequestBuilder Put(const std::string& path);
  RequestBuilder Delete(const std::string& path);
  RequestBuilder Patch(const std::string& path);

  // ---------- 拦截器 ----------
  // 顺序 = 执行顺序；建议：日志 → 重试 → 鉴权/签名 →（末尾为真实请求）
  void AddInterceptor(InterceptorPtr interceptor);
  // 清空全部拦截器（包括内置的日志/重试）
  void ClearInterceptors();

  // ---------- 配置 ----------
  // 改 baseURL（后续请求生效，不影响已在途的请求）
  void SetBaseUrl(const std::string& base_url);
  // 增改默认 header：请求级同名 header 会覆盖它
  void SetDefaultHeader(const std::string& key, const std::string& value);
  // 删除某个默认 header
  void RemoveDefaultHeader(const std::string& key);
  // 直接改 client 级配置（超时/重试/日志开关）
  ClientConfig& config() { return cfg_; }
  const std::string& base_url() const { return base_url_; }
  int port() const { return 0; }  // 保留：便于上层做 mock/测试替换

  // ---------- 便捷同步接口（内部委托给链式构造器，兼容旧用法） ----------
  // 一行完成的同步 GET：路径 + 查询参数 + 附加头
  Response Get(const std::string& path, const Query& query, const Headers& headers = {});
  // POST JSON 字符串体
  Response Post(const std::string& path, const std::string& json_body,
                const Headers& headers = {});
  // POST 自定义类型体（表单等）
  Response Post(const std::string& path, const std::string& body, const std::string& content_type,
                const Headers& headers = {});
  // PUT JSON 字符串体
  Response Put(const std::string& path, const std::string& json_body, const Headers& headers = {});
  // query 不设默认值：否则单参 Delete(path) 会与链式版 RequestBuilder Delete(path) 歧义
  // 单参数场景请用链式：client.Delete(path).Query(...).Send()
  Response Delete(const std::string& path, const Query& query, const Headers& headers = {});
  // 下载文件到本地路径，成功时返回的 Response.body 为落盘路径
  Response Download(const std::string& path, const std::string& file_path);

  // ---------- 异步（旧签名，内部委托） ----------
  // 回调类型：收到完整 Response 后调用一次
  using Callback = std::function<void(Response)>;
  // 异步 GET：任务投递到 cpr 线程池，回调也在 cpr 工作线程执行
  void GetAsync(const std::string& path, const Query& query, const Headers& headers, Callback cb);
  // 异步 POST JSON：同上
  void PostAsync(const std::string& path, const std::string& json_body, const Headers& headers,
                 Callback cb);

  // ---------- 内部：拦截器链入口 ----------
  // 补默认配置 → 拼 query → 合并默认 header → 组装 Chain 并 Proceed
  Response Execute(Request request);

  // 工具：base_url + path 拼接（path 为完整 URL 时直接用）
  static std::string BuildUrl(const std::string& base_url, const std::string& path);
  // 工具：查询参数序列化为 "k=v&k2=v2"（做 URL 编码）
  static std::string BuildQueryString(const Query& query);

 private:
  // builder 需要读 client 的私有配置来初始化请求
  friend class RequestBuilder;

  // 所有相对路径的前缀
  std::string base_url_;
  // client 级默认配置
  ClientConfig cfg_;
  // 全局默认 header
  Headers default_headers_;
  // 拦截器表，顺序即执行顺序
  std::vector<InterceptorPtr> interceptors_;
};

}  // namespace http

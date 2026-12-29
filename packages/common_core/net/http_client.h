// ============================================================================
// net/http_client.h — common::net::HttpClient HTTP 请求编排（宿主注入传输层）
//
// 功能：在不依赖任何网络库的前提下，提供 HTTP 请求的“编排”能力：
//   base_url 拼接、默认请求头、Bearer 鉴权、失败重试（指数退避 + 抖动）、
//   总超时、取消。真正的网络 I/O 由宿主通过 HttpTransport 注入
//   （Chromium / Android / libcurl / 各平台网络栈都可以），库内不做 DNS、TLS。
// 使用场景：需要跨平台共享“重试 / 超时 / 鉴权”策略、又不想被某个网络库绑定的应用；
//   C ABI 层（common_abi）把它包装为 yc_http_*
// 约定：
//   - done 回调对每个请求恰好调用一次（成功、失败、超时或取消）；
//     未指定 callback_executor 时在传输层的回调线程上调用；
//   - 传输层必须在任意线程调用 complete 恰好一次；在库调用 Cancel 之后到达的
//     complete 会被忽略；Cancel 一个传输层不认识的 request_id 必须是空操作；
//   - 超时与重试间隔需要定时器：有线程构建下由内部串行执行器承担；
//     无线程构建（COMMON_HAS_THREADS=0）下使用 callback_executor（宿主需驱动），
//     两者都没有时不做超时、重试立即发起；
//   - 只对幂等方法（GET / HEAD / PUT / DELETE）重试；重试条件是传输层报错、
//     超时，以及响应码 5xx（retry_on_5xx）。
// 资源：请求上下文按引用计数持有，客户端先于请求结束销毁也不会出现悬垂指针。
// ============================================================================
#ifndef COMMON_NET_HTTP_CLIENT_H_
#define COMMON_NET_HTTP_CLIENT_H_

#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <vector>

#include "base/status.h"
#include "executor/executor.h"

namespace common {
namespace net {

// 数值与 C ABI 的 YC_HTTP_* 一致
enum class Method : int32_t { kGet = 0, kPost = 1, kPut = 2, kDelete = 3, kPatch = 4, kHead = 5 };

struct Header {
  std::string name;
  std::string value;
};

// 交给传输层的请求：URL 已是绝对地址，请求头已合并默认头
struct Request {
  Method method = Method::kGet;
  std::string url;
  std::vector<Header> headers;
  std::string body;
  std::string content_type;
  int32_t timeout_ms = 0;          // 总超时（含重试），0 表示用客户端默认
  int32_t connect_timeout_ms = 0;  // 交给传输层执行
  int32_t max_attempts = 0;       // 本次请求的最大尝试次数；0 表示用客户端默认
  uint64_t id = 0;                  // 请求编号，Cancel 时使用
};

struct Response {
  Errc error = Errc::kOk;  // kOk / kNetwork / kTimeout / kCancelled
  int32_t status = 0;
  std::vector<Header> headers;  // 同名头保留多条
  std::string body;
  std::string error_message;
  int32_t attempts = 1;
  int64_t elapsed_ms = 0;
};

// 宿主实现的传输层
class Transport {
 public:
  using Complete = std::function<void(const Response&)>;
  virtual ~Transport() = default;
  // 发起一次请求；在任意线程调用 complete 恰好一次。req 只在调用期间有效
  virtual void Send(const Request& req, Complete complete) = 0;
  // 取消请求（已完成的、或传输层不认识的编号都是空操作）
  virtual void Cancel(uint64_t request_id) = 0;
};

struct Options {
  std::string base_url;              // 相对路径的拼接前缀，可为空
  int32_t timeout_ms = 15000;        // 单次尝试的超时（毫秒）；<=0 表示不设超时
  int32_t connect_timeout_ms = 5000;  // 只透传给传输层
  int32_t max_attempts = 1;          // 最大尝试次数（含首次），<=1 不重试
  int32_t retry_base_ms = 200;      // 首次重试的基准间隔
  int32_t retry_max_ms = 3000;      // 重试间隔上限
  bool retry_on_5xx = true;
  Transport* transport = nullptr;     // 借用，必须非空，生命周期要覆盖客户端
  Executor* callback_executor = nullptr;  // 借用；done 投递到它，NULL 表示传输层回调线程
};

class HttpClient {
 public:
  // transport 为空返回 kInvalidArg
  static Status Create(const Options& options, std::unique_ptr<HttpClient>* out);
  ~HttpClient();  // 等价于 Shutdown()

  HttpClient(const HttpClient&) = delete;
  HttpClient& operator=(const HttpClient&) = delete;

  // 默认请求头（名称不区分大小写）；value 为空表示删除
  Status SetHeader(const std::string& name, const std::string& value);
  // 设置 "Authorization: Bearer <token>"；token 为空表示移除
  void SetBearer(const std::string& token);

  using Done = std::function<void(const Response&)>;

  // 发起请求。成功时 out_request_id 返回编号（>= 1），done 恰好调用一次。
  // 已关停返回 kState；参数非法（相对路径但没有 base_url）返回 kInvalidArg。
  Status Send(Request request, Done done, uint64_t* out_request_id = nullptr);

  // 取消请求：done 以 kCancelled 调用（返回前或稍后）。不存在或已结束返回 kNotFound。
  Status Cancel(uint64_t request_id);

  // 关停（幂等）：取消全部在途请求——每个 done 都以 kCancelled 在返回前调用；
  // 之后 Send 返回 kState。在 done 回调里调用也是安全的。
  void Shutdown();

  struct Impl;

 private:
  explicit HttpClient(std::unique_ptr<Impl> impl);
  std::unique_ptr<Impl> impl_;
};

}  // namespace net
}  // namespace common

#endif  // COMMON_NET_HTTP_CLIENT_H_

// 通用网络库 —— JSON API 层实现

#include "network/api_client.h"

namespace api {

// 构造：内部持有一个 HttpClient，所有配置最终都落到它身上
ApiClient::ApiClient(std::string base_url, http::ClientConfig cfg)
    : http_(std::move(base_url), cfg) {}

// 以下配置方法都是对内部 HttpClient 的透传，ApiClient 自己不存状态
void ApiClient::SetBaseUrl(const std::string& base_url) { http_.SetBaseUrl(base_url); }

// 设置全局默认 header（请求级同名 header 会覆盖它）
void ApiClient::SetDefaultHeader(const std::string& key, const std::string& value) {
  http_.SetDefaultHeader(key, value);
}

// 快捷方法：一行设置 Bearer 鉴权头，等价于 SetDefaultHeader("Authorization", "Bearer xxx")
void ApiClient::SetBearerToken(const std::string& token) {
  http_.SetDefaultHeader("Authorization", "Bearer " + token);
}

// 注册自定义拦截器（签名/埋点等），同样透传给 HttpClient 的责任链
void ApiClient::AddInterceptor(http::InterceptorPtr interceptor) {
  http_.AddInterceptor(std::move(interceptor));
}

// 拿到 client 级配置的引用，可直接改超时、重试策略等
http::ClientConfig& ApiClient::config() { return http_.config(); }

// 把传输层的原始 Response 加工成 ApiResult：核心是"失败三分类"
// （网络失败 / HTTP 失败 / JSON 解析失败），调用方用 error 与 parse_failed 区分。
ApiResult ApiClient::ToApiResult(const http::Response& r) {
  ApiResult ret;
  // 透传状态码
  ret.status_code = r.status_code;
  // 原始响应体总是保留，便于排错
  ret.raw_body = r.body;
  // 响应头也透传（trace-id 等）
  ret.headers = r.headers;

  // 分类一：网络层失败（连不上/超时/DNS），error 来自 curl
  if (r.NetworkFailed()) {
    ret.error = r.error;
    return ret;
  }
  // 分类二：HTTP 层失败（4xx/5xx），error 统一记为 "HTTP <状态码>"
  if (r.status_code >= 400) {
    ret.error = "HTTP " + std::to_string(r.status_code);
    return ret;
  }
  // 空响应体直接返回（如 204 No Content），不算解析失败
  if (r.body.empty()) return ret;  // 204 No Content
  // 分类三：尝试把 body 解析为 JSON，失败则标记 parse_failed
  try {
    ret.data = nlohmann::json::parse(r.body);
  } catch (const std::exception& ex) {
    ret.parse_failed = true;
    ret.error = std::string("JSON parse failed: ") + ex.what();
  }
  return ret;
}

// GET：透传查询参数与请求头，结果做 JSON 化
ApiResult ApiClient::GetJson(const std::string& path, const Query& query, const Headers& headers) {
  return ToApiResult(http_.Get(path, query, headers));
}

// POST：nlohmann::json 对象 dump 成字符串作为请求体
ApiResult ApiClient::PostJson(const std::string& path, const nlohmann::json& body,
                              const Headers& headers) {
  return ToApiResult(http_.Post(path, body.dump(), headers));
}

// PUT：同 PostJson，动词不同
ApiResult ApiClient::PutJson(const std::string& path, const nlohmann::json& body,
                             const Headers& headers) {
  return ToApiResult(http_.Put(path, body.dump(), headers));
}

// DELETE：带查询参数
ApiResult ApiClient::DeleteJson(const std::string& path, const Query& query,
                                const Headers& headers) {
  return ToApiResult(http_.Delete(path, query, headers));
}

// POST 原始字符串体：content_type 自定义（表单/protobuf 等），不做 JSON 包装
ApiResult ApiClient::PostRaw(const std::string& path, const std::string& body,
                             const std::string& content_type, const Headers& headers) {
  return ToApiResult(http_.Post(path, body, content_type, headers));
}

// 下载文件：透传到底层 HttpClient，返回原始 Response（成功时 body 为落盘路径）
http::Response ApiClient::Download(const std::string& path, const std::string& file_path) {
  return http_.Download(path, file_path);
}

// 上传文件：走链式构造，multipart 字段名为 field_name，内容为本地 file_path
ApiResult ApiClient::Upload(const std::string& path, const std::string& field_name,
                            const std::string& file_path, const Headers& headers) {
  http::Response r = http_.Post(path)
                         .Multipart({{field_name, file_path}})
                         .Headers(headers)
                         .Send();
  // 上传结果同样按"失败三分类"加工
  return ToApiResult(r);
}

}  // namespace api

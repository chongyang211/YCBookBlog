// 通用网络库 —— JSON API 层：在 HttpClient（拦截器链）之上做 JSON 化，
// 提供 Retrofit 风格的 Response<T>：传 URL + JSON，拿回业务结构体。
//
// 与 HttpClient 的分工：
//   HttpClient  关心"怎么发"（方法/头/超时/重试/传输）
//   ApiClient   关心"发回来是什么"（JSON 解析、失败分类、业务结构体映射）
// 需要下载 / multipart 等原始能力时，用 api.raw() 拿到底层 HttpClient。

#pragma once

#include <string>

// 依赖两层：http_client 提供传输与拦截器链，nlohmann/json 负责 JSON 解析
#include "network/http_client.h"
#include "nlohmann/json.hpp"

namespace api {

// 把 http 层的常用类型引入 api 命名空间，调用方少写前缀
using http::Headers;
using http::Query;
using http::Response;

/**
 * @brief JSON API 结果（响应体自动解析为 nlohmann::json）
 *
 * 失败三分类（Ok() 为 false 时）：
 *   status_code == 0     网络层失败，error 有值
 *   status_code >= 400   HTTP 层失败
 *   parse_failed == true HTTP 200 但响应体不是合法 JSON
 */
struct ApiResult {
  // HTTP 状态码，网络失败为 0
  int32_t status_code = 0;
  nlohmann::json data;      // 成功时为解析后的 JSON
  Headers headers;          // 响应头（便于读取 trace-id / 限流头等）
  // 原始响应体，排错用
  std::string raw_body;
  // 网络/HTTP 层错误描述
  std::string error;
  // HTTP 200 但响应体不是合法 JSON
  bool parse_failed = false;

  // 成功 = 无错误、解析未失败、状态码 2xx
  bool Ok() const {
    return error.empty() && !parse_failed && status_code >= 200 && status_code < 300;
  }
};

/**
 * @brief 通用 API 客户端
 *
 * 用法：
 *   api::ApiClient api("https://api.example.com");
 *   auto r = api.GetJson("/v1/user", {{"id","42"}});
 *   if (r.Ok()) { auto name = r.data["name"]; }
 *
 *   // 业务结构体直出（T 需提供 static T FromJson(const json&)）
 *   auto u = api.Get<User>("/v1/user/42");
 *   if (u.IsSuccess()) { u.Data().name; }
 */
class ApiClient {
 public:
  explicit ApiClient(std::string base_url, http::ClientConfig cfg = {});

  // ---------- 配置透传（含拦截器） ----------
  // 以下方法都只是转发给内部 HttpClient，详见 HttpClient 同名方法
  void SetBaseUrl(const std::string& base_url);
  void SetDefaultHeader(const std::string& key, const std::string& value);
  void SetBearerToken(const std::string& token);
  void AddInterceptor(http::InterceptorPtr interceptor);  // 自定义拦截器（签名/埋点…）
  http::ClientConfig& config();
  http::HttpClient& raw() { return http_; }  // 需要原始能力（下载/multipart）时使用

  // ---------- JSON 接口 ----------
  ApiResult GetJson(const std::string& path, const Query& query = {}, const Headers& headers = {});
  ApiResult PostJson(const std::string& path, const nlohmann::json& body,
                     const Headers& headers = {});
  ApiResult PutJson(const std::string& path, const nlohmann::json& body,
                    const Headers& headers = {});
  ApiResult DeleteJson(const std::string& path, const Query& query = {},
                       const Headers& headers = {});
  ApiResult PostRaw(const std::string& path, const std::string& body,
                    const std::string& content_type, const Headers& headers = {});

  // ---------- 泛型接口（Retrofit 风格 Response<T>） ----------

  /** @brief GET + 反序列化 */
  template <typename T>
  http::ResponseT<T> Get(const std::string& path, const Query& query = {},
                         const Headers& headers = {}) {
    return ToTyped<T>(GetJson(path, query, headers));
  }

  /** @brief POST + 反序列化（ReqT 需提供 ToJson() const） */
  template <typename RespT, typename ReqT>
  http::ResponseT<RespT> Post(const std::string& path, const ReqT& req,
                              const Headers& headers = {}) {
    return ToTyped<RespT>(PostJson(path, req.ToJson(), headers));
  }

  /** @brief PUT + 反序列化 */
  // ReqT 需提供 ToJson() const
  template <typename RespT, typename ReqT>
  http::ResponseT<RespT> Put(const std::string& path, const ReqT& req,
                             const Headers& headers = {}) {
    return ToTyped<RespT>(PutJson(path, req.ToJson(), headers));
  }

  // ---------- 文件 ----------
  // 下载到本地文件，返回原始 Response（成功时 body 为落盘路径）
  http::Response Download(const std::string& path, const std::string& file_path);
  // multipart 上传本地文件，field_name 为表单字段名，结果按 JSON 化返回
  ApiResult Upload(const std::string& path, const std::string& field_name,
                   const std::string& file_path, const Headers& headers = {});

 private:
  // 原始 Response → ApiResult（失败三分类 + JSON 解析）
  static ApiResult ToApiResult(const http::Response& r);

  // ApiResult → ResponseT<T>：在 API 结果之上再做一层业务结构体反序列化
  template <typename T>
  static http::ResponseT<T> ToTyped(const ApiResult& r) {
    http::ResponseT<T> ret;
    // 透传状态码
    ret.status_code = r.status_code;
    // 透传原始响应体
    ret.raw_body = r.raw_body;
    // 透传错误信息
    ret.error = r.error;
    // 透传 JSON 解析失败标记
    ret.parse_failed = r.parse_failed;
    if (r.Ok()) {
      try {
        // 只有整体成功才做业务反序列化；T::FromJson 抛异常按解析失败处理
        ret.data = T::FromJson(r.data);
      } catch (const std::exception& ex) {
        ret.parse_failed = true;
        ret.error = std::string("FromJson failed: ") + ex.what();
      }
    }
    return ret;
  }

  // 真正干活的下层客户端，ApiClient 是它的 JSON 外壳
  http::HttpClient http_;
};

}  // namespace api

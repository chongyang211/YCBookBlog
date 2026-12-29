// net.cpp —— HTTP 请求编排（C ABI 薄转换）
//
// 编排在 packages/common_core/net/http_client（common::net::HttpClient）；本文件负责：
//   1. 把宿主的 yc_http_transport（函数指针）适配成 core 的 Transport 接口；
//   2. 请求 / 响应在 C 结构体与 core 结构体之间的转换（交给宿主的指针只在回调期间有效）；
//   3. Status → 错误码，以及宿主回调的异常边界。
#include <yc/yc_net.h>

#include <memory>
#include <new>
#include <string>
#include <vector>

#include "../internal/yc_internal.h"
#include "net/http_client.h"

using common::net::Header;
using common::net::HttpClient;
using common::net::Request;
using common::net::Response;
using common::net::Transport;

namespace yc_net_detail {

Response FromC(const yc_http_response& r) {
  Response out;
  out.error = static_cast<common::Errc>(r.error);
  out.status = r.status;
  if (r.headers && r.header_count) {
    out.headers.reserve(r.header_count);
    for (size_t i = 0; i < r.header_count; ++i) {
      const yc_http_header& h = r.headers[i];
      out.headers.push_back({h.name ? h.name : "", h.value ? h.value : ""});
    }
  }
  if (r.body && r.body_size) out.body.assign(static_cast<const char*>(r.body), r.body_size);
  if (r.error_message) out.error_message = r.error_message;
  out.attempts = r.attempts > 0 ? r.attempts : 1;
  return out;
}


// 宿主传输层 → core Transport（函数指针适配器）
class CTransport final : public Transport {
 public:
  explicit CTransport(const yc_http_transport& t) : t_(t) {}

  void Send(const Request& req, Complete complete) override {
    std::vector<yc_http_header> headers;
    headers.reserve(req.headers.size());
    for (const Header& h : req.headers) headers.push_back({h.name.c_str(), h.value.c_str()});
    yc_http_request r;
    yc_http_request_init(&r);
    r.method = static_cast<int32_t>(req.method);
    r.url = req.url.c_str();
    r.headers = headers.empty() ? nullptr : headers.data();
    r.header_count = headers.size();
    r.body = req.body.empty() ? nullptr : req.body.data();
    r.body_size = req.body.size();
    r.content_type = req.content_type.empty() ? nullptr : req.content_type.c_str();
    r.timeout_ms = req.timeout_ms;
    r.connect_timeout_ms = req.connect_timeout_ms;
    r.max_attempts = req.max_attempts;
    // token 持有 core 的完成回调，宿主调用 complete 时取回并调用一次
    auto* token = new std::function<void(const Response&)>(std::move(complete));
    try {
      t_.send(t_.transport_user, req.id, &r, &CTransport::OnComplete, token);
    } catch (...) {
      // 宿主的 send 抛了 C++ 异常：按传输层失败结束本次尝试
      delete token;
      Response resp;
      resp.error = common::Errc::kNetwork;
      resp.error_message = "transport send threw an exception";
      complete(resp);
    }
  }

  void Cancel(uint64_t request_id) override { t_.cancel(t_.transport_user, request_id); }

 private:
  static void YC_CALL OnComplete(void* token, const yc_http_response* resp) {
    std::unique_ptr<std::function<void(const Response&)>> fn(
        static_cast<std::function<void(const Response&)>*>(token));
    if (!resp) {
      Response r;
      r.error = common::Errc::kNetwork;
      r.error_message = "transport completed with NULL response";
      (*fn)(r);
      return;
    }
    (*fn)(FromC(*resp));
  }

  yc_http_transport t_;
};

}  // namespace yc_net_detail

struct yc_http_client {
  std::unique_ptr<yc_net_detail::CTransport> transport;
  std::unique_ptr<HttpClient> client;
};

namespace {

using namespace yc;
using yc_net_detail::CTransport;

yc_http_response ToC(const Response& r, std::vector<yc_http_header>* headers) {
  yc_http_response out;
  std::memset(&out, 0, sizeof(out));
  out.struct_size = static_cast<uint32_t>(sizeof(out));
  out.error = static_cast<int32_t>(r.error);
  out.status = r.status;
  headers->clear();
  headers->reserve(r.headers.size());
  for (const Header& h : r.headers) headers->push_back({h.name.c_str(), h.value.c_str()});
  out.headers = headers->empty() ? nullptr : headers->data();
  out.header_count = headers->size();
  out.body = r.body.empty() ? nullptr : r.body.data();
  out.body_size = r.body.size();
  out.error_message = r.error_message.empty() ? nullptr : r.error_message.c_str();
  out.attempts = r.attempts;
  out.elapsed_ms = r.elapsed_ms;
  return out;
}

}  // namespace

extern "C" {

YC_API void YC_CALL yc_http_request_init(yc_http_request* req) {
  if (!req) return;
  std::memset(req, 0, sizeof(*req));
  req->struct_size = static_cast<uint32_t>(sizeof(*req));
}

YC_API void YC_CALL yc_http_client_config_init(yc_http_client_config* cfg) {
  if (!cfg) return;
  std::memset(cfg, 0, sizeof(*cfg));
  cfg->struct_size = static_cast<uint32_t>(sizeof(*cfg));
  cfg->timeout_ms = 15000;
  cfg->connect_timeout_ms = 5000;
  cfg->max_attempts = 1;
  cfg->retry_base_ms = 200;
  cfg->retry_max_ms = 3000;
  cfg->retry_on_5xx = 1;
}

YC_API int32_t YC_CALL yc_http_client_create(const yc_http_client_config* cfg_in, yc_http_client** out) {
  return guarded("yc_http_client_create", [&]() -> int32_t {
    if (!out) return set_error(YC_E_INVALID_ARG, "yc_http_client_create: out is NULL");
    *out = nullptr;
    yc_http_client_config cfg;
    yc_http_client_config_init(&cfg);
    const int32_t rc = read_config(cfg_in, &cfg, sizeof(cfg), "yc_http_client_create");
    if (rc != YC_OK) return rc;
    if (!cfg.transport) return set_error(YC_E_INVALID_ARG, "yc_http_client_create: transport is NULL");
    if (!cfg.transport->send || !cfg.transport->cancel) {
      return set_error(YC_E_INVALID_ARG, "yc_http_client_create: transport send/cancel is NULL");
    }
    common::net::Options opt;
    opt.base_url = cfg.base_url ? cfg.base_url : "";
    opt.timeout_ms = cfg.timeout_ms;
    opt.connect_timeout_ms = cfg.connect_timeout_ms;
    opt.max_attempts = cfg.max_attempts;
    opt.retry_base_ms = cfg.retry_base_ms;
    opt.retry_max_ms = cfg.retry_max_ms;
    opt.retry_on_5xx = cfg.retry_on_5xx != 0;
    opt.callback_executor = unwrap_executor(cfg.callback_executor);
    auto h = std::make_unique<yc_http_client>();
    h->transport.reset(new CTransport(*cfg.transport));
    opt.transport = h->transport.get();
    std::unique_ptr<HttpClient> client;
    const int32_t rc2 = from_status(HttpClient::Create(opt, &client), "yc_http_client_create");
    if (rc2 != YC_OK) return rc2;
    h->client = std::move(client);
    *out = h.release();
    return YC_OK;
  });
}

YC_API int32_t YC_CALL yc_http_client_set_header(yc_http_client* c, const char* name, const char* value) {
  return guarded("yc_http_client_set_header", [&]() -> int32_t {
    if (!c) return set_error(YC_E_INVALID_ARG, "yc_http_client_set_header: client is NULL");
    if (!name) return set_error(YC_E_INVALID_ARG, "yc_http_client_set_header: name is NULL");
    return from_status(c->client->SetHeader(name, value ? value : ""), "yc_http_client_set_header");
  });
}

YC_API int32_t YC_CALL yc_http_client_set_bearer(yc_http_client* c, const char* token) {
  return guarded("yc_http_client_set_bearer", [&]() -> int32_t {
    if (!c) return set_error(YC_E_INVALID_ARG, "yc_http_client_set_bearer: client is NULL");
    c->client->SetBearer(token ? token : "");
    return YC_OK;
  });
}

YC_API int32_t YC_CALL yc_http_client_send(yc_http_client* c, const yc_http_request* req, yc_http_done_fn done,
                                           void* user, uint64_t* out_request_id) {
  return guarded("yc_http_client_send", [&]() -> int32_t {
    if (out_request_id) *out_request_id = 0;
    if (!c) return set_error(YC_E_INVALID_ARG, "yc_http_client_send: client is NULL");
    yc_http_request r;
    yc_http_request_init(&r);
    const int32_t rc = read_config(req, &r, sizeof(yc_http_request), "yc_http_client_send");
    if (rc != YC_OK) return rc;
    if (!r.url) return set_error(YC_E_INVALID_ARG, "yc_http_client_send: url is NULL");
    Request cr;
    switch (r.method) {
      case YC_HTTP_POST: cr.method = common::net::Method::kPost; break;
      case YC_HTTP_PUT: cr.method = common::net::Method::kPut; break;
      case YC_HTTP_DELETE: cr.method = common::net::Method::kDelete; break;
      case YC_HTTP_PATCH: cr.method = common::net::Method::kPatch; break;
      case YC_HTTP_HEAD: cr.method = common::net::Method::kHead; break;
      default: cr.method = common::net::Method::kGet; break;
    }
    cr.url = r.url;
    if (r.headers && r.header_count) {
      cr.headers.reserve(r.header_count);
      for (size_t i = 0; i < r.header_count; ++i) {
        cr.headers.push_back({r.headers[i].name ? r.headers[i].name : "", r.headers[i].value ? r.headers[i].value : ""});
      }
    }
    if (r.body && r.body_size) cr.body.assign(static_cast<const char*>(r.body), r.body_size);
    cr.content_type = r.content_type ? r.content_type : "";
    cr.timeout_ms = r.timeout_ms;
    cr.connect_timeout_ms = r.connect_timeout_ms;
    cr.max_attempts = r.max_attempts;
    HttpClient::Done cb;
    if (done) {
      cb = [done, user](const Response& resp) {
        try {
          std::vector<yc_http_header> headers;
          yc_http_response out = ToC(resp, &headers);
          done(&out, user);
        } catch (...) {
          // 宿主回调的异常不穿出本库
        }
      };
    }
    uint64_t id = 0;
    const int32_t rc2 = from_status(c->client->Send(std::move(cr), std::move(cb), &id), "yc_http_client_send");
    if (rc2 != YC_OK) return rc2;
    if (out_request_id) *out_request_id = id;
    return YC_OK;
  });
}

YC_API int32_t YC_CALL yc_http_client_cancel(yc_http_client* c, uint64_t request_id) {
  return guarded("yc_http_client_cancel", [&]() -> int32_t {
    if (!c) return set_error(YC_E_INVALID_ARG, "yc_http_client_cancel: client is NULL");
    return from_status(c->client->Cancel(request_id), "yc_http_client_cancel");
  });
}

YC_API void YC_CALL yc_http_client_destroy(yc_http_client* c) {
  if (!c) return;
  guarded_void("yc_http_client_destroy", [&]() {
    std::unique_ptr<yc_http_client> h(c);
    // 先关停客户端（取消在途请求并回调），再释放传输层适配器
    h->client->Shutdown();
  });
}

}  // extern "C"

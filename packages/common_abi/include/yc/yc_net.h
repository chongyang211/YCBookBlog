/*
 * yc_net.h —— HTTP 请求编排（宿主注入传输层）
 *
 * 本模块不做任何网络 I/O：真正的发送由宿主通过 yc_http_transport 注入
 * （Chromium / Android / libcurl / 各平台网络栈都可以）。库负责：
 *   base_url 拼接、默认请求头、Bearer 鉴权、失败重试（指数退避 + 抖动）、
 *   单次尝试的超时、取消。
 *
 * 重试：只对幂等方法（GET / HEAD / PUT / DELETE）重试，条件是传输层报错、
 * 超时，以及响应码 5xx（retry_on_5xx）。
 *
 * 线程：done 回调恰好调用一次（成功、失败、超时或取消）。未指定
 * callback_executor 时在传输层的回调线程上调用；取消与销毁触发的 done
 * 总是直接调用（不经执行器），保证函数返回前已经回调。
 *
 * 内存：交给宿主的 yc_http_request / yc_http_response 只在回调期间有效，
 * 需要保留的数据请自行拷贝。
 */
#ifndef YC_NET_H
#define YC_NET_H

#include "yc_executor.h"
#include "yc_types.h"

YC_EXTERN_C_BEGIN

typedef struct yc_http_header {
  const char* name;
  const char* value;
} yc_http_header;

/* 方法；数值与 YC_HTTP_* 一致 */
enum { YC_HTTP_GET = 0, YC_HTTP_POST, YC_HTTP_PUT, YC_HTTP_DELETE, YC_HTTP_PATCH, YC_HTTP_HEAD };

typedef struct yc_http_request {
  uint32_t struct_size;
  int32_t method;         /* YC_HTTP_*；不认识的取值按 GET 处理 */
  const char* url;        /* 绝对 URL，或相对 base_url 的路径 */
  const yc_http_header* headers;
  size_t header_count;
  const void* body;
  size_t body_size;
  const char* content_type;    /* 非 NULL 时追加 "Content-Type" 头 */
  int32_t timeout_ms;          /* 单次尝试的超时；0 = 用客户端默认 */
  int32_t connect_timeout_ms;  /* 0 = 用客户端默认，只透传给传输层 */
  int32_t max_attempts;        /* 0 = 用客户端默认 */
} yc_http_request;

/* 填默认值（GET、全部 0） */
YC_API void YC_CALL yc_http_request_init(yc_http_request* req);

typedef struct yc_http_response {
  uint32_t struct_size;
  int32_t error;     /* YC_OK 或 YC_E_NETWORK / YC_E_TIMEOUT / YC_E_CANCELLED */
  int32_t status;    /* HTTP 状态码；传输层失败时为 0 */
  const yc_http_header* headers;
  size_t header_count;   /* 同名头保留多条 */
  const void* body;
  size_t body_size;
  const char* error_message;  /* 失败原因；没有则 NULL */
  int32_t attempts;          /* 实际尝试次数 */
  int64_t elapsed_ms;
} yc_http_response;

/* 每个请求恰好调用一次 */
typedef void(YC_CALL* yc_http_done_fn)(const yc_http_response* resp, void* user);

/*
 * 宿主实现的传输层：库只调用 send / cancel，宿主在任意线程调用 complete 一次。
 * 取消后到达的 complete 会被忽略；cancel 一个传输层不认识的 request_id 必须是空操作。
 */
typedef struct yc_http_transport {
  uint32_t struct_size;
  void(YC_CALL* send)(void* transport_user, uint64_t request_id, const yc_http_request* req,
                      void(YC_CALL* complete)(void* token, const yc_http_response* resp), void* token);
  void(YC_CALL* cancel)(void* transport_user, uint64_t request_id);
  void* transport_user;
} yc_http_transport;

typedef struct yc_http_client_config {
  uint32_t struct_size;
  const char* base_url;              /* 相对路径的拼接前缀，可为 NULL */
  int32_t timeout_ms;                /* 默认 15000；<=0 表示不设超时 */
  int32_t connect_timeout_ms;        /* 默认 5000 */
  int32_t max_attempts;              /* 默认 1，即不重试 */
  int32_t retry_base_ms;             /* 默认 200 */
  int32_t retry_max_ms;              /* 默认 3000 */
  int32_t retry_on_5xx;              /* 默认 1 */
  const yc_http_transport* transport;/* 必填，只在 yc_http_client_create 期间借用 */
  yc_executor* callback_executor;   /* done 投递到它；NULL 表示传输层回调线程 */
} yc_http_client_config;

/* 填默认值 */
YC_API void YC_CALL yc_http_client_config_init(yc_http_client_config* cfg);

typedef struct yc_http_client yc_http_client;

/* 创建。transport 为 NULL 返回 YC_E_INVALID_ARG；没有可用传输层时宿主自行判断是否可用。 */
YC_API int32_t YC_CALL yc_http_client_create(const yc_http_client_config* cfg, yc_http_client** out);

/* 默认请求头（名称不区分大小写）；value 为 NULL 表示删除 */
YC_API int32_t YC_CALL yc_http_client_set_header(yc_http_client* c, const char* name, const char* value);

/* 设置 "Authorization: Bearer <token>"；token 为 NULL 或空串表示移除 */
YC_API int32_t YC_CALL yc_http_client_set_bearer(yc_http_client* c, const char* token);

/* 发起请求。成功时 out_request_id（可为 NULL）返回编号（>= 1）。
 * 相对路径但没有 base_url 返回 YC_E_INVALID_ARG；客户端已关停返回 YC_E_STATE。 */
YC_API int32_t YC_CALL yc_http_client_send(yc_http_client* c, const yc_http_request* req, yc_http_done_fn done,
                                           void* user, uint64_t* out_request_id);

/* 取消请求：done 以 YC_E_CANCELLED 在返回前调用。不存在或已结束返回 YC_E_NOT_FOUND。 */
YC_API int32_t YC_CALL yc_http_client_cancel(yc_http_client* c, uint64_t request_id);

/* 销毁：取消所有在途请求，每个 done 以 YC_E_CANCELLED 回调一次后才返回。 */
YC_API void YC_CALL yc_http_client_destroy(yc_http_client* c);

YC_EXTERN_C_END

#endif /* YC_NET_H */

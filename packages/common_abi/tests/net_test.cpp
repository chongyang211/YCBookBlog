// net 测试：URL 拼接与请求头合并、重试策略、超时、取消、销毁语义、回调执行器
#include <atomic>
#include <chrono>
#include <cstring>
#include <string>
#include <thread>
#include <vector>

#include "test_util.h"
#include "yc_test.h"

namespace {

using CompleteFn = void(YC_CALL*)(void*, const yc_http_response*);

// 假传输层：记录收到的请求，按预设方式完成或一直挂起
struct Fake {
  yc_http_transport transport{};
  struct Pending {
    CompleteFn complete;
    void* token;
  };
  enum class Mode { kImmediate, kNever };
  Mode mode = Mode::kImmediate;
  int32_t status = 200;
  int32_t error = YC_OK;    // YC_E_NETWORK / YC_E_TIMEOUT 表示传输层失败
  int fail_times = 0;        // 前几次尝试返回失败（error 或 status）
  std::string body = "ok";
  std::vector<std::string> urls;
  std::vector<int32_t> methods;
  std::vector<std::string> header_lines;  // "name: value"
  std::vector<std::string> bodies;
  std::vector<int32_t> timeouts;
  std::vector<int32_t> max_attempts_seen;
  std::atomic<int> sends{0};
  std::atomic<int> cancels{0};
  std::vector<uint64_t> cancelled_ids;
  std::vector<Pending> pending;

  Fake() {
    transport.struct_size = static_cast<uint32_t>(sizeof(transport));
    transport.send = &Fake::Send;
    transport.cancel = &Fake::Cancel;
    transport.transport_user = this;
  }

  static void YC_CALL Send(void* user, uint64_t, const yc_http_request* req, CompleteFn complete, void* token) {
    auto* self = static_cast<Fake*>(user);
    ++self->sends;
    self->urls.emplace_back(req->url);
    self->methods.push_back(req->method);
    self->timeouts.push_back(req->timeout_ms);
    self->max_attempts_seen.push_back(req->max_attempts);
    for (size_t i = 0; i < req->header_count; ++i) {
      self->header_lines.push_back(std::string(req->headers[i].name) + ": " + req->headers[i].value);
    }
    self->bodies.emplace_back(static_cast<const char*>(req->body), req->body_size);
    if (self->mode == Mode::kNever) {
      self->pending.push_back({complete, token});
      return;
    }
    self->CompleteNow(complete, token);
  }

  static void YC_CALL Cancel(void* user, uint64_t id) {
    auto* self = static_cast<Fake*>(user);
    ++self->cancels;
    self->cancelled_ids.push_back(id);
  }

  void CompleteNow(CompleteFn complete, void* token) {
    yc_http_response r;
    std::memset(&r, 0, sizeof(r));
    r.struct_size = static_cast<uint32_t>(sizeof(r));
    if (fail_times > 0) {
      --fail_times;
      if (error != YC_OK) {
        r.error = error;
        r.error_message = "transport said no";
      } else {
        r.status = status;
      }
    } else {
      r.status = 200;
    }
    // 同名头保留两条
    yc_http_header headers[2] = {{"Set-Cookie", "a=1"}, {"Set-Cookie", "b=2"}};
    r.headers = headers;
    r.header_count = 2;
    r.body = body.data();
    r.body_size = body.size();
    complete(token, &r);
  }

  void CompletePending(size_t index, int32_t error_code, int32_t status_code) {
    yc_http_response r;
    std::memset(&r, 0, sizeof(r));
    r.struct_size = static_cast<uint32_t>(sizeof(r));
    r.error = error_code;
    r.status = status_code;
    pending[index].complete(pending[index].token, &r);
  }
};

struct Capture {
  std::atomic<int> calls{0};
  int32_t error = 1;
  int32_t status = -1;
  int32_t attempts = -1;
  std::string body;
  size_t header_count = 0;
  int64_t elapsed_ms = -1;
  static void YC_CALL OnDone(const yc_http_response* r, void* user) {
    auto* self = static_cast<Capture*>(user);
    // 先写各字段、最后发布 calls（原子）：等待方看到 calls 变化后读取字段是安全的
    self->error = r->error;
    self->status = r->status;
    self->attempts = r->attempts;
    self->body.assign(static_cast<const char*>(r->body), r->body_size);
    self->header_count = r->header_count;
    self->elapsed_ms = r->elapsed_ms;
    ++self->calls;
  }
};

bool HasHeader(const Fake& f, const std::string& line) {
  for (const std::string& h : f.header_lines) {
    if (h == line) return true;
  }
  return false;
}

yc_http_client* Create(Fake& fake, const char* base_url = nullptr, int32_t max_attempts = 1, int32_t timeout_ms = 15000,
                       yc_executor* ex = nullptr, int32_t retry_base_ms = 1) {
  yc_http_client_config cfg;
  yc_http_client_config_init(&cfg);
  cfg.base_url = base_url;
  cfg.max_attempts = max_attempts;
  cfg.retry_base_ms = retry_base_ms;
  cfg.retry_max_ms = 4;
  cfg.transport = &fake.transport;
  cfg.callback_executor = ex;
  cfg.timeout_ms = timeout_ms;
  yc_http_client* c = nullptr;
  YC_EXPECT_EQ(yc_http_client_create(&cfg, &c), YC_OK);
  return c;
}

int32_t Send(yc_http_client* c, int32_t method, const char* url, Capture& cap, uint64_t* id = nullptr,
            const yc_http_header* headers = nullptr, size_t header_count = 0, const char* body = nullptr,
            int32_t max_attempts = 0) {
  yc_http_request req;
  yc_http_request_init(&req);
  req.method = method;
  req.url = url;
  req.headers = headers;
  req.header_count = header_count;
  req.body = body;
  req.body_size = body ? std::strlen(body) : 0;
  req.max_attempts = max_attempts;
  uint64_t local_id = 0;
  const int32_t rc = yc_http_client_send(c, &req, &Capture::OnDone, &cap, &local_id);
  if (id) *id = local_id;
  return rc;
}

void WaitDone(const Capture& cap) {
  YC_EXPECT_TRUE(yc_test::wait_until([&]() { return cap.calls.load() == 1; }, 3000));
}

}  // namespace

YC_TEST(net, request_building_and_response_pass_through) {
  Fake fake;
  yc_http_client* c = Create(fake, "https://api.test/v1/");
  YC_ASSERT_TRUE(c != nullptr);
  YC_EXPECT_EQ(yc_http_client_set_header(c, "X-Trace", "t1"), YC_OK);
  yc_http_client_set_bearer(c, "tok");
  Capture cap;
  const yc_http_header headers[2] = {{"x-trace", "t2"}, {"X-Extra", "e"}};
  YC_EXPECT_EQ(Send(c, YC_HTTP_POST, "items/3", cap, nullptr, headers, 2, "{\"a\":1}"), YC_OK);
  YC_EXPECT_EQ(cap.calls.load(), 1);
  YC_EXPECT_EQ(cap.error, YC_OK);
  YC_EXPECT_EQ(cap.status, 200);
  YC_EXPECT_EQ(cap.attempts, 1);
  YC_EXPECT_STREQ(cap.body.c_str(), "ok");
  YC_EXPECT_EQ(cap.header_count, static_cast<size_t>(2));  // 同名头保留多条
  YC_EXPECT_TRUE(cap.elapsed_ms >= 0);
  YC_ASSERT_EQ(fake.urls.size(), static_cast<size_t>(1));
  YC_EXPECT_STREQ(fake.urls[0].c_str(), "https://api.test/v1/items/3");
  YC_EXPECT_EQ(fake.methods[0], YC_HTTP_POST);
  YC_EXPECT_STREQ(fake.bodies[0].c_str(), "{\"a\":1}");
  YC_EXPECT_TRUE(HasHeader(fake, "X-Trace: t1") == false);  // 请求头覆盖默认头
  YC_EXPECT_TRUE(HasHeader(fake, "X-Trace: t2"));  // 保留默认头的名称、取请求头的值
  YC_EXPECT_TRUE(HasHeader(fake, "X-Extra: e"));
  YC_EXPECT_TRUE(HasHeader(fake, "Authorization: Bearer tok"));
  YC_EXPECT_EQ(fake.timeouts[0], 15000);  // 默认超时透传
  yc_http_client_destroy(c);
}

YC_TEST(net, absolute_url_and_config_defaults) {
  Fake fake;
  yc_http_client* c = Create(fake, nullptr);
  YC_ASSERT_TRUE(c != nullptr);
  Capture cap;
  YC_EXPECT_EQ(Send(c, YC_HTTP_GET, "https://other.test/x?y=1", cap), YC_OK);
  YC_ASSERT_EQ(fake.urls.size(), static_cast<size_t>(1));
  YC_EXPECT_STREQ(fake.urls[0].c_str(), "https://other.test/x?y=1");
  YC_EXPECT_EQ(fake.methods[0], YC_HTTP_GET);
  YC_EXPECT_EQ(fake.max_attempts_seen[0], 0);  // 0 表示用客户端默认
  // 删除默认头：Bearer 置空
  yc_http_client_set_bearer(c, "x");
  yc_http_client_set_bearer(c, "");
  YC_EXPECT_EQ(Send(c, YC_HTTP_GET, "https://other.test/x", cap), YC_OK);
  YC_EXPECT_TRUE(HasHeader(fake, "Authorization: Bearer x") == false);
  yc_http_client_destroy(c);
}

YC_TEST(net, set_header_delete_and_errors) {
  Fake fake;
  yc_http_client* c = Create(fake);
  YC_ASSERT_TRUE(c != nullptr);
  YC_EXPECT_EQ(yc_http_client_set_header(c, "A", "1"), YC_OK);
  YC_EXPECT_EQ(yc_http_client_set_header(c, "a", "2"), YC_OK);  // 不区分大小写
  YC_EXPECT_EQ(yc_http_client_set_header(c, "a", nullptr), YC_OK);  // 删除
  YC_EXPECT_EQ(yc_http_client_set_header(c, nullptr, "1"), YC_E_INVALID_ARG);
  YC_EXPECT_EQ(yc_http_client_set_header(c, "", "1"), YC_E_INVALID_ARG);
  YC_EXPECT_EQ(yc_http_client_set_header(nullptr, "a", "1"), YC_E_INVALID_ARG);
  YC_EXPECT_EQ(yc_http_client_cancel(c, 999), YC_E_NOT_FOUND);
  YC_EXPECT_EQ(yc_http_client_cancel(nullptr, 1), YC_E_INVALID_ARG);
  Capture cap;
  // 相对路径没有 base_url
  uint64_t bad_id = 7;
  YC_EXPECT_EQ(Send(c, YC_HTTP_GET, "relative", cap, &bad_id), YC_E_INVALID_ARG);
  YC_EXPECT_EQ(bad_id, static_cast<uint64_t>(0));
  YC_EXPECT_TRUE(std::strlen(yc_last_error_message()) > 0);
  YC_EXPECT_EQ(cap.calls.load(), 0);
  // url 为 NULL
  yc_http_request req;
  yc_http_request_init(&req);
  uint64_t id = 1;
  YC_EXPECT_EQ(yc_http_client_send(c, &req, nullptr, nullptr, &id), YC_E_INVALID_ARG);
  YC_EXPECT_EQ(id, static_cast<uint64_t>(0));
  yc_http_client_destroy(c);
}

YC_TEST(net, create_rejects_missing_transport) {
  yc_http_client_config cfg;
  yc_http_client_config_init(&cfg);
  yc_http_client* c = nullptr;
  YC_EXPECT_EQ(yc_http_client_create(&cfg, &c), YC_E_INVALID_ARG);
  YC_EXPECT_TRUE(c == nullptr);
  YC_EXPECT_EQ(yc_http_client_create(nullptr, &c), YC_E_INVALID_ARG);  // 全部默认值也没有传输层
  YC_EXPECT_EQ(yc_http_client_create(&cfg, nullptr), YC_E_INVALID_ARG);
}

YC_TEST(net, retry_on_5xx_for_get_only) {
  Fake fake;
  fake.status = 503;
  fake.fail_times = 2;
  yc_http_client* c = Create(fake, nullptr, 3);
  YC_ASSERT_TRUE(c != nullptr);
  Capture cap;
  YC_EXPECT_EQ(Send(c, YC_HTTP_GET, "https://x.test/", cap), YC_OK);
  WaitDone(cap);
  YC_EXPECT_EQ(cap.error, YC_OK);
  YC_EXPECT_EQ(cap.status, 200);
  YC_EXPECT_EQ(cap.attempts, 3);
  YC_EXPECT_EQ(fake.sends.load(), 3);

  // POST 不是幂等方法：不重试
  fake.fail_times = 5;
  Capture post;
  YC_EXPECT_EQ(Send(c, YC_HTTP_POST, "https://x.test/", post), YC_OK);
  WaitDone(post);
  YC_EXPECT_EQ(post.error, YC_OK);
  YC_EXPECT_EQ(post.status, 503);
  YC_EXPECT_EQ(post.attempts, 1);
  YC_EXPECT_EQ(fake.sends.load(), 4);

  // 4xx 不重试
  fake.status = 404;
  fake.fail_times = 5;
  Capture nf;
  YC_EXPECT_EQ(Send(c, YC_HTTP_GET, "https://x.test/", nf), YC_OK);
  WaitDone(nf);
  YC_EXPECT_EQ(nf.status, 404);
  YC_EXPECT_EQ(nf.attempts, 1);
  yc_http_client_destroy(c);
}

YC_TEST(net, retry_on_transport_error_until_exhausted) {
  Fake fake;
  fake.error = YC_E_NETWORK;
  fake.fail_times = 10;
  yc_http_client* c = Create(fake, nullptr, 3);
  YC_ASSERT_TRUE(c != nullptr);
  Capture cap;
  YC_EXPECT_EQ(Send(c, YC_HTTP_GET, "https://x.test/", cap), YC_OK);
  WaitDone(cap);
  YC_EXPECT_EQ(cap.error, YC_E_NETWORK);
  YC_EXPECT_EQ(cap.attempts, 3);
  YC_EXPECT_EQ(fake.sends.load(), 3);

  // 请求级 max_attempts 覆盖客户端默认
  fake.fail_times = 1;
  Capture one;
  YC_EXPECT_EQ(Send(c, YC_HTTP_GET, "https://x.test/", one, nullptr, nullptr, 0, nullptr, 2), YC_OK);
  WaitDone(one);
  YC_EXPECT_EQ(one.error, YC_OK);  // 第二次成功
  YC_EXPECT_EQ(one.attempts, 2);
  yc_http_client_destroy(c);
}

YC_TEST(net, cancel_completes_once_and_ignores_late_completion) {
  Fake fake;
  fake.mode = Fake::Mode::kNever;
  yc_http_client* c = Create(fake);
  YC_ASSERT_TRUE(c != nullptr);
  Capture cap;
  uint64_t id = 0;
  YC_EXPECT_EQ(Send(c, YC_HTTP_GET, "https://x.test/", cap, &id), YC_OK);
  YC_EXPECT_TRUE(id >= 1);
  YC_EXPECT_EQ(cap.calls.load(), 0);
  YC_EXPECT_EQ(yc_http_client_cancel(c, id), YC_OK);
  YC_EXPECT_EQ(cap.calls.load(), 1);  // 返回前已回调
  YC_EXPECT_EQ(cap.error, YC_E_CANCELLED);
  YC_EXPECT_EQ(fake.cancels.load(), 1);
  YC_EXPECT_EQ(fake.cancelled_ids[0], id);
  YC_EXPECT_EQ(yc_http_client_cancel(c, id), YC_E_NOT_FOUND);  // 已结束
  // 传输层迟到的 complete 被忽略
  fake.CompletePending(0, YC_OK, 200);
  YC_EXPECT_EQ(cap.calls.load(), 1);
  yc_http_client_destroy(c);
}

YC_TEST(net, destroy_cancels_all_inflight) {
  Fake fake;
  fake.mode = Fake::Mode::kNever;
  yc_http_client* c = Create(fake);
  YC_ASSERT_TRUE(c != nullptr);
  Capture a, b;
  YC_EXPECT_EQ(Send(c, YC_HTTP_GET, "https://x.test/a", a), YC_OK);
  YC_EXPECT_EQ(Send(c, YC_HTTP_GET, "https://x.test/b", b), YC_OK);
  yc_http_client_destroy(c);
  YC_EXPECT_EQ(a.calls.load(), 1);
  YC_EXPECT_EQ(b.calls.load(), 1);
  YC_EXPECT_EQ(a.error, YC_E_CANCELLED);
  YC_EXPECT_EQ(b.error, YC_E_CANCELLED);
  YC_EXPECT_EQ(fake.cancels.load(), 2);
  yc_http_client_destroy(nullptr);  // NULL 安全
}

YC_TEST(net, timeout_when_transport_never_completes) {
  Fake fake;
  fake.mode = Fake::Mode::kNever;
  Capture cap;
#ifndef YC_TEST_NO_THREADS
  // 有线程构建：内部定时器自动触发
  yc_http_client* c = Create(fake, nullptr, 1, 30);
  YC_ASSERT_TRUE(c != nullptr);
  YC_EXPECT_EQ(Send(c, YC_HTTP_GET, "https://x.test/", cap), YC_OK);
  WaitDone(cap);
  YC_EXPECT_EQ(cap.error, YC_E_TIMEOUT);
  YC_EXPECT_EQ(fake.cancels.load(), 1);
  yc_http_client_destroy(c);
#else
  // 无线程构建：由宿主的 manual 执行器驱动定时任务
  yc_executor_config ecfg;
  yc_executor_config_init(&ecfg);
  ecfg.kind = YC_EXECUTOR_MANUAL;
  yc_executor* ex = nullptr;
  YC_ASSERT_EQ(yc_executor_create(&ecfg, &ex), YC_OK);
  yc_http_client* c = Create(fake, nullptr, 1, 30, ex);
  YC_ASSERT_TRUE(c != nullptr);
  YC_EXPECT_EQ(Send(c, YC_HTTP_GET, "https://x.test/", cap), YC_OK);
  YC_EXPECT_EQ(cap.calls.load(), 0);
  std::this_thread::sleep_for(std::chrono::milliseconds(80));
  int ran = 0;
  ran = yc_executor_run_pending(ex, 0);  // 到期的超时任务，以及随后投递到执行器的 done
  YC_EXPECT_TRUE(ran >= 1);
  if (cap.calls.load() == 0) {
    std::this_thread::sleep_for(std::chrono::milliseconds(5));
    yc_executor_run_pending(ex, 0);
  }
  YC_EXPECT_EQ(cap.calls.load(), 1);
  YC_EXPECT_EQ(cap.error, YC_E_TIMEOUT);
  yc_http_client_destroy(c);
  yc_executor_destroy(ex, 1);
#endif
}

YC_TEST(net, callback_executor_delivers_on_executor_thread) {
  Fake fake;  // send 内同步完成，done 应投递到执行器而不是在 send 里直接调用
  yc_executor_config ecfg;
  yc_executor_config_init(&ecfg);
  ecfg.kind = YC_EXECUTOR_MANUAL;
  yc_executor* ex = nullptr;
  YC_ASSERT_EQ(yc_executor_create(&ecfg, &ex), YC_OK);
  yc_http_client* c = Create(fake, nullptr, 1, 0, ex);
  YC_ASSERT_TRUE(c != nullptr);
  Capture cap;
  YC_EXPECT_EQ(Send(c, YC_HTTP_GET, "https://x.test/", cap), YC_OK);
  YC_EXPECT_EQ(cap.calls.load(), 0);  // 尚未驱动执行器
  int ran = 0;
  ran = yc_executor_run_pending(ex, 0);
  YC_EXPECT_EQ(ran, 1);
  YC_EXPECT_EQ(cap.calls.load(), 1);
  YC_EXPECT_EQ(cap.status, 200);
  // 已投递但未执行时销毁：不再回调
  YC_EXPECT_EQ(Send(c, YC_HTTP_GET, "https://x.test/", cap), YC_OK);
  yc_http_client_destroy(c);
  ran = yc_executor_run_pending(ex, 0);
  YC_EXPECT_EQ(cap.calls.load(), 1);
  yc_executor_destroy(ex, 1);
}

YC_TEST(net, create_rejects_small_struct_size) {
  Fake fake;
  yc_http_client_config cfg;
  yc_http_client_config_init(&cfg);
  cfg.transport = &fake.transport;
  cfg.struct_size = 4;  // 过小
  yc_http_client* bad = nullptr;
  YC_EXPECT_EQ(yc_http_client_create(&cfg, &bad), YC_E_INVALID_ARG);
  YC_EXPECT_TRUE(bad == nullptr);
}

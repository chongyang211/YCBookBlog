// yc.net — HttpClient 编排（MockTransport）单元测试
#include "net/http_client.h"

#include <atomic>
#include <chrono>
#include <functional>
#include <map>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

#include "yc_test.h"

namespace {
using Complete = common::net::Transport::Complete;
using Request = common::net::Request;
using Response = common::net::Response;

class MockTransport : public common::net::Transport {
 public:
  std::mutex mtx;
  std::vector<Request> seen;
  std::map<uint64_t, Complete> pending;
  std::function<void(const Request&, Complete&)> on_send;

  void Send(const Request& req, Complete complete) override {
    std::function<void(const Request&, Complete&)> script;
    {
      std::lock_guard<std::mutex> lk(mtx);
      seen.push_back(req);
      script = on_send;  // 脚本在锁外执行：内部可能再拿锁记录挂起请求
    }
    if (script) script(req, complete);
  }
  void Cancel(uint64_t request_id) override {
    std::lock_guard<std::mutex> lk(mtx);
    auto it = pending.find(request_id);
    if (it == pending.end()) return;
    Response resp;
    resp.error = common::Errc::kCancelled;
    auto complete = it->second;
    pending.erase(it);
    complete(resp);
  }
};

bool WaitFor(const std::atomic<bool>& flag, int timeout_ms = 2000) {
  return yc_test::wait_until([&] { return flag.load(); }, timeout_ms);
}
}  // namespace

YC_TEST(net, get_joins_base_url_and_merges_headers) {
  MockTransport mock;
  mock.on_send = [](const Request&, Complete& complete) {
    Response r;
    r.status = 200;
    r.body = "hi";
    complete(r);
  };
  common::net::Options o;
  o.base_url = "http://mock.local";
  o.transport = &mock;
  std::unique_ptr<common::net::HttpClient> client;
  YC_ASSERT_TRUE(common::net::HttpClient::Create(o, &client).ok());
  client->SetHeader("X-App", "demo");
  client->SetBearer("tok123");

  Request get;
  get.url = "/api/v1/items";
  Response resp;
  std::atomic<bool> done{false};
  uint64_t id = 0;
  YC_EXPECT_TRUE(client->Send(get, [&](const Response& r) { resp = r; done = true; }, &id).ok());
  YC_EXPECT_GE(id, 1u);
  YC_EXPECT_TRUE(done.load());
  YC_EXPECT_TRUE(resp.error == common::Errc::kOk);
  YC_EXPECT_EQ(resp.status, 200);
  YC_EXPECT_EQ(resp.body, "hi");
  YC_EXPECT_EQ(mock.seen[0].url, "http://mock.local/api/v1/items");
  bool has_bearer = false, has_app = false;
  for (const auto& h : mock.seen[0].headers) {
    if (h.name == "Authorization" && h.value == "Bearer tok123") has_bearer = true;
    if (h.name == "X-App" && h.value == "demo") has_app = true;
  }
  YC_EXPECT_TRUE(has_bearer);
  YC_EXPECT_TRUE(has_app);
}

YC_TEST(net, post_passes_body_and_never_retries) {
  MockTransport mock;
  mock.on_send = [](const Request&, Complete& complete) {
    Response r;
    r.status = 503;
    complete(r);
  };
  common::net::Options o;
  o.base_url = "http://mock.local";
  o.transport = &mock;
  o.max_attempts = 3;  // POST 非幂等：即便允许 3 次也只发一次
  std::unique_ptr<common::net::HttpClient> client;
  YC_ASSERT_TRUE(common::net::HttpClient::Create(o, &client).ok());
  Request post;
  post.method = common::net::Method::kPost;
  post.url = "/api/write";
  post.body = R"({"a":1})";
  post.content_type = "application/json";
  Response resp;
  std::atomic<bool> done{false};
  client->Send(post, [&](const Response& r) { resp = r; done = true; });
  YC_EXPECT_TRUE(done.load());
  YC_EXPECT_EQ(resp.status, 503);
  YC_EXPECT_EQ(resp.attempts, 1);
  YC_EXPECT_EQ(mock.seen.size(), 1u);
  YC_EXPECT_EQ(mock.seen[0].body, R"({"a":1})");
  YC_EXPECT_EQ(mock.seen[0].content_type, "application/json");
}

YC_TEST(net, get_retries_5xx_until_success) {
  MockTransport mock;
  int attempts_seen = 0;
  mock.on_send = [&attempts_seen](const Request&, Complete& complete) {
    Response r;
    if (++attempts_seen < 3) {
      r.status = 503;
    } else {
      r.status = 200;
      r.body = "ok-after-retry";
    }
    complete(r);
  };
  common::net::Options o;
  o.base_url = "http://mock.local";
  o.transport = &mock;
  o.max_attempts = 3;
  o.retry_base_ms = 5;
  o.retry_max_ms = 20;
  std::unique_ptr<common::net::HttpClient> client;
  YC_ASSERT_TRUE(common::net::HttpClient::Create(o, &client).ok());
  Request get;
  get.url = "/api/flaky";
  Response resp;
  std::atomic<bool> done{false};
  client->Send(get, [&](const Response& r) { resp = r; done = true; });
  YC_EXPECT_TRUE(WaitFor(done));
  YC_EXPECT_TRUE(resp.error == common::Errc::kOk);
  YC_EXPECT_EQ(resp.status, 200);
  YC_EXPECT_EQ(resp.body, "ok-after-retry");
  YC_EXPECT_EQ(resp.attempts, 3);
  YC_EXPECT_EQ(mock.seen.size(), 3u);
}

YC_TEST(net, cancel_completes_with_cancelled) {
  MockTransport mock;
  mock.on_send = [&mock](const Request& req, Complete& complete) {
    std::lock_guard<std::mutex> lk(mock.mtx);
    mock.pending[req.id] = complete;  // 挂起不回：模拟慢请求
  };
  common::net::Options o;
  o.base_url = "http://mock.local";
  o.transport = &mock;
  std::unique_ptr<common::net::HttpClient> client;
  YC_ASSERT_TRUE(common::net::HttpClient::Create(o, &client).ok());
  Request slow;
  slow.url = "/slow";
  std::atomic<int> error{static_cast<int>(common::Errc::kOk)};
  uint64_t id = 0;
  YC_EXPECT_TRUE(
      client->Send(slow, [&](const Response& r) { error = static_cast<int>(r.error); }, &id).ok());
  YC_EXPECT_TRUE(client->Cancel(id).ok());
  YC_EXPECT_TRUE(
      yc_test::wait_until([&error] { return error.load() == static_cast<int>(common::Errc::kCancelled); }));
  YC_EXPECT_EQ(error.load(), static_cast<int>(common::Errc::kCancelled));
  YC_EXPECT_TRUE(client->Cancel(id).code() == common::Errc::kNotFound);
}

YC_TEST(net, boundaries_no_transport_relative_url_shutdown) {
  MockTransport mock;
  common::net::Options no_transport;
  std::unique_ptr<common::net::HttpClient> bad;
  YC_EXPECT_TRUE(common::net::HttpClient::Create(no_transport, &bad).code() == common::Errc::kInvalidArg);

  common::net::Options o;
  o.transport = &mock;
  std::unique_ptr<common::net::HttpClient> client;
  YC_ASSERT_TRUE(common::net::HttpClient::Create(o, &client).ok());
  Request relative;
  relative.url = "/only/path";
  YC_EXPECT_TRUE(client->Send(relative, [](const Response&) {}).code() == common::Errc::kInvalidArg);
  client->Shutdown();
  YC_EXPECT_TRUE(client->Send(relative, [](const Response&) {}).code() == common::Errc::kState);
}

// common::net::HttpClient — HTTP 请求编排使用示例（宿主注入传输层，无需真实网络）
//
// 演示：MockTransport 注入、base_url 拼接与默认请求头、POST 透传且不重试、
//       5xx 重试到成功、Cancel 取消在途请求、非法参数与关停后的边界返回值
// 编译运行（在 common_core 目录下）：
//   cmake --preset min && cmake --build --preset min
//   ./build/min/examples/common_example_net

#include "net/http_client.h"

#include <atomic>
#include <chrono>
#include <functional>
#include <iostream>
#include <map>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

// 极简断言：失败计数 + 打印，最后统一报 ALL PASS / FAILED
int failed = 0;
#define CHECK(cond)                                                                  \
    do {                                                                             \
        if (cond) {                                                                  \
            std::cout << "  [PASS] " << #cond << "\n";                               \
        } else {                                                                     \
            std::cout << "  [FAIL] " << #cond << "  (line " << __LINE__ << ")\n";    \
            failed++;                                                                \
        }                                                                            \
    } while (0)

// 宿主模拟传输层：记录收到的请求，行为由 on_send 脚本决定；
// Cancel 时对还挂着的请求补一个 kCancelled 响应（库会忽略迟到的 complete）
class MockTransport : public common::net::Transport {
 public:
  std::mutex mtx;
  std::vector<common::net::Request> seen;                 // 每次尝试都记一笔
  std::map<uint64_t, Complete> pending;                   // 挂起未完成的请求
  std::function<void(const common::net::Request&, Complete&)> on_send;

  void Send(const common::net::Request& req, Complete complete) override {
    std::function<void(const common::net::Request&, Complete&)> script;
    {
      std::lock_guard<std::mutex> lk(mtx);
      seen.push_back(req);
      script = on_send;  // on_send 在锁外调用：脚本内部可能再拿锁（如记录挂起请求）
    }
    if (script) script(req, complete);
  }

  void Cancel(uint64_t request_id) override {
    std::lock_guard<std::mutex> lk(mtx);
    auto it = pending.find(request_id);
    if (it == pending.end()) return;  // 不认识的编号：空操作
    common::net::Response resp;
    resp.error = common::Errc::kCancelled;
    auto complete = it->second;
    pending.erase(it);
    complete(resp);
  }
};

int main() {
    using common::Errc;
    using common::net::HttpClient;
    using common::net::Method;
    using common::net::Options;
    using common::net::Request;
    using common::net::Response;
    using common::net::Transport;

    MockTransport mock;

    // -----------------------------------------------------------------------
    // 1. GET：base_url 拼接、默认请求头（含 Bearer）、同步完成
    // -----------------------------------------------------------------------
    std::cout << "=== 1. GET 与默认头 ===\n";
    mock.on_send = [](const Request&, Transport::Complete& complete) {
        Response resp;  // 立即完成：done 在 Send 调用栈内被调用
        resp.status = 200;
        resp.body = "hi";
        complete(resp);
    };
    Options opts;
    opts.base_url = "http://mock.local";
    opts.transport = &mock;
    std::unique_ptr<HttpClient> client;
    CHECK(HttpClient::Create(opts, &client).ok());
    client->SetHeader("X-App", "demo");
    client->SetBearer("tok123");

    Request get;
    get.method = Method::kGet;
    get.url = "/api/v1/items";
    Response resp;
    uint64_t req_id = 0;
    CHECK(client->Send(get, [&resp](const Response& r) { resp = r; }, &req_id).ok());
    CHECK(req_id >= 1);
    CHECK(resp.error == Errc::kOk);
    CHECK(resp.status == 200);
    CHECK(resp.body == "hi");
    CHECK(mock.seen[0].url == "http://mock.local/api/v1/items");  // 已拼成绝对地址
    bool has_bearer = false, has_app = false;
    for (const auto& h : mock.seen[0].headers) {
        if (h.name == "Authorization" && h.value == "Bearer tok123") has_bearer = true;
        if (h.name == "X-App" && h.value == "demo") has_app = true;
    }
    CHECK(has_bearer);
    CHECK(has_app);

    // 绝对地址按原样透传，不再拼 base_url
    Request absolute;
    absolute.url = "http://other.example/x";
    client->Send(absolute, [](const Response&) {});
    CHECK(mock.seen.back().url == "http://other.example/x");

    // -----------------------------------------------------------------------
    // 2. POST：body / content_type 透传；非幂等方法即使 5xx 也不重试
    // -----------------------------------------------------------------------
    std::cout << "=== 2. POST 透传不重试 ===\n";
    mock.seen.clear();
    mock.on_send = [](const Request&, Transport::Complete& complete) {
        Response r;
        r.status = 503;
        complete(r);
    };
    Options post_opts;
    post_opts.base_url = "http://mock.local";
    post_opts.transport = &mock;
    post_opts.max_attempts = 3;   // 允许 3 次，但 POST 非幂等：只发一次
    std::unique_ptr<HttpClient> post_client;
    CHECK(HttpClient::Create(post_opts, &post_client).ok());
    Request post;
    post.method = Method::kPost;
    post.url = "/api/write";
    post.body = R"({"a":1})";
    post.content_type = "application/json";
    Response post_resp;
    post_client->Send(post, [&post_resp](const Response& r) { post_resp = r; });
    CHECK(post_resp.status == 503);
    CHECK(post_resp.attempts == 1);
    CHECK(mock.seen.size() == 1);
    CHECK(mock.seen[0].body == R"({"a":1})");
    CHECK(mock.seen[0].content_type == "application/json");

    // -----------------------------------------------------------------------
    // 3. GET 5xx 重试：前两次 503，第三次 200，attempts 记录尝试次数
    // -----------------------------------------------------------------------
    std::cout << "=== 3. 5xx 重试到成功 ===\n";
    mock.seen.clear();
    int attempts_seen = 0;
    mock.on_send = [&attempts_seen](const Request&, Transport::Complete& complete) {
        Response r;
        if (++attempts_seen < 3) {
            r.status = 503;  // retry_on_5xx 默认 true：GET 幂等，允许重试
        } else {
            r.status = 200;
            r.body = "ok-after-retry";
        }
        complete(r);
    };
    Options retry_opts;
    retry_opts.base_url = "http://mock.local";
    retry_opts.transport = &mock;
    retry_opts.max_attempts = 3;
    retry_opts.retry_base_ms = 5;   // 缩短退避，示例快速跑完
    retry_opts.retry_max_ms = 20;
    std::unique_ptr<HttpClient> retry_client;
    CHECK(HttpClient::Create(retry_opts, &retry_client).ok());
    Request flaky;
    flaky.method = Method::kGet;
    flaky.url = "/api/flaky";
    Response retry_resp;
    std::atomic<bool> retry_done{false};
    retry_client->Send(flaky, [&](const Response& r) {
        retry_resp = r;
        retry_done = true;  // 重试经内部定时器异步进行，等 done 回调
    });
    for (int i = 0; i < 200 && !retry_done.load(); ++i) {
        std::this_thread::sleep_for(std::chrono::milliseconds(10));  // 最多等 2 秒
    }
    CHECK(retry_done.load());
    CHECK(retry_resp.error == Errc::kOk);
    CHECK(retry_resp.status == 200);
    CHECK(retry_resp.body == "ok-after-retry");
    CHECK(retry_resp.attempts == 3);
    CHECK(mock.seen.size() == 3);

    // -----------------------------------------------------------------------
    // 4. Cancel：在途请求以 kCancelled 收尾；重复取消返回 kNotFound
    // -----------------------------------------------------------------------
    std::cout << "=== 4. 取消在途请求 ===\n";
    mock.seen.clear();
    {
        std::lock_guard<std::mutex> lk(mock.mtx);
        mock.pending.clear();
    }
    mock.on_send = [&mock](const Request& req, Transport::Complete& complete) {
        std::lock_guard<std::mutex> lk(mock.mtx);
        mock.pending[req.id] = complete;  // 挂起不回：模拟慢请求
    };
    Options slow_opts;
    slow_opts.base_url = "http://mock.local";
    slow_opts.transport = &mock;
    std::unique_ptr<HttpClient> slow_client;
    CHECK(HttpClient::Create(slow_opts, &slow_client).ok());
    Request slow;
    slow.url = "/slow";
    std::atomic<int> cancel_state{static_cast<int>(Errc::kOk)};
    uint64_t slow_id = 0;
    CHECK(slow_client->Send(slow, [&cancel_state](const Response& r) {
              cancel_state = static_cast<int>(r.error);
          }, &slow_id).ok());
    CHECK(slow_client->Cancel(slow_id).ok());
    for (int i = 0; i < 100 && cancel_state.load() == static_cast<int>(Errc::kOk); ++i) {
        std::this_thread::sleep_for(std::chrono::milliseconds(10));  // done 可能稍后调用
    }
    CHECK(cancel_state.load() == static_cast<int>(Errc::kCancelled));
    CHECK(slow_client->Cancel(slow_id).code() == Errc::kNotFound);

    // -----------------------------------------------------------------------
    // 5. 边界：无 transport 建不了、相对路径无 base_url 拒发、关停后 kState
    // -----------------------------------------------------------------------
    std::cout << "=== 5. 边界返回值 ===\n";
    Options no_transport;  // transport 为空
    std::unique_ptr<HttpClient> bad;
    CHECK(HttpClient::Create(no_transport, &bad).code() == Errc::kInvalidArg);

    Options plain_opts;
    plain_opts.transport = &mock;
    std::unique_ptr<HttpClient> plain;
    CHECK(HttpClient::Create(plain_opts, &plain).ok());
    Request relative;
    relative.url = "/only/path";  // 相对路径但没有 base_url
    CHECK(plain->Send(relative, [](const Response&){}).code() == Errc::kInvalidArg);
    plain->Shutdown();
    CHECK(plain->Send(relative, [](const Response&){}).code() == Errc::kState);

    std::cout << "########## common::net 示例 " << (failed == 0 ? "ALL PASS" : "FAILED")
              << " ##########\n";
    return failed == 0 ? 0 : 1;
}

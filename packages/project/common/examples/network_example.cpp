// common::network — 通用网络库使用示例（可直接运行）
//
// 设计借鉴：OkHttp（拦截器链）、Retrofit（Response<T>）、axios（链式构造）
//   HttpClient  链式请求：client.Get("/x").Query(...).Header(...).Send()
//   Interceptor 拦截器：日志 / 公共 Header / 鉴权 / 重试 / 签名（横切关注可插拔）
//   ApiClient   JSON API：api.Post<Resp>("/path", req) 一行拿到业务结构体
//   Upload/Download、同步/异步（回调 + future）、超时与重试
//
// 编译运行（在 common 目录下）：
//   cmake -S . -B build -DCMAKE_BUILD_TYPE=Release && cmake --build build -j
//   ./build/examples/common_example_network
//
// 示例使用内置 MiniTestServer（本机起一个真实 HTTP 服务），无需外网。

#include "network/api_client.h"
#include "network/http_client.h"
#include "network/interceptor.h"
#include "network/mini_test_server.h"

#include <atomic>
#include <chrono>
#include <fstream>
#include <iostream>
#include <memory>
#include <string>
#include <thread>
#include <vector>
#include "nlohmann/json.hpp"

// 极简线程安全日志
struct Logger {
    static std::mutex& mtx() {
        static std::mutex m;
        return m;
    }

    template <typename... Args>
    static void info(Args&&... args) {
        std::lock_guard<std::mutex> lock(mtx());
        std::cout << "[" << std::this_thread::get_id() << "] ";
        (std::cout << ... << std::forward<Args>(args));
        std::cout << "\n";
    }
};

int net_failed = 0;
#define NET_CHECK(cond)                                                              \
    do {                                                                             \
        if (cond) {                                                                  \
            Logger::info("  [PASS] ", #cond);                                        \
        } else {                                                                     \
            Logger::info("  [FAIL] ", #cond, "  (line ", __LINE__, ")");             \
            net_failed++;                                                            \
        }                                                                            \
    } while (0)

// 内置测试服务器地址：由 main() 启动服务器后填入
std::string g_net_server_url;

// 业务结构体：与 ApiClient 约定一致（ToJson / FromJson）
namespace entity {

struct CreateUserReq {
    std::string name;
    int         age = 0;
    nlohmann::json ToJson() const { return {{"name", name}, {"age", age}}; }
};

struct CreateUserResp {
    std::string name;
    int         age = 0;
    static CreateUserResp FromJson(const nlohmann::json& j) {
        CreateUserResp r;
        if (j.contains("body")) {
            r.name = j["body"].value("name", "");
            r.age  = j["body"].value("age", 0);
        }
        return r;
    }
};

struct UploadResp {
    std::string filename;
    size_t      size = 0;
    static UploadResp FromJson(const nlohmann::json& j) {
        UploadResp r;
        r.filename = j.value("filename", "");
        r.size     = j.value("size", 0);
        return r;
    }
};

}  // namespace entity

// 计数拦截器：放在重试拦截器之后（更靠近网络层），每次真实请求 +1
class CountingInterceptor : public http::Interceptor {
 public:
    explicit CountingInterceptor(int& count) : count_(count) {}
    http::Response Intercept(http::Chain& chain) override {
        count_++;
        return chain.Proceed();
    }

 private:
    int& count_;
};

// 1. 链式请求构造（requests/axios 风格）
void demo_net_fluent() {
    Logger::info("=== 网络 1. 链式构造 Fluent API ===");

    http::HttpClient client(g_net_server_url);
    auto r1 = client.Get("/get")
                  .Query({{"id", "42"}, {"verbose", "true"}})
                  .Header("X-Client", "demo")
                  .Timeout(std::chrono::seconds(5))
                  .Send();
    auto j1 = nlohmann::json::parse(r1.body);
    NET_CHECK(r1.Ok());
    NET_CHECK(j1["query"]["id"] == "42");

    auto r2 = client.Post("/echo")
                  .Body(R"({"name":"robot","ver":3})")
                  .Header("X-Trace", "abc-123")
                  .Send();
    auto j2 = nlohmann::json::parse(r2.body);
    NET_CHECK(r2.Ok());
    NET_CHECK(j2["body"]["name"] == "robot");
}

// 2. 拦截器链（OkHttp 风格）
void demo_net_interceptor() {
    Logger::info("=== 网络 2. 拦截器链（日志/Header/鉴权/签名/重试）===");

    std::vector<std::string> logs;
    http::ClientConfig cfg;
    cfg.logger         = [&logs](const std::string& s) { logs.push_back(s); };
    cfg.enable_logging = true;
    cfg.retry          = http::RetryPolicy{3, std::chrono::milliseconds(50)};

    http::HttpClient client(g_net_server_url, cfg);
    client.AddInterceptor(std::make_shared<http::interceptor::HeaderInterceptor>(
        http::Headers{{"X-App", "demo-app"}}));
    client.AddInterceptor(std::make_shared<http::interceptor::BearerAuthInterceptor>("tk-9527"));
    // 签名外置：不同接口需要不同签名算法时，挂多个 SigningInterceptor 即可
    client.AddInterceptor(std::make_shared<http::interceptor::SigningInterceptor>(
        [](const std::string& m, const std::string& path, const std::string& body) {
            return "SIGN(" + m + "," + path + "," + std::to_string(body.size()) + ")";
        }));

    auto r3 = client.Get("/get").Query({{"auth", "1"}}).Send();
    NET_CHECK(r3.Ok());
    NET_CHECK(logs.size() >= 2);
    Logger::info("  日志样例: ", logs.empty() ? "" : logs.front());

    int attempts = 0;
    client.AddInterceptor(std::make_shared<CountingInterceptor>(attempts));
    size_t before = logs.size();
    client.Get("/status/500").Send();
    size_t log_added = logs.size() - before;
    NET_CHECK(attempts == 3);    // 真实请求 3 次
    NET_CHECK(log_added == 2);   // 外层日志只呈现 1 组（重试对它透明，与 OkHttp 一致）
    Logger::info("  真实请求次数=", attempts, "，外层日志条数=", log_added, "（重试对最外层透明）");
}

// 3. Response<T> 泛型响应（Retrofit 风格）
void demo_net_generic() {
    Logger::info("=== 网络 3. Response<T> 泛型响应 ===");

    api::ApiClient api(g_net_server_url);
    entity::CreateUserReq req{"xiaoming", 18};
    auto resp = api.Post<entity::CreateUserResp>("/echo", req);
    NET_CHECK(resp.IsSuccess());
    NET_CHECK(resp.Data().name == "xiaoming");
    NET_CHECK(resp.Data().age == 18);
    Logger::info("  Post<CreateUserResp> -> name=", resp.Data().name, " age=", resp.Data().age);

    auto bad = api.Get<entity::CreateUserResp>("/status/500");
    NET_CHECK(!bad.IsSuccess());
    NET_CHECK(bad.status_code == 500);
}

// 4. 上传 / 下载
void demo_net_file() {
    Logger::info("=== 网络 4. 上传（Multipart）/ 下载 ===");

    {
        std::ofstream("/tmp/common_network_upload.txt") << "hello-common-network";
    }
    api::ApiClient api(g_net_server_url);
    auto up = api.Upload("/upload", "file", "/tmp/common_network_upload.txt");
    NET_CHECK(up.Ok());
    NET_CHECK(up.data["filename"] == "common_network_upload.txt");
    Logger::info("  upload -> ", up.data.dump());

    auto dl = api.Download("/get", "/tmp/common_network_download.json");
    NET_CHECK(dl.Ok());
    std::ifstream in("/tmp/common_network_download.json");
    std::string content((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    NET_CHECK(!content.empty());
}

// 5. 超时控制
void demo_net_timeout() {
    Logger::info("=== 网络 5. 超时控制 ===");

    http::HttpClient client(g_net_server_url);
    auto slow = client.Get("/slow")
                    .Query({{"ms", "800"}})
                    .Timeout(std::chrono::milliseconds(200))
                    .Send();
    NET_CHECK(!slow.Ok());
    NET_CHECK(slow.status_code == 0);  // 网络层失败
    Logger::info("  timeout error: ", slow.error);
}

// 6. 异步：回调 + future
void demo_net_async() {
    Logger::info("=== 网络 6. 异步（回调 / future）===");

    http::HttpClient client(g_net_server_url);
    std::atomic<int> cb_count{0};
    client.Get("/get").Query({{"async", "cb"}}).SendAsync([&](http::Response r) {
        if (r.Ok()) cb_count++;
    });
    for (int i = 0; i < 100 && cb_count == 0; i++) {
        std::this_thread::sleep_for(std::chrono::milliseconds(20));
    }
    NET_CHECK(cb_count == 1);

    auto fut = client.Post("/echo").Body(R"({"future":true})").SendAsync();
    auto fr  = fut.get();
    NET_CHECK(fr.Ok());
    NET_CHECK(nlohmann::json::parse(fr.body)["body"]["future"] == true);
}

int main() {
    // 内置 mini 服务器：无需外网即可验证全部网络能力
    http::test::MiniTestServer server;
    if (!server.Start()) {
        Logger::info("[mini server] 启动失败");
        return 1;
    }
    g_net_server_url = server.base_url();
    Logger::info("########## common::network 用法示例 开始（内置服务器 ",
                 g_net_server_url, "）##########");

    demo_net_fluent();
    demo_net_interceptor();
    demo_net_generic();
    demo_net_file();
    demo_net_timeout();
    demo_net_async();

    Logger::info("########## common::network 用法示例 ",
                 (net_failed == 0 ? "ALL PASS" : "FAILED"), " ##########");
    server.Stop();
    return net_failed == 0 ? 0 : 1;
}

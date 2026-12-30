// yc.network — HttpClient / ApiClient / MiniTestServer 单元测试（仅 network+json 构建含本套件）
#include "network/api_client.h"
#include "network/http_client.h"
#include "network/interceptor.h"
#include "network/mini_test_server.h"

#include <fstream>
#include <memory>
#include <string>

#include "nlohmann/json.hpp"
#include "yc_test.h"

namespace {
http::test::MiniTestServer& Server() {
  static std::unique_ptr<http::test::MiniTestServer> server = [] {
    auto s = std::make_unique<http::test::MiniTestServer>();
    if (!s->Start()) std::fprintf(stderr, "mini test server failed to start\n");
    return s;
  }();
  return *server;
}
std::string Url() { return Server().base_url(); }

struct EchoReq {
  std::string name;
  nlohmann::json ToJson() const { return {{"name", name}}; }
};
struct EchoResp {
  std::string name;
  static EchoResp FromJson(const nlohmann::json& j) {
    EchoResp e;
    if (j.contains("body")) e.name = j["body"].value("name", "");
    return e;
  }
};
}  // namespace

YC_TEST(network, fluent_get_and_post_echo) {
  http::HttpClient client(Url());
  auto r1 = client.Get("/get").Query({{"id", "42"}}).Header("X-Client", "test").Send();
  YC_EXPECT_TRUE(r1.Ok());
  const auto j1 = nlohmann::json::parse(r1.body);
  YC_EXPECT_TRUE(j1["query"]["id"] == "42");

  auto r2 = client.Post("/echo").Body(R"({"name":"robot"})").Send();
  YC_EXPECT_TRUE(r2.Ok());
  const auto j2 = nlohmann::json::parse(r2.body);
  YC_EXPECT_TRUE(j2["body"]["name"] == "robot");
}

YC_TEST(network, interceptors_and_retry_visibility) {
  int attempts = 0;
  class Counting : public http::Interceptor {
   public:
    explicit Counting(int& c) : c_(c) {}
    http::Response Intercept(http::Chain& chain) override {
      c_++;
      return chain.Proceed();
    }

   private:
    int& c_;
  };

  http::ClientConfig cfg;
  cfg.retry = http::RetryPolicy{3, std::chrono::milliseconds(20)};
  http::HttpClient client(Url(), cfg);
  client.AddInterceptor(std::make_shared<http::interceptor::BearerAuthInterceptor>("tk-test"));
  client.AddInterceptor(std::make_shared<Counting>(attempts));
  const auto r = client.Get("/status/500").Send();
  YC_EXPECT_FALSE(r.Ok());
  YC_EXPECT_EQ(r.status_code, 500);
  YC_EXPECT_EQ(attempts, 3);  // 重试 3 次真实请求
}

YC_TEST(network, generic_response_and_error) {
  api::ApiClient api(Url());
  auto ok = api.Post<EchoResp>("/echo", EchoReq{"tester"});
  YC_EXPECT_TRUE(ok.IsSuccess());
  YC_EXPECT_EQ(ok.Data().name, "tester");
  auto bad = api.Get<EchoResp>("/status/500");
  YC_EXPECT_FALSE(bad.IsSuccess());
  YC_EXPECT_EQ(bad.status_code, 500);
}

YC_TEST(network, upload_download_and_timeout) {
  {
    std::ofstream("/tmp/common_network_test_upload.txt") << "hello-common-network";
  }
  api::ApiClient api(Url());
  auto up = api.Upload("/upload", "file", "/tmp/common_network_test_upload.txt");
  YC_EXPECT_TRUE(up.Ok());
  YC_EXPECT_EQ(up.data.value("filename", ""), "common_network_test_upload.txt");

  auto dl = api.Download("/get", "/tmp/common_network_test_download.json");
  YC_EXPECT_TRUE(dl.Ok());
  std::ifstream in("/tmp/common_network_test_download.json");
  std::string content((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
  YC_EXPECT_FALSE(content.empty());

  http::HttpClient client(Url());
  auto slow = client.Get("/slow").Query({{"ms", "500"}}).Timeout(std::chrono::milliseconds(150)).Send();
  YC_EXPECT_FALSE(slow.Ok());
  YC_EXPECT_EQ(slow.status_code, 0);  // 网络层失败（超时）
}

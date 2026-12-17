// network_url_test —— DEV-10 network.url 拆解
#include "box/box.h"
#include "support/json.hpp"

#include <gtest/gtest.h>
#include <string>

namespace j = box::json;

namespace {

class NetworkUrlTest : public ::testing::Test {
protected:
    box_runtime* rt_ = nullptr;

    void SetUp() override {
        rt_ = box_runtime_create();
        ASSERT_NE(rt_, nullptr);
    }
    void TearDown() override { box_runtime_destroy(rt_); }

    j::Value run(const std::string& request) {
        char* r = box_invoke(rt_, "network.url", request.c_str());
        EXPECT_NE(r, nullptr) << (r ? "" : box_last_error(rt_));
        if (!r) return j::Value();
        std::string err;
        j::Value v = j::Value::parse(r, &err);
        box_free(r);
        EXPECT_TRUE(err.empty()) << "bad json: " << err;
        return v;
    }

    j::Value run_ok(const std::string& request) {
        j::Value v = run(request);
        EXPECT_TRUE(v.find("ok") && v.find("ok")->as_bool())
            << "network.url failure: " << (v.find("error") ? v.find("error")->as_string() : "");
        return v;
    }

    std::string run_bad(const std::string& request) {
        j::Value v = run(request);
        EXPECT_TRUE(v.find("ok") && !v.find("ok")->as_bool());
        return v.find("error") ? v.find("error")->as_string() : "";
    }
};

TEST_F(NetworkUrlTest, FullUrl) {
    const j::Value v =
        run_ok(R"({"text":"https://user:pass@example.com:8443/path/to?a=1&b=%E4%BD%A0&c#frag"})");
    EXPECT_EQ(v.find("protocol")->as_string(), "https");
    EXPECT_EQ(v.find("userinfo")->as_string(), "user:pass");
    EXPECT_EQ(v.find("host")->as_string(), "example.com");
    EXPECT_EQ(v.find("port")->as_number(), 8443);
    EXPECT_TRUE(v.find("port_defaulted") && !v.find("port_defaulted")->as_bool());
    EXPECT_EQ(v.find("path")->as_string(), "/path/to");
    const j::Value* q = v.find("query");
    ASSERT_NE(q, nullptr);
    ASSERT_EQ(q->items().size(), size_t(3));
    EXPECT_EQ(q->items()[0].items()[0].as_string(), "a");
    EXPECT_EQ(q->items()[0].items()[1].as_string(), "1");
    EXPECT_EQ(q->items()[1].items()[1].as_string(), "你"); // %E4%BD%A0
    EXPECT_EQ(q->items()[2].items()[0].as_string(), "c");
    EXPECT_EQ(q->items()[2].items()[1].as_string(), "");
    EXPECT_EQ(v.find("hash")->as_string(), "#frag");
}

TEST_F(NetworkUrlTest, SchemeAddedAndDefaults) {
    const j::Value v = run_ok(R"({"text":"example.com/path"})");
    EXPECT_TRUE(v.find("scheme_added") && v.find("scheme_added")->as_bool());
    EXPECT_EQ(v.find("protocol")->as_string(), "https");
    EXPECT_EQ(v.find("host")->as_string(), "example.com");
    EXPECT_EQ(v.find("port")->as_number(), 443);
    EXPECT_TRUE(v.find("port_defaulted")->as_bool());
    EXPECT_EQ(v.find("path")->as_string(), "/path");
    // http 默认端口 80
    const j::Value h = run_ok(R"({"text":"http://example.com"})");
    EXPECT_EQ(h.find("port")->as_number(), 80);
    EXPECT_EQ(h.find("path")->as_string(), "/");
    EXPECT_FALSE(h.find("scheme_added")->as_bool());
}

TEST_F(NetworkUrlTest, Ipv6LiteralAndPlusDecoding) {
    const j::Value v = run_ok(R"({"text":"http://[::1]:8080/x?a+b=1%262"})");
    EXPECT_EQ(v.find("host")->as_string(), "::1");
    EXPECT_EQ(v.find("port")->as_number(), 8080);
    const j::Value* q = v.find("query");
    ASSERT_NE(q, nullptr);
    ASSERT_EQ(q->items().size(), size_t(1));
    EXPECT_EQ(q->items()[0].items()[0].as_string(), "a b"); // + → 空格
    EXPECT_EQ(q->items()[0].items()[1].as_string(), "1&2"); // %26 → &
}

TEST_F(NetworkUrlTest, Errors) {
    EXPECT_NE(run_bad(R"({"text":"http://[::1/x"})").find("方括号"), std::string::npos);
    EXPECT_NE(run_bad(R"({"text":"http://a::b"})").find("方括号"), std::string::npos);
    EXPECT_NE(run_bad(R"({"text":"http://example.com:abc"})").find("端口"), std::string::npos);
    EXPECT_NE(run_bad(R"({"text":"http://example.com:99999"})").find("端口"), std::string::npos);
    EXPECT_NE(run_bad(R"({"text":""})").find("text"), std::string::npos);
}

} // namespace

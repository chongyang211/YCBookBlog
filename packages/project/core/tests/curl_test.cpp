// curl_test —— DEV-11 devtools.curl parse/gen
#include "box/box.h"
#include "support/json.hpp"

#include <gtest/gtest.h>
#include <string>

namespace j = box::json;

namespace {

class CurlTest : public ::testing::Test {
protected:
    box_runtime* rt_ = nullptr;

    void SetUp() override {
        rt_ = box_runtime_create();
        ASSERT_NE(rt_, nullptr);
    }
    void TearDown() override { box_runtime_destroy(rt_); }

    j::Value run(const std::string& request) {
        char* r = box_invoke(rt_, "devtools.curl", request.c_str());
        EXPECT_NE(r, nullptr) << (r ? "" : box_last_error(rt_));
        if (!r) return j::Value();
        std::string err;
        j::Value v = j::Value::parse(r, &err);
        box_free(r);
        EXPECT_TRUE(err.empty()) << "bad json: " << err;
        return v;
    }

    j::Value parse(const std::string& cmd) {
        j::Value v = run(R"({"op":"parse","text":)" + j::Value(cmd).dump() + "}");
        EXPECT_TRUE(v.find("ok") && v.find("ok")->as_bool())
            << "curl parse failure: " << (v.find("error") ? v.find("error")->as_string() : "");
        return v;
    }

    std::string parse_err(const std::string& cmd) {
        j::Value v = run(R"({"op":"parse","text":)" + j::Value(cmd).dump() + "}");
        EXPECT_TRUE(v.find("ok") && !v.find("ok")->as_bool());
        return v.find("error") ? v.find("error")->as_string() : "";
    }

    std::string gen_curl(const j::Value& request) {
        j::Value v = run(R"({"op":"gen","lang":"curl","request":)" + request.dump() + "}");
        EXPECT_TRUE(v.find("ok") && v.find("ok")->as_bool())
            << "curl gen failure: " << (v.find("error") ? v.find("error")->as_string() : "");
        return v.find("code") ? v.find("code")->as_string() : "";
    }

    static const j::Value& req_of(const j::Value& parsed) { return *parsed.find("request"); }
};

TEST_F(CurlTest, ParseGetWithQuery) {
    const j::Value v = parse("curl 'https://example.com/a?x=1&y=%E4%BD%A0'");
    const j::Value& req = req_of(v);
    EXPECT_EQ(req.find("method")->as_string(), "GET");
    EXPECT_EQ(req.find("url")->as_string(), "https://example.com/a");
    const j::Value& q = *req.find("query");
    ASSERT_EQ(q.items().size(), 2u);
    EXPECT_EQ(q.items()[0].items()[1].as_string(), "1");
    EXPECT_EQ(q.items()[1].items()[1].as_string(), "你"); // %XX 解码，+ 保留
    EXPECT_EQ(req.find("body")->as_string(), "");
}

TEST_F(CurlTest, ParsePostMultiData) {
    const j::Value v = parse("curl -d 'a=1' --data-raw 'b=2' https://x.y/p");
    const j::Value& req = req_of(v);
    EXPECT_EQ(req.find("method")->as_string(), "POST"); // -d 隐含 POST
    EXPECT_EQ(req.find("body")->as_string(), "a=1&b=2"); // 多 -d 用 & 拼接
}

TEST_F(CurlTest, ParseMethodOverride) {
    const j::Value v = parse("curl -X PUT -d 'x' https://x.y/p");
    EXPECT_EQ(req_of(v).find("method")->as_string(), "PUT");
    const j::Value h = parse("curl -I https://x.y/p");
    EXPECT_EQ(req_of(h).find("method")->as_string(), "HEAD");
    // -X 连写形式
    const j::Value g = parse("curl -XDELETE https://x.y/p");
    EXPECT_EQ(req_of(g).find("method")->as_string(), "DELETE");
}

TEST_F(CurlTest, ParseHeadersAndQuotes) {
    const j::Value v =
        parse(R"(curl -H 'K1: V1' -H "K2: V 2" -H 'X-Empty:' https://x.y/p)");
    const j::Value& hs = *req_of(v).find("headers");
    ASSERT_EQ(hs.items().size(), 3u);
    EXPECT_EQ(hs.items()[0].items()[0].as_string(), "K1");
    EXPECT_EQ(hs.items()[0].items()[1].as_string(), "V1");
    EXPECT_EQ(hs.items()[1].items()[1].as_string(), "V 2"); // 双引号内空格保留
    EXPECT_EQ(hs.items()[2].items()[1].as_string(), "");
}

TEST_F(CurlTest, ParseBasicAuth) {
    const j::Value v = parse("curl -u alice:secret https://x.y/p");
    const j::Value& auth = *req_of(v).find("auth");
    EXPECT_EQ(auth.find("type")->as_string(), "basic");
    EXPECT_EQ(auth.find("user")->as_string(), "alice");
    EXPECT_EQ(auth.find("pass")->as_string(), "secret");
    // 无冒号：只有用户名
    const j::Value w = parse("curl -u bob https://x.y/p");
    EXPECT_EQ(w.find("request")->find("auth")->find("pass")->as_string(), "");
}

TEST_F(CurlTest, ParseDataUrlencode) {
    const j::Value v = parse("curl --data-urlencode 'q=a b&c' https://x.y/search");
    const j::Value& req = req_of(v);
    EXPECT_EQ(req.find("method")->as_string(), "POST");
    EXPECT_EQ(req.find("body")->as_string(), "q=a%20b%26c"); // value 已 percent 编码
    EXPECT_NE(v.find("notes"), nullptr);
}

TEST_F(CurlTest, ParseUserAgentAndReferer) {
    const j::Value v = parse("curl -A 'UA 1.0' -e https://ref.x/ https://x.y/p");
    const j::Value& hs = *req_of(v).find("headers");
    ASSERT_EQ(hs.items().size(), 2u);
    EXPECT_EQ(hs.items()[0].items()[0].as_string(), "User-Agent");
    EXPECT_EQ(hs.items()[1].items()[0].as_string(), "Referer");
}

TEST_F(CurlTest, ParseErrors) {
    EXPECT_NE(parse_err("curl --bogus https://x.y").find("不支持的旗标"), std::string::npos);
    EXPECT_NE(parse_err("curl $(whoami)").find("不支持"), std::string::npos);
    EXPECT_NE(parse_err("curl `id`").find("反引号"), std::string::npos);
    EXPECT_NE(parse_err("curl https://a | jq").find("管道"), std::string::npos);
    EXPECT_NE(parse_err("curl https://a https://b").find("多个 URL"), std::string::npos);
    EXPECT_NE(parse_err("curl 'https://a' 'https://b'").find("多个 URL"), std::string::npos);
    EXPECT_NE(parse_err("curl -H 'NoColon' https://x.y").find("头名"), std::string::npos);
    EXPECT_NE(parse_err("curl").find("URL"), std::string::npos);
    EXPECT_NE(parse_err("wget https://x.y").find("不是 curl"), std::string::npos);
    EXPECT_NE(parse_err("curl 'x.y'").find("协议"), std::string::npos);
    EXPECT_NE(parse_err("curl 'https://a").find("未闭合"), std::string::npos);
}

TEST_F(CurlTest, GenCurl) {
    j::Value req = j::Value::object();
    req.set("method", "POST");
    req.set("url", "https://x.y/p");
    j::Value hs = j::Value::array();
    j::Value h = j::Value::array();
    h.push(j::Value("X-Token"));
    h.push(j::Value("abc"));
    hs.push(std::move(h));
    req.set("headers", std::move(hs));
    req.set("body", "a=1&b='x'");
    const std::string code = gen_curl(req);
    EXPECT_NE(code.find("-X POST"), std::string::npos);
    EXPECT_NE(code.find("--data-raw"), std::string::npos);
    // shell 单引号转义：' → '\''
    EXPECT_NE(code.find("'\\''"), std::string::npos);
    EXPECT_NE(code.find("-H 'X-Token: abc'"), std::string::npos);
}

TEST_F(CurlTest, GenAuthAndQuery) {
    j::Value req = j::Value::object();
    req.set("method", "GET");
    req.set("url", "https://x.y/p");
    j::Value q = j::Value::array();
    j::Value pair = j::Value::array();
    pair.push(j::Value("a b"));
    pair.push(j::Value("1"));
    q.push(std::move(pair));
    req.set("query", std::move(q));
    j::Value auth = j::Value::object();
    auth.set("type", "basic");
    auth.set("user", "alice");
    auth.set("pass", "sec:ret");
    req.set("auth", std::move(auth));
    const std::string code = gen_curl(req);
    // query 合并回 URL 并 percent 编码
    EXPECT_NE(code.find("https://x.y/p?a%20b=1"), std::string::npos);
    // auth 还原为 -u（user:pass 可含冒号，取第一个冒号切分）
    EXPECT_NE(code.find("-u 'alice:sec:ret'"), std::string::npos);
}

TEST_F(CurlTest, GenFetchAndPython) {
    j::Value req = j::Value::object();
    req.set("method", "POST");
    req.set("url", "https://x.y/p");
    req.set("body", "line1\nline2");
    const j::Value f = run(R"({"op":"gen","lang":"fetch","request":)" + req.dump() + "}");
    const std::string fs = f.find("code")->as_string();
    EXPECT_NE(fs.find("await fetch("), std::string::npos);
    EXPECT_NE(fs.find("method: \"POST\""), std::string::npos);
    EXPECT_NE(fs.find("line1\\nline2"), std::string::npos); // JS 字符串换行转义
    const j::Value p = run(R"({"op":"gen","lang":"python","request":)" + req.dump() + "}");
    const std::string ps = p.find("code")->as_string();
    EXPECT_NE(ps.find("requests.request("), std::string::npos);
    EXPECT_NE(ps.find("'POST'"), std::string::npos);
    // 不支持的 lang
    const j::Value bad =
        run(R"({"op":"gen","lang":"go","request":{"url":"https://x.y"}})");
    EXPECT_TRUE(bad.find("ok") && !bad.find("ok")->as_bool());
}

TEST_F(CurlTest, GenParseRoundtrip) {
    // parse → gen(curl) → parse 等价（plan §4 口径）
    const j::Value v1 = parse("curl -X POST -H 'K: V' -u alice:pw --data-raw 'a=1&b=2' "
                              "'https://x.y/p?z=%E4%BD%A0'");
    const std::string code = gen_curl(req_of(v1));
    const j::Value v2 = parse(code);
    const j::Value& r1 = req_of(v1);
    const j::Value& r2 = req_of(v2);
    EXPECT_EQ(r1.find("method")->as_string(), r2.find("method")->as_string());
    EXPECT_EQ(r1.find("url")->as_string(), r2.find("url")->as_string());
    EXPECT_EQ(r1.find("body")->as_string(), r2.find("body")->as_string());
    const j::Value& q1 = *r1.find("query");
    const j::Value& q2 = *r2.find("query");
    ASSERT_EQ(q1.items().size(), q2.items().size());
    EXPECT_EQ(q1.items()[0].items()[0].as_string(), q2.items()[0].items()[0].as_string());
    EXPECT_EQ(q1.items()[0].items()[1].as_string(), q2.items()[0].items()[1].as_string());
    const j::Value& hs1 = *r1.find("headers");
    const j::Value& hs2 = *r2.find("headers");
    ASSERT_EQ(hs1.items().size(), hs2.items().size());
    EXPECT_EQ(hs1.items()[0].items()[0].as_string(), hs2.items()[0].items()[0].as_string());
    EXPECT_EQ(hs1.items()[0].items()[1].as_string(), hs2.items()[0].items()[1].as_string());
    const j::Value& a2 = *r2.find("auth");
    EXPECT_EQ(a2.find("type")->as_string(), "basic");
    EXPECT_EQ(a2.find("user")->as_string(), "alice");
    EXPECT_EQ(a2.find("pass")->as_string(), "pw");
}

TEST_F(CurlTest, GenErrors) {
    const j::Value no_url = run(R"({"op":"gen","request":{"method":"GET"}})");
    EXPECT_TRUE(no_url.find("ok") && !no_url.find("ok")->as_bool());
    const j::Value bad_url =
        run(R"({"op":"gen","request":{"url":"x.y/no-scheme"}})");
    EXPECT_TRUE(bad_url.find("ok") && !bad_url.find("ok")->as_bool());
    const j::Value no_req = run(R"({"op":"gen"})");
    EXPECT_TRUE(no_req.find("ok") && !no_req.find("ok")->as_bool());
}

TEST_F(CurlTest, OpUnknownRejected) {
    const j::Value v = run(R"({"op":"bogus"})");
    EXPECT_TRUE(v.find("ok") && !v.find("ok")->as_bool());
}

} // namespace

// codec_v2_test —— DEV-8 codec 扩展方法（base64url/base85/html_entity/unicode/ascii/rot13）
// 期望值由 python3 base64/标准库实算生成。
#include "box/box.h"
#include "support/json.hpp"

#include <gtest/gtest.h>
#include <string>

namespace j = box::json;

namespace {

class CodecV2Test : public ::testing::Test {
protected:
    void SetUp() override {
        rt_ = box_runtime_create();
        ASSERT_NE(rt_, nullptr);
    }
    void TearDown() override { box_runtime_destroy(rt_); }

    j::Value run(const std::string& request) {
        char* r = box_invoke(rt_, "devtools.codec", request.c_str());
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
            << "codec failure: "
            << (v.find("error") ? v.find("error")->as_string() : "");
        return v;
    }

    std::string run_bad(const std::string& request) {
        j::Value v = run(request);
        EXPECT_TRUE(v.find("ok") && !v.find("ok")->as_bool());
        return v.find("error") ? v.find("error")->as_string() : "";
    }

    static std::string enc(const char* method, const char* text) {
        return std::string(R"({"text":")") + text + R"(","method":")" + method +
                           R"(","op":"encode"})";
    }

    box_runtime* rt_ = nullptr;
};

} // namespace

TEST_F(CodecV2Test, Base64UrlVariants) {
    // python: base64.urlsafe_b64encode('百宝箱') → 55m-5a6d566x（无填充）
    j::Value v = run_ok(std::string(
        R"({"text":"百宝箱","method":"base64url","op":"encode","urlsafe":true,"padding":true})"));
    EXPECT_EQ(v.find("text")->as_string(), "55m-5a6d566x");
    // 标准字母表：'+' 保留（55m+5a6d566x）
    j::Value s = run_ok(std::string(
        R"({"text":"百宝箱","method":"base64url","op":"encode","urlsafe":false,"padding":true})"));
    EXPECT_EQ(s.find("text")->as_string(), "55m+5a6d566x");
    // 无填充
    j::Value np = run_ok(std::string(
        R"({"text":"ab","method":"base64url","op":"encode","urlsafe":true,"padding":false})"));
    EXPECT_EQ(np.find("text")->as_string(), "YWI");
    // 解码宽容两种字母表与缺填充
    j::Value d1 = run_ok(
        R"({"text":"55m-5a6d566x","method":"base64url","op":"decode"})");
    EXPECT_EQ(d1.find("text")->as_string(), "百宝箱");
    j::Value d2 = run_ok(
        R"({"text":"55m+5a6d566x","method":"base64url","op":"decode"})");
    EXPECT_EQ(d2.find("text")->as_string(), "百宝箱");
    j::Value d3 = run_ok(R"({"text":"YWI","method":"base64url","op":"decode"})");
    EXPECT_EQ(d3.find("text")->as_string(), "ab");
}

TEST_F(CodecV2Test, Base85Ascii85) {
    // python: base64.a85encode(b'Hello world') → 87cURD]j7BEbo7
    j::Value v = run_ok(R"({"text":"Hello world","method":"base85","op":"encode"})");
    EXPECT_EQ(v.find("text")->as_string(), "87cURD]j7BEbo7");
    j::Value w = run_ok(
        R"({"text":"Hello world","method":"base85","op":"encode","wrapper":true})");
    EXPECT_EQ(w.find("text")->as_string(), "<~87cURD]j7BEbo7~>");
    // 部分组：b'ab' → @:B（3 字符）
    j::Value s = run_ok(R"({"text":"ab","method":"base85","op":"encode"})");
    EXPECT_EQ(s.find("text")->as_string(), "@:B");
    // 往返
    j::Value d = run_ok(R"({"text":"87cURD]j7BEbo7","method":"base85","op":"decode"})");
    EXPECT_EQ(d.find("text")->as_string(), "Hello world");
    j::Value dw = run_ok(
        R"({"text":"<~87cURD]j7BEbo7~>","method":"base85","op":"decode"})");
    EXPECT_EQ(dw.find("text")->as_string(), "Hello world");
    // z 缩写不支持
    EXPECT_NE(run_bad(R"({"text":"z","method":"base85","op":"decode"})").find("缩写"),
              std::string::npos);
}

TEST_F(CodecV2Test, HtmlEntityRoundtrip) {
    j::Value v = run_ok(
        R"({"text":"<a href=\"x\">百&人</a>","method":"html_entity","op":"encode"})");
    EXPECT_EQ(v.find("text")->as_string(),
              "&lt;a href=&quot;x&quot;&gt;&#x767E;&amp;&#x4EBA;&lt;/a&gt;");
    j::Value d = run_ok(
        R"({"text":"&lt;a href=&quot;x&quot;&gt;&#x767E;&amp;&#x4EBA;&lt;/a&gt;","method":"html_entity","op":"decode"})");
    EXPECT_EQ(d.find("text")->as_string(), "<a href=\"x\">百&人</a>");
    // 命名实体 + 十进制实体（nbsp = U+00A0，© = U+00A9，☃ = U+2603）
    j::Value d2 = run_ok(
        R"({"text":"&amp;&lt;&nbsp;&#169;&#x2603;","method":"html_entity","op":"decode"})");
    EXPECT_EQ(d2.find("text")->as_string(),
              "&<\xc2\xa0\xc2\xa9\xe2\x98\x83");
    // 未知实体报错
    EXPECT_NE(run_bad(R"({"text":"&nope;","method":"html_entity","op":"decode"})")
                  .find("未知命名实体"),
              std::string::npos);
}

TEST_F(CodecV2Test, UnicodeEscapeWithSurrogatePair) {
    // 非 ASCII 转义；😀（U+1F600）拆代理对
    j::Value v = run_ok(R"({"text":"A百😀","method":"unicode","op":"encode"})");
    EXPECT_EQ(v.find("text")->as_string(), "A\\u767E\\uD83D\\uDE00");
    j::Value d = run_ok(
        R"({"text":"A\\u767E\\uD83D\\uDE00","method":"unicode","op":"decode"})");
    EXPECT_EQ(d.find("text")->as_string(), "A百😀");
    // 孤立高位代理报错
    EXPECT_NE(run_bad(R"({"text":"\\uD83D","method":"unicode","op":"decode"})")
                  .find("代理"),
              std::string::npos);
    // 码点列表（style=list）
    j::Value list = run_ok(
        R"({"text":"A百","method":"unicode","op":"encode","style":"list"})");
    EXPECT_EQ(list.find("text")->as_string(), "U+0041  A\nU+767E  百\n");
}

TEST_F(CodecV2Test, AsciiTable) {
    j::Value v = run_ok(R"({"text":"AB","method":"ascii","op":"encode"})");
    EXPECT_EQ(v.find("text")->as_string(),
              "65     0x41   A\n"
              "66     0x42   B\n");
}

TEST_F(CodecV2Test, Rot13) {
    j::Value v = run_ok(R"({"text":"Hello, World!","method":"rot13","op":"encode"})");
    EXPECT_EQ(v.find("text")->as_string(), "Uryyb, Jbeyq!");
    // rot13 自反：decode 同结果
    j::Value d = run_ok(R"({"text":"Uryyb, Jbeyq!","method":"rot13","op":"decode"})");
    EXPECT_EQ(d.find("text")->as_string(), "Hello, World!");
}

TEST_F(CodecV2Test, Base32Rfc4648Vectors) {
    // RFC 4648 §10
    const struct { const char* in; const char* out; } k_vec[] = {
        {"f", "MY======"},
        {"fo", "MZXQ===="},
        {"foo", "MZXW6==="},
        {"foob", "MZXW6YQ="},
        {"fooba", "MZXW6YTB"},
        {"foobar", "MZXW6YTBOI======"},
    };
    for (const auto& tc : k_vec) {
        j::Value v = run_ok(enc("base32", tc.in));
        EXPECT_EQ(v.find("text")->as_string(), tc.out) << "input: " << tc.in;
    }
}

TEST_F(CodecV2Test, NewMethodsDecodeErrors) {
    EXPECT_NE(run_bad(R"({"text":"%zz","method":"base64url","op":"decode"})")
                  .find("非法"),
              std::string::npos);
    EXPECT_NE(run_bad(R"({"text":"&","method":"html_entity","op":"decode"})").find("';'"),
              std::string::npos);
    // ascii 单向：op=decode 也返回码表（op 被忽略，不报错）
    j::Value ascii_dec = run_ok(R"({"text":"A","method":"ascii","op":"decode"})");
    EXPECT_EQ(ascii_dec.find("text")->as_string(), "65     0x41   A\n");
}

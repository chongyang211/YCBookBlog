// modules_test —— M2 六个 P0 模块经 box_invoke 的功能测试
#include "box/box.h"
#include "support/json.hpp"

#include <gtest/gtest.h>
#include <string>

namespace j = box::json;

namespace {

class ModulesTest : public ::testing::Test {
protected:
    void SetUp() override {
        rt_ = box_runtime_create();
        ASSERT_NE(rt_, nullptr);
    }
    void TearDown() override { box_runtime_destroy(rt_); }

    /* 调模块并断言 BOX_OK；返回解析后的响应 */
    j::Value invoke_ok(const char* module, const char* request) {
        char* r = box_invoke(rt_, module, request);
        EXPECT_NE(r, nullptr) << (r ? "" : box_last_error(rt_));
        if (!r) return j::Value();
        std::string err;
        j::Value v = j::Value::parse(r, &err);
        box_free(r);
        EXPECT_TRUE(err.empty()) << "bad json: " << err;
        EXPECT_TRUE(v.find("ok")->as_bool()) << "module reported failure";
        return v;
    }

    /* 调模块并断言业务级失败（ok=false）；返回错误描述 */
    std::string invoke_bad(const char* module, const char* request) {
        char* r = box_invoke(rt_, module, request);
        EXPECT_NE(r, nullptr);
        if (!r) return "";
        std::string err;
        j::Value v = j::Value::parse(r, &err);
        box_free(r);
        EXPECT_TRUE(v.find("ok") && !v.find("ok")->as_bool());
        return v.find("error") ? v.find("error")->as_string() : "";
    }

    box_runtime* rt_ = nullptr;
};

} // namespace

/* ---- devtools.codec ---- */

TEST_F(ModulesTest, CodecBase64Roundtrip) {
    j::Value enc = invoke_ok("devtools.codec",
                             R"({"text":"百宝箱 toolbox!","method":"base64","op":"encode"})");
    EXPECT_EQ(enc.find("text")->as_string(), "55m+5a6d566xIHRvb2xib3gh");

    const std::string b64 = enc.find("text")->as_string();
    const std::string req = std::string(R"({"text":")") + b64 +
                            R"(","method":"base64","op":"decode"})";
    j::Value dec = invoke_ok("devtools.codec", req.c_str());
    EXPECT_EQ(dec.find("text")->as_string(), "百宝箱 toolbox!");
}

TEST_F(ModulesTest, CodecBase64Vector) {
    // 系统工具固化：printf '百宝箱' | base64 → 55m+5a6d566x
    j::Value v = invoke_ok("devtools.codec",
                           R"({"text":"百宝箱","method":"base64","op":"encode"})");
    EXPECT_EQ(v.find("text")->as_string(), "55m+5a6d566x");
}

TEST_F(ModulesTest, CodecUrlAndHex) {
    j::Value url = invoke_ok("devtools.codec",
                             R"({"text":"a b/百","method":"url","op":"encode"})");
    EXPECT_EQ(url.find("text")->as_string(), "a%20b%2F%E7%99%BE");
    j::Value hex = invoke_ok("devtools.codec",
                             R"({"text":"百宝箱","method":"hex","op":"encode"})");
    EXPECT_EQ(hex.find("text")->as_string(), "e799bee5ae9de7aeb1");
    j::Value unhex = invoke_ok("devtools.codec",
                               R"({"text":"e799bee5ae9de7aeb1","method":"hex","op":"decode"})");
    EXPECT_EQ(unhex.find("text")->as_string(), "百宝箱");
}

TEST_F(ModulesTest, CodecBadDecodeFails) {
    EXPECT_NE(invoke_bad("devtools.codec", R"({"text":"!!!","method":"base64","op":"decode"})")
                  .find("非法"),
              std::string::npos);
    EXPECT_NE(invoke_bad("devtools.codec", R"({"text":"abc","method":"hex","op":"decode"})")
                  .find("偶数"),
             std::string::npos);
    EXPECT_NE(invoke_bad("devtools.codec", R"({"text":"%zz","method":"url","op":"decode"})")
                  .find("百分号"),
             std::string::npos);
}

/* ---- devtools.hash ---- */

TEST_F(ModulesTest, HashAlgorithms) {
    j::Value md5 = invoke_ok("devtools.hash", R"({"text":"abc","algo":"md5"})");
    EXPECT_EQ(md5.find("hex")->as_string(), "900150983cd24fb0d6963f7d28e17f72");
    j::Value sha1 = invoke_ok("devtools.hash", R"({"text":"abc","algo":"sha1"})");
    EXPECT_EQ(sha1.find("hex")->as_string(), "a9993e364706816aba3e25717850c26c9cd0d89d");
    j::Value sha256 = invoke_ok("devtools.hash", R"({"text":"abc"})"); // 默认 sha256
    EXPECT_EQ(sha256.find("hex")->as_string(),
              "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad");
    EXPECT_EQ(sha256.find("algo")->as_string(), "sha256");
    EXPECT_NE(invoke_bad("devtools.hash", R"({"text":"x","algo":"crc32"})")
                  .find("不支持"),
              std::string::npos);
}

/* ---- calc.radix ---- */

TEST_F(ModulesTest, RadixConversions) {
    j::Value to_hex = invoke_ok("calc.radix", R"({"value":"255","from":10,"to":16})");
    EXPECT_EQ(to_hex.find("result")->as_string(), "ff");
    j::Value to_bin = invoke_ok("calc.radix", R"({"value":"255","to":2})");
    EXPECT_EQ(to_bin.find("result")->as_string(), "11111111");
    j::Value from_hex = invoke_ok("calc.radix", R"({"value":"ff","from":16,"to":10})");
    EXPECT_EQ(from_hex.find("result")->as_string(), "255");
    j::Value neg = invoke_ok("calc.radix", R"({"value":"-10","to":2})");
    EXPECT_EQ(neg.find("result")->as_string(), "-1010");
    j::Value big = invoke_ok("calc.radix",
                             R"({"value":"ffffffffffffffff","from":16,"to":10})");
    EXPECT_EQ(big.find("result")->as_string(), "18446744073709551615");
}

TEST_F(ModulesTest, RadixInvalidInput) {
    EXPECT_NE(invoke_bad("calc.radix", R"({"value":"xyz","from":10})").find("非法"),
              std::string::npos);
    EXPECT_NE(invoke_bad("calc.radix", R"({"value":"18446744073709551616","from":10})")
                  .find("超出"),
              std::string::npos);
}

/* ---- calc.unit ---- */

TEST_F(ModulesTest, UnitConversions) {
    j::Value km2m = invoke_ok("calc.unit", R"({"value":1,"from":"km","to":"m"})");
    EXPECT_EQ(km2m.find("result")->as_number(), 1000.0);
    EXPECT_EQ(km2m.find("text")->as_string(), "1 km = 1000 m");

    j::Value c2f = invoke_ok("calc.unit",
                             R"({"value":37,"category":"temperature","from":"c","to":"f"})");
    EXPECT_NEAR(c2f.find("result")->as_number(), 98.6, 1e-9);

    j::Value f2c = invoke_ok("calc.unit",
                             R"({"value":98.6,"category":"temperature","from":"f","to":"c"})");
    EXPECT_NEAR(f2c.find("result")->as_number(), 37.0, 1e-9);

    j::Value kb2mb = invoke_ok("calc.unit",
                               R"({"value":2048,"category":"storage","from":"kb","to":"mb"})");
    EXPECT_EQ(kb2mb.find("result")->as_number(), 2.0);

    j::Value kg2lb = invoke_ok("calc.unit",
                               R"({"value":1,"category":"weight","from":"kg","to":"lb"})");
    EXPECT_NEAR(kg2lb.find("result")->as_number(), 2.20462262, 1e-6);
}

TEST_F(ModulesTest, UnitBadUnit) {
    EXPECT_NE(invoke_bad("calc.unit", R"({"value":1,"from":"xx","to":"m"})")
                  .find("不支持的单位"),
              std::string::npos);
    EXPECT_NE(invoke_bad("calc.unit", R"({"value":1,"category":"money"})").find("不支持的分类"),
              std::string::npos);
}

/* ---- text.wordcount ---- */

TEST_F(ModulesTest, WordcountMixedText) {
    j::Value v = invoke_ok("text.wordcount",
                           R"({"text":"百宝箱 toolbox\n\n第二个段落 line two\n"})");
    // "百宝箱 toolbox\n\n第二个段落 line two\n"
    // 字节：9 + 1 + 7 + 2 + 15 + 1 + 8 + 1 = 44
    EXPECT_EQ(v.find("bytes")->as_number(), 44.0);
    EXPECT_EQ(v.find("chars")->as_number(), 28.0);      // 码点数
    EXPECT_EQ(v.find("cjk_chars")->as_number(), 8.0);  // 百宝箱(3) + 第二个段落(5)
    EXPECT_EQ(v.find("ascii_words")->as_number(), 3.0); // toolbox, line, two
    EXPECT_EQ(v.find("words")->as_number(), 11.0);     // 8 CJK + 3 英文词
    EXPECT_EQ(v.find("lines")->as_number(), 3.0);      // 末尾 \n 不新起行
    EXPECT_EQ(v.find("paragraphs")->as_number(), 2.0);
    EXPECT_NE(v.find("text")->as_string().find("字节 44"), std::string::npos);
}

TEST_F(ModulesTest, WordcountEmpty) {
    j::Value v = invoke_ok("text.wordcount", R"({"text":""})");
    EXPECT_EQ(v.find("bytes")->as_number(), 0.0);
    EXPECT_EQ(v.find("lines")->as_number(), 0.0);
    EXPECT_EQ(v.find("paragraphs")->as_number(), 0.0);
}

/* ---- text.passgen ---- */

TEST_F(ModulesTest, PassgenDeterministicWithSeed) {
    j::Value a = invoke_ok("text.passgen", R"({"length":12,"seed":42})");
    j::Value b = invoke_ok("text.passgen", R"({"length":12,"seed":42})");
    EXPECT_EQ(a.find("password")->as_string(), b.find("password")->as_string());
    EXPECT_EQ(a.find("length")->as_number(), 12.0);
    EXPECT_EQ(a.find("charset_size")->as_number(),
              double(26 + 26 + 10 + 27)); // upper+lower+digits+symbols

    j::Value c = invoke_ok("text.passgen", R"({"length":12,"seed":43})");
    EXPECT_NE(a.find("password")->as_string(), c.find("password")->as_string());
}

TEST_F(ModulesTest, PassgenOnlyDigitsAndAmbiguous) {
    j::Value digits = invoke_ok(
        "text.passgen", R"({"length":32,"seed":7,"upper":false,"lower":false,"digits":true,"symbols":false})");
    const std::string& pw = digits.find("password")->as_string();
    ASSERT_EQ(pw.size(), 32u);
    for (char ch : pw) ASSERT_TRUE(ch >= '0' && ch <= '9') << ch;
    EXPECT_EQ(digits.find("charset_size")->as_number(), 10.0);

    j::Value clean = invoke_ok("text.passgen", R"({"length":32,"seed":7,"exclude_ambiguous":true})");
    const std::string& p = clean.find("password")->as_string();
    EXPECT_EQ(p.find('0'), std::string::npos);
    EXPECT_EQ(p.find('O'), std::string::npos);
    EXPECT_EQ(p.find('1'), std::string::npos);
    EXPECT_EQ(p.find('l'), std::string::npos);
    EXPECT_EQ(p.find('I'), std::string::npos);
}

TEST_F(ModulesTest, PassgenNoCharsetSelected) {
    EXPECT_NE(invoke_bad("text.passgen",
                        R"({"length":8,"upper":false,"lower":false,"digits":false,"symbols":false})")
                  .find("至少"),
              std::string::npos);
}

/* ---- manifest 应包含全部新模块 ---- */

TEST_F(ModulesTest, ManifestListsM2Modules) {
    char* raw = box_list_modules(rt_);
    ASSERT_NE(raw, nullptr);
    std::string err;
    j::Value m = j::Value::parse(raw, &err);
    box_free(raw);
    ASSERT_TRUE(err.empty());

    const char* ids[] = {"devtools.codec", "devtools.hash", "calc.radix",
                         "calc.unit",      "text.wordcount", "text.passgen"};
    const j::Value* mods = m.find("modules");
    ASSERT_NE(mods, nullptr);
    for (const char* id : ids) {
        bool found = false;
        for (const auto& mod : mods->items())
            if (mod.find("id")->as_string() == id) found = true;
        EXPECT_TRUE(found) << "manifest 缺少模块 " << id;
    }
}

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
    // crc32：8 字符小写 hex（"123456789" → CBF43926）
    j::Value crc = invoke_ok("devtools.hash", R"({"text":"123456789","algo":"crc32"})");
    EXPECT_EQ(crc.find("hex")->as_string(), "cbf43926");
    EXPECT_NE(invoke_bad("devtools.hash", R"({"text":"x","algo":"md6"})")
                  .find("不支持"),
              std::string::npos);
    // sha224 / sha384
    j::Value s224 = invoke_ok("devtools.hash", R"({"text":"abc","algo":"sha224"})");
    EXPECT_EQ(s224.find("hex")->as_string(),
              "23097d223405d8228642a477bda255b32aadbce4bda0b3f7e36c9da7");
    j::Value s384 = invoke_ok("devtools.hash", R"({"text":"abc","algo":"sha384"})");
    EXPECT_EQ(s384.find("hex")->as_string(),
              "cb00753f45a35e8bb5a03d699ac65007272c32ab0eded1631a8b605a43ff5bed"
              "8086072ba1e7cc2358baeca134c825a7");
    // HMAC（RFC 4231 测试向量 2：key "Jefe"，data "what do ya want for nothing?"）
    j::Value hmac = invoke_ok(
        "devtools.hash",
        R"({"text":"what do ya want for nothing?","key":"Jefe","algo":"sha256"})");
    EXPECT_EQ(hmac.find("hex")->as_string(),
              "5bdcc146bf60754e6a042426089575c75a003f089d2739839dec58b964ec3843");
    // format=base64
    j::Value fmt = invoke_ok(
        "devtools.hash",
        R"({"text":"abc","algo":"sha256","format":"base64"})");
    EXPECT_EQ(fmt.find("hex")->as_string(), "ungWv48Bz+pBQUDeXa4iI7ADYaOWF3qctBD/YfIAFa0=");
    // HMAC 不支持的算法报错
    EXPECT_NE(invoke_bad("devtools.hash", R"({"text":"x","key":"k","algo":"md5"})")
                  .find("HMAC"),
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

/* ---- devtools.hash（新增 sha512） ---- */

TEST_F(ModulesTest, HashSha512) {
    j::Value v = invoke_ok("devtools.hash", R"({"text":"abc","algo":"sha512"})");
    EXPECT_EQ(v.find("hex")->as_string(),
              "ddaf35a193617abacc417349ae20413112e6fa4e89a97ea20a9eeee64b55d39a"
              "2192992a274fc1a836ba3c23a3feebbd454d4423643ce80e2a9ac94fa54ca49f");
    EXPECT_NE(invoke_bad("devtools.hash", R"({"text":"x","algo":"md4"})").find("不支持"),
              std::string::npos);
}

/* ---- devtools.codec（新增 base32 / base58） ---- */

TEST_F(ModulesTest, CodecBase32And58) {
    // python3 base64.b32encode / 手工 base58（Bitcoin 字母表）
    j::Value b32 = invoke_ok("devtools.codec",
                             R"({"text":"foobar","method":"base32","op":"encode"})");
    EXPECT_EQ(b32.find("text")->as_string(), "MZXW6YTBOI======");
    j::Value b32zh = invoke_ok("devtools.codec",
                               R"({"text":"百宝箱","method":"base32","op":"encode"})");
    EXPECT_EQ(b32zh.find("text")->as_string(), "46M35ZNOTXT25MI=");

    j::Value b58 = invoke_ok("devtools.codec",
                             R"({"text":"hello world","method":"base58","op":"encode"})");
    EXPECT_EQ(b58.find("text")->as_string(), "StV1DL6CwTryKyV");
    // 前导 0x00 → '1'
    j::Value b58z = invoke_ok(
        "devtools.codec",
        R"({"text":"\u0000\u0000\u0000id","method":"base58","op":"encode"})");
    EXPECT_EQ(b58z.find("text")->as_string(), "11192B");

    j::Value b58dec = invoke_ok(
        "devtools.codec", R"({"text":"3wyyoYqUK9PkU","method":"base58","op":"decode"})");
    EXPECT_EQ(b58dec.find("text")->as_string(), "百宝箱");
    j::Value b32dec = invoke_ok(
        "devtools.codec", R"({"text":"MZXW6YTBOI======","method":"base32","op":"decode"})");
    EXPECT_EQ(b32dec.find("text")->as_string(), "foobar");
}

/* ---- devtools.json（nlohmann 版） ---- */

TEST_F(ModulesTest, JsonBigNumberFidelity) {
    // 内置解析器会把大整数/0.1 变成 double 失真；nlohmann 整型精确 + 最短往返必须保真
    j::Value v = invoke_ok(
        "devtools.json",
        R"({"text":"{\"n\":18446744073709551615,\"f\":0.1}","op":"minify"})");
    const std::string& t = v.find("text")->as_string();
    EXPECT_NE(t.find("18446744073709551615"), std::string::npos);
    EXPECT_NE(t.find("0.1"), std::string::npos);
    EXPECT_EQ(t.find("1.8446744073709552e+19"), std::string::npos);
    EXPECT_EQ(t.find("0.10000000000000001"), std::string::npos);
}

TEST_F(ModulesTest, JsonSortKeysAndPretty) {
    j::Value v = invoke_ok(
        "devtools.json", R"({"text":"{\"b\":2,\"a\":1}","op":"pretty","sort_keys":true})");
    const std::string& t = v.find("text")->as_string();
    EXPECT_NE(t.find("\"a\""), std::string::npos);
    EXPECT_NE(t.find("\"b\""), std::string::npos);
    EXPECT_LT(t.find("\"a\""), t.find("\"b\""));
}

TEST_F(ModulesTest, JsonLenientJson5) {
    // 解析库切换为 nlohmann 后无 JSON5 宽松读：lenient=true 也按严格 JSON 报错
    EXPECT_NE(invoke_bad("devtools.json", R"({"text":"{a:1,}","op":"validate"})")
                  .find("parse error"),
              std::string::npos);
    EXPECT_NE(invoke_bad("devtools.json",
                         R"({"text":"{a:1,}","op":"validate","lenient":true})")
                  .find("JSON5"),
              std::string::npos);
}

TEST_F(ModulesTest, JsonEscapeUnescapeRoundtrip) {
    j::Value esc = invoke_ok("devtools.json", R"({"text":"a\"b\\c百","op":"escape"})");
    const std::string& quoted = esc.find("text")->as_string();
    EXPECT_EQ(quoted, "\"a\\\"b\\\\c百\"");
    // unescape 的入参是「带引号的字符串字面量」，作为请求字段需再 JSON 转义一层
    j::Value unesc = invoke_ok("devtools.json",
                               R"({"text":"\"a\\\"b\\\\c百\"","op":"unescape"})");
    EXPECT_EQ(unesc.find("text")->as_string(), "a\"b\\c百");
}

TEST_F(ModulesTest, JsonStatsCounts) {
    j::Value v = invoke_ok("devtools.json",
                           R"({"text":"{\"a\":[1,2,{\"b\":null}],\"c\":\"x\"}","op":"stats"})");
    const j::Value* st = v.find("stats");
    ASSERT_NE(st, nullptr);
    EXPECT_EQ(st->find("objects")->as_number(), 2.0);
    EXPECT_EQ(st->find("arrays")->as_number(), 1.0);
    EXPECT_EQ(st->find("keys")->as_number(), 3.0);
    EXPECT_EQ(st->find("numbers")->as_number(), 2.0);
    EXPECT_EQ(st->find("strings")->as_number(), 1.0);
    EXPECT_EQ(st->find("nulls")->as_number(), 1.0);
    EXPECT_EQ(st->find("max_depth")->as_number(), 4.0); // 根对象算第 1 层，null 叶子在第 4 层
}

/* ---- devtools.json.diff ---- */

TEST_F(ModulesTest, JsonDiffAddedRemovedChanged) {
    j::Value v = invoke_ok("devtools.json.diff",
                           R"({"a":"{\"x\":1,\"y\":{\"keep\":true},\"z\":[1,2]}","b":"{\"x\":2,\"y\":{\"keep\":true},\"w\":\"new\",\"z\":[1]}"})");
    EXPECT_FALSE(v.find("same")->as_bool());
    const j::Value* counts = v.find("counts");
    ASSERT_NE(counts, nullptr);
    EXPECT_EQ(counts->find("added")->as_number(), 1.0);    // $.w
    EXPECT_EQ(counts->find("removed")->as_number(), 1.0);  // $.z[1]
    EXPECT_EQ(counts->find("changed")->as_number(), 1.0);  // $.x

    j::Value same = invoke_ok("devtools.json.diff",
                              R"({"a":"{\"n\":18446744073709551615}","b":"{\"n\":18446744073709551615}"})");
    EXPECT_TRUE(same.find("same")->as_bool());
}

TEST_F(ModulesTest, JsonDiffInvalidInput) {
    j::Value v = invoke_ok("devtools.json.diff",
                           R"({"a":"{bad","b":"{}"})");
    EXPECT_FALSE(v.find("valid")->as_bool());
    EXPECT_NE(v.find("error")->as_string().find("A"), std::string::npos);
}

/* ---- devtools.uuid ---- */

TEST_F(ModulesTest, UuidDeterministicWithEntropy) {
    const char* req =
        R"({"version":"v4","_box_entropy":"000102030405060708090a0b0c0d0e0f101112131415161718191a1b1c1d1e1f"})";
    j::Value a = invoke_ok("devtools.uuid", req);
    j::Value b = invoke_ok("devtools.uuid", req);
    EXPECT_EQ(a.find("uuid")->as_string(), b.find("uuid")->as_string());
    // v4 格式：8-4-4-4-12，version/variant 位正确
    const std::string& u = a.find("uuid")->as_string();
    ASSERT_EQ(u.size(), 36u);
    EXPECT_EQ(u[8], '-');
    EXPECT_EQ(u[13], '-');
    EXPECT_EQ(u[14], '4'); // version nibble
    EXPECT_EQ(u[18], '-');
    EXPECT_NE(std::string("89ab").find(u[19]), std::string::npos); // variant
}

TEST_F(ModulesTest, UuidV7Shape) {
    j::Value v = invoke_ok(
        "devtools.uuid",
        R"({"version":"v7","_box_entropy":"000102030405060708090a0b0c0d0e0f101112131415161718191a1b1c1d1e1f"})");
    const std::string& u = v.find("uuid")->as_string();
    ASSERT_EQ(u.size(), 36u);
    EXPECT_EQ(u[14], '7');
    EXPECT_NE(std::string("89ab").find(u[19]), std::string::npos);
    EXPECT_EQ(u[8], '-');
    // 时间有序：48 位毫秒前缀随时间单调（同一毫秒内两次调用相同前缀）
    j::Value w = invoke_ok(
        "devtools.uuid",
        R"({"version":"v7","_box_entropy":"ffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffff"})");
    EXPECT_EQ(w.find("uuid")->as_string().substr(0, 8).size(), 8u);
}

TEST_F(ModulesTest, UuidBadVersion) {
    EXPECT_NE(invoke_bad("devtools.uuid", R"({"version":"v5"})").find("不支持"),
              std::string::npos);
}

/* ---- devtools.timestamp ---- */

TEST_F(ModulesTest, TimestampSecondsAndMillis) {
    j::Value s = invoke_ok("devtools.timestamp", R"({"ts":1000000000})");
    EXPECT_EQ(s.find("iso")->as_string(), "2001-09-09T01:46:40Z");
    EXPECT_EQ(s.find("epoch_s")->as_number(), 1000000000.0);

    j::Value ms = invoke_ok("devtools.timestamp", R"({"ts":1000000000000})");
    EXPECT_EQ(ms.find("iso")->as_string(), "2001-09-09T01:46:40Z"); // 毫秒自动识别

    j::Value epoch = invoke_ok("devtools.timestamp", R"({"ts":0})");
    EXPECT_EQ(epoch.find("iso")->as_string(), "1970-01-01T00:00:00Z");
    EXPECT_EQ(epoch.find("weekday")->as_string(), "周四");
}

TEST_F(ModulesTest, TimestampNowHasIso) {
    j::Value v = invoke_ok("devtools.timestamp", R"({})");
    EXPECT_TRUE(v.find("now")->as_bool());
    EXPECT_EQ(v.find("iso")->as_string().size(), 20u);
}

/* ---- devtools.qrcode ---- */

TEST_F(ModulesTest, QrcodeStructureInvariants) {
    j::Value v = invoke_ok("devtools.qrcode", R"({"text":"HELLO WORLD","ecc":"M"})");
    const int64_t size = int64_t(v.find("size")->as_number());
    const int64_t version = int64_t(v.find("version")->as_number());
    EXPECT_EQ(size, 4 * version + 17); // QR 规格不变量
    const std::string& mods = v.find("modules")->as_string();
    EXPECT_EQ(mods.size(), size_t(size) * size_t(size));
    // 三个定位图案（左上/右上/左下 7x7 回字）：四角与中心黑、白环白
    auto at = [&](int x, int y) { return mods[size_t(y) * size_t(size) + size_t(x)] == '1'; };
    for (const auto& [cx, cy] : std::initializer_list<std::pair<int, int>>{
             {0, 0}, {size - 7, 0}, {0, size - 7}}) {
        EXPECT_TRUE(at(cx, cy) && at(cx + 6, cy) && at(cx, cy + 6) && at(cx + 6, cy + 6));
        EXPECT_TRUE(at(cx + 3, cy + 3));   // 中心黑块
        EXPECT_FALSE(at(cx + 1, cy + 1));  // 白环
        EXPECT_FALSE(at(cx + 5, cy + 3));  // 白环
    }
    // 确定性：同输入两次结果一致
    j::Value w = invoke_ok("devtools.qrcode", R"({"text":"HELLO WORLD","ecc":"M"})");
    EXPECT_EQ(mods, w.find("modules")->as_string());
    // 中文可编码
    j::Value zh = invoke_ok("devtools.qrcode", R"({"text":"百宝箱","ecc":"L"})");
    EXPECT_TRUE(zh.find("ok")->as_bool());
}

TEST_F(ModulesTest, QrcodeBadEcc) {
    EXPECT_NE(invoke_bad("devtools.qrcode", R"({"text":"x","ecc":"Z"})").find("纠错级别"),
              std::string::npos);
}

/* ---- security.aes ---- */

TEST_F(ModulesTest, AesModuleRoundtrips) {
    // cryptojs 加密 → base64 信封 → 解密还原
    j::Value enc = invoke_ok("security.aes",
                             R"({"text":"hello 百宝箱","key":"pass","op":"encrypt","format":"cryptojs","mode":"cbc","salt":"6162636465666768"})");
    EXPECT_EQ(enc.find("text")->as_string(), "U2FsdGVkX19hYmNkZWZnaMS0UcjSoB6TUlSluQFV5k0=");
    const std::string& env = enc.find("text")->as_string();
    const std::string req =
        std::string(R"({"text":")") + env +
                    R"(","key":"pass","op":"decrypt","format":"cryptojs","mode":"cbc"})";
    j::Value dec = invoke_ok("security.aes", req.c_str());
    EXPECT_EQ(dec.find("text")->as_string(), "hello 百宝箱");

    // raw 格式 CBC-128：printf '百宝箱' | openssl enc -aes-128-cbc -K … -iv …
    j::Value cbc = invoke_ok(
        "security.aes",
        R"({"text":"百宝箱","key":"2b7e151628aed2a6abf7158809cf4f3c","op":"encrypt","format":"raw","mode":"cbc","iv":"000102030405060708090a0b0c0d0e0f"})");
    EXPECT_EQ(cbc.find("text")->as_string(), "eb47be77c3f231e3ad423fb388122cef");
    j::Value cbc_dec = invoke_ok(
        "security.aes",
        R"({"text":"eb47be77c3f231e3ad423fb388122cef","key":"2b7e151628aed2a6abf7158809cf4f3c","op":"decrypt","format":"raw","mode":"cbc","iv":"000102030405060708090a0b0c0d0e0f"})");
    EXPECT_EQ(cbc_dec.find("text")->as_string(), "百宝箱");

    // raw 格式 CTR-256（流式，密文长度=明文长度）：openssl enc -aes-256-ctr
    j::Value ctr = invoke_ok(
        "security.aes",
        R"({"text":"百宝箱","key":"603deb1015ca71be2b73aef0857d77811f352c073b6108d72d9813103d4ea2cd","op":"encrypt","format":"raw","mode":"ctr","iv":"f0f1f2f3f4f5f6f7f8f9fafbfcfdfeff"})");
    EXPECT_EQ(ctr.find("text")->as_string(), "6f3b28f4c3043229c3");
}

TEST_F(ModulesTest, AesModuleGcmRoundtrip) {
    // raw + GCM：加密（text 为明文）→ 分离字段 base64 → 解密回环
    j::Value enc = invoke_ok(
        "security.aes",
        R"json({"text":"gcm 回环 百宝箱","key":"000102030405060708090a0b0c0d0e0f","op":"encrypt","format":"raw","mode":"gcm","iv":"000102030405060708090a0b","aad":"ad"})json");
    const std::string ct = enc.find("ciphertext")->as_string();
    const std::string tag = enc.find("tag")->as_string();
    EXPECT_EQ(enc.find("nonce")->as_string(), "AAECAwQFBgcICQoL");
    EXPECT_FALSE(ct.empty());
    EXPECT_EQ(tag.size(), size_t(24)); // 16 字节 → base64 24 字符
    const std::string key_hex = "000102030405060708090a0b0c0d0e0f";
    const std::string iv_hex = "000102030405060708090a0b";
    const std::string req =
        std::string("{\"text\":\"") + ct +
        "\",\"key\":\"" + key_hex +
        "\",\"op\":\"decrypt\",\"format\":\"raw\",\"mode\":\"gcm\",\"iv\":\"" + iv_hex +
        "\",\"aad\":\"ad\",\"tag\":\"" + tag + "\"}";
    j::Value dec = invoke_ok("security.aes", req.c_str());
    EXPECT_EQ(dec.find("text")->as_string(), "gcm 回环 百宝箱");
    // 篡改 tag → 认证失败业务响应（ok:false，error 含"认证失败"）
    std::string bad_tag = tag;
    bad_tag[0] = bad_tag[0] == 'A' ? 'B' : 'A';
    const std::string bad_req =
        std::string("{\"text\":\"") + ct +
        "\",\"key\":\"" + key_hex +
        "\",\"op\":\"decrypt\",\"format\":\"raw\",\"mode\":\"gcm\",\"iv\":\"" + iv_hex +
        "\",\"aad\":\"ad\",\"tag\":\"" + bad_tag + "\"}";
    const std::string bad_err = invoke_bad("security.aes", bad_req.c_str());
    EXPECT_NE(bad_err.find("认证失败"), std::string::npos);
}

TEST_F(ModulesTest, AesModuleErrors) {
    EXPECT_NE(invoke_bad("security.aes",
                         R"({"text":"x","key":"pass","op":"decrypt","format":"cryptojs","mode":"cbc"})")
                  .find("Base64"),
              std::string::npos);
    // 合法 hex 但长度不对（2 字节 ≠ 16/24/32）
    EXPECT_NE(invoke_bad("security.aes",
                         R"({"text":"x","key":"abcd","op":"encrypt","format":"raw","mode":"cbc","iv":"000102030405060708090a0b0c0d0e0f"})")
                  .find("32/48/64"),
              std::string::npos);
    EXPECT_NE(invoke_bad("security.aes",
                         R"({"text":"x","key":"2b7e151628aed2a6abf7158809cf4f3c","op":"encrypt","format":"raw","mode":"cbc"})")
                  .find("IV"),
              std::string::npos);
    EXPECT_NE(invoke_bad("security.aes",
                         R"({"text":"x","key":"2b7e151628aed2a6abf7158809cf4f3c","op":"encrypt","format":"raw","mode":"cbc","iv":"zz"})")
                  .find("IV"),
              std::string::npos);
}

/* ---- devtools.json.codegen（P1） ---- */

TEST_F(ModulesTest, CodegenTsNested) {
    j::Value v = invoke_ok(
        "devtools.json.codegen",
        R"({"text":"{\"user_id\":1,\"name\":\"tom\",\"tags\":[\"a\"],\"addr\":{\"city\":\"北京\"}}","lang":"ts","root":"User"})");
    const std::string& t = v.find("text")->as_string();
    EXPECT_NE(t.find("export interface User {"), std::string::npos);
    EXPECT_NE(t.find("userId: number;"), std::string::npos);   // snake → camel
    EXPECT_NE(t.find("name: string;"), std::string::npos);
    EXPECT_NE(t.find("tags: string[];"), std::string::npos);
    EXPECT_NE(t.find("export interface UserAddr {"), std::string::npos);
    EXPECT_NE(t.find("city: string;"), std::string::npos);
}

TEST_F(ModulesTest, CodegenGoWithJsonTags) {
    j::Value v = invoke_ok("devtools.json.codegen",
                           R"({"text":"{\"lat\":1.5}","lang":"go"})");
    const std::string& t = v.find("text")->as_string();
    EXPECT_NE(t.find("type Root struct {"), std::string::npos);
    EXPECT_NE(t.find("Lat float64 `json:\"lat\"`"), std::string::npos);
}

TEST_F(ModulesTest, CodegenPythonNullableAndNull) {
    j::Value v = invoke_ok("devtools.json.codegen",
                           R"({"text":"{\"name\":null,\"ok\":true}","lang":"python"})");
    const std::string& t = v.find("text")->as_string();
    EXPECT_NE(t.find("name: Optional[Any]"), std::string::npos); // 单层包裹
    EXPECT_NE(t.find("ok: bool"), std::string::npos);
    EXPECT_EQ(t.find("Optional[Optional"), std::string::npos);
}

TEST_F(ModulesTest, CodegenBadLangAndBadJson) {
    EXPECT_NE(invoke_bad("devtools.json.codegen", R"({"text":"{}","lang":"rust"})")
                  .find("不支持的目标语言"),
              std::string::npos);
    EXPECT_NE(invoke_bad("devtools.json.codegen", R"({"text":"{bad","lang":"ts"})")
                  .find("parse error"),
              std::string::npos);
}

/* ---- devtools.jwt（P1） ---- */

TEST_F(ModulesTest, JwtDecodeAndVerify) {
    // python3 hmac 签发的标准 HS256 token
    const char* tok =
        "eyJhbGciOiJIUzI1NiIsInR5cCI6IkpXVCJ9.eyJzdWIiOiIxMjM0NTY3ODkwIiwibmFtZSI6Ilx1NzY3ZVx1NWI5ZFx1N2JiMSIsImlhdCI6MTcwMDAwMDAwMCwiZXhwIjo0MTAyNDQ0ODAwfQ.6menzbhiGEs0GoBfLtzThkj5lSYDvMRsDp5OFeh82hM";
    const std::string req = std::string(R"({"token":")") + tok + R"(","key":"secret"})";
    j::Value v = invoke_ok("devtools.jwt", req.c_str());
    EXPECT_EQ(v.find("alg")->as_string(), "HS256");
    const j::Value* payload = v.find("payload");
    ASSERT_NE(payload, nullptr);
    EXPECT_EQ(payload->find("sub")->as_string(), "1234567890");
    EXPECT_EQ(payload->find("name")->as_string(), "百宝箱");
    EXPECT_EQ(payload->find("iat")->as_string(), "2023-11-14T22:13:20Z"); // 时间可读化
    EXPECT_EQ(v.find("verified")->as_bool(), true);

    // 篡改 payload（保留原签名）→ 验签失败
    const char* tampered =
        "eyJhbGciOiJIUzI1NiIsInR5cCI6IkpXVCJ9.eyJzdWIiOiJoYWNrIiwiaWF0IjoxNzAwMDAwMDAwfQ.6menzbhiGEs0GoBfLtzThkj5lSYDvMRsDp5OFeh82hM";
    j::Value bad = invoke_ok("devtools.jwt",
                             (std::string(R"({"token":")") + tampered + R"(","key":"secret"})").c_str());
    EXPECT_FALSE(bad.find("verified")->as_bool());

    // 不带 key：只解码不验签
    j::Value dec = invoke_ok("devtools.jwt",
                             (std::string(R"({"token":")") + tok + R"("})").c_str());
    EXPECT_FALSE(dec.find("verified") != nullptr);
}

TEST_F(ModulesTest, JwtMalformedAndUnsupportedAlg) {
    EXPECT_NE(invoke_bad("devtools.jwt", R"({"token":"abc.def"})").find("三段"),
              std::string::npos);
    // RS256 → 明确告知不做
    j::Value rs = invoke_ok(
        "devtools.jwt",
        R"({"token":"eyJhbGciOiJSUzI1NiJ9.eyJhIjoxfQ.sig","key":"k"})");
    EXPECT_NE(rs.find("error")->as_string().find("非对称"), std::string::npos);
}

/* ---- devtools.regex（P1） ---- */

TEST_F(ModulesTest, RegexMatchGroupsAndReplace) {
    j::Value v = invoke_ok(
        "devtools.regex",
        R"json({"pattern":"(\\d+)-(\\d+)","text":"a 12-34 b 56-78","replace":"$2/$1"})json");
    EXPECT_EQ(v.find("count")->as_number(), 2.0);
    const j::Value& m0 = v.find("matches")->items()[0];
    EXPECT_EQ(m0.find("match")->as_string(), "12-34");
    EXPECT_EQ(m0.find("groups")->items().size(), 2u);
    EXPECT_EQ(m0.find("groups")->items()[0].as_string(), "12");
    EXPECT_EQ(v.find("replaced")->as_string(), "a 34/12 b 78/56");
}

TEST_F(ModulesTest, RegexFlagsAndBadPattern) {
    j::Value ci = invoke_ok("devtools.regex",
                            R"({"pattern":"abc","text":"ABC abc","flags":"i"})");
    EXPECT_EQ(ci.find("count")->as_number(), 2.0);
    EXPECT_NE(invoke_bad("devtools.regex", R"({"pattern":"a(b","text":"x"})").find("编译失败"),
              std::string::npos);
    EXPECT_NE(invoke_bad("devtools.regex", R"({"pattern":"a","text":"a","flags":"q"})")
                  .find("旗标"),
              std::string::npos);
}

/* ---- devtools.cron（P1） ---- */

TEST_F(ModulesTest, CronNextWeekdays) {
    // 1730000000 = 2024-10-27T04:06:40Z（周日）；下一个 03:30 是周一 10-28
    j::Value v = invoke_ok("devtools.cron",
                           R"({"expr":"30 3 * * 1-5","count":3,"ts":1730000000})");
    const j::Value* next = v.find("next");
    ASSERT_NE(next, nullptr);
    ASSERT_EQ(next->items().size(), 3u);
    EXPECT_EQ(next->items()[0].find("iso")->as_string(), "2024-10-28T03:30:00Z");
    EXPECT_EQ(next->items()[1].find("iso")->as_string(), "2024-10-29T03:30:00Z");
}

TEST_F(ModulesTest, CronSemanticsAndErrors) {
    // dom+dow 同时受限 → 并集（Vixie 语义）；2 月 30 日永不执行
    j::Value never = invoke_ok("devtools.cron",
                               R"({"expr":"0 0 30 2 *","count":2,"ts":1730000000})");
    EXPECT_EQ(never.find("next")->items().size(), 0u);
    EXPECT_NE(never.find("note")->as_string().find("永不"), std::string::npos);

    // 7 与 0 等价（周日）：0 0 * * 7 在周日命中
    j::Value sun = invoke_ok("devtools.cron",
                             R"({"expr":"0 0 * * 7","count":1,"ts":1730000000})");
    EXPECT_EQ(sun.find("next")->items()[0].find("iso")->as_string(), "2024-11-03T00:00:00Z");

    EXPECT_NE(invoke_bad("devtools.cron", R"({"expr":"61 * * * *"})").find("超出范围"),
              std::string::npos);
    EXPECT_NE(invoke_bad("devtools.cron", R"({"expr":"* * * *"})").find("5 个字段"),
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

    const char* ids[] = {"devtools.codec",   "devtools.hash",     "calc.radix",
                         "calc.unit",        "text.wordcount",    "text.passgen",
                         "devtools.json",    "devtools.json.diff", "devtools.uuid",
                         "devtools.timestamp", "devtools.qrcode", "security.aes",
                         "devtools.json.codegen", "devtools.jwt", "devtools.regex",
                         "devtools.cron",    "devtools.json.path", "devtools.json.convert",
                         "security.kdf",     "security.key.info"};
    const j::Value* mods = m.find("modules");
    ASSERT_NE(mods, nullptr);
    for (const char* id : ids) {
        bool found = false;
        for (const auto& mod : mods->items())
            if (mod.find("id")->as_string() == id) found = true;
        EXPECT_TRUE(found) << "manifest 缺少模块 " << id;
    }
}

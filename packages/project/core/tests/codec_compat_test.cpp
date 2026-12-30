// codec_compat_test —— 用 yc_codec / yc_hash 替换 core 内 base64/hex/hash 实现前的输出快照（R5）
// 这些向量先在旧实现上锁定，替换后同一组测试必须原样通过。
#include "box/box.h"
#include "support/hash.hpp"
#include "support/json.hpp"

#include <gtest/gtest.h>
#include <string>

namespace j = box::json;

namespace {

/* 黑盒调模块，返回响应；ok 可为 false */
j::Value run(box_runtime* rt, const char* module, const char* request) {
    char* r = box_invoke(rt, module, request);
    EXPECT_NE(r, nullptr) << (r ? "" : box_last_error(rt));
    if (!r) return j::Value();
    std::string err;
    j::Value v = j::Value::parse(r, &err);
    box_free(r);
    EXPECT_TRUE(err.empty()) << "bad json: " << err;
    return v;
}

class CodecCompatTest : public ::testing::Test {
protected:
    void SetUp() override {
        rt_ = box_runtime_create();
        ASSERT_NE(rt_, nullptr);
    }
    void TearDown() override { box_runtime_destroy(rt_); }
    box_runtime* rt_ = nullptr;
};

} // namespace

/* ---- box::hash：原始字节摘要 + 多块输入 + CRC32 ---- */

TEST_F(CodecCompatTest, RawDigestBytes) {
    const std::string abc = "abc";
    const auto* p = reinterpret_cast<const uint8_t*>(abc.data());
    uint8_t d[64];
    box::hash::md5(p, abc.size(), d);
    EXPECT_EQ(box::hash::to_hex(d, 16), "900150983cd24fb0d6963f7d28e17f72");
    box::hash::sha1(p, abc.size(), d);
    EXPECT_EQ(box::hash::to_hex(d, 20), "a9993e364706816aba3e25717850c26c9cd0d89d");
    box::hash::sha256(p, abc.size(), d);
    EXPECT_EQ(box::hash::to_hex(d, 32),
              "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad");
    // 含 NUL 的二进制输入不得被当作 C 串截断
    const std::string bin = std::string("a\0bc", 4);
    box::hash::md5(reinterpret_cast<const uint8_t*>(bin.data()), bin.size(), d);
    EXPECT_EQ(box::hash::to_hex(d, 16), "a5f5d1ebd362d6639389a7e1fede534d");
}

TEST_F(CodecCompatTest, MultiBlockVectors) {
    // RFC 1321 / FIPS 180-1 / FIPS 180-2 的百万个 'a' 向量（跨多个分组边界）
    const std::string million(1000000, 'a');
    EXPECT_EQ(box::hash::md5_hex(million), "7707d6ae4e027c70eea2a935c2296f21");
    EXPECT_EQ(box::hash::sha1_hex(million), "34aa973cd4c4daa4f61eeb2bdbad27316534016f");
    EXPECT_EQ(box::hash::sha256_hex(million),
              "cdc76e5c9914fb9281a1c7e284d73e67f1809a48a497200e046d39ccc7112cd0");
    // 55 / 56 / 64 字节：填充边界
    EXPECT_EQ(box::hash::md5_hex(std::string(55, 'a')), "ef1772b6dff9a122358552954ad0df65");
    EXPECT_EQ(box::hash::md5_hex(std::string(56, 'a')), "3b0c8ac703f828b04c6c197006d17218");
    EXPECT_EQ(box::hash::md5_hex(std::string(64, 'a')), "014842d480b571495a4a0363793f7367");
}

TEST_F(CodecCompatTest, Crc32CheckValue) {
    // CRC-32 的标准检验值（zlib / Python zlib.crc32 同口径）
    EXPECT_EQ(box::hash::crc32_hex("123456789"), "cbf43926");
    EXPECT_EQ(box::hash::crc32_hex(""), "00000000");
    EXPECT_EQ(box::hash::crc32_hex("百宝箱"), "1e20254c");
    const std::string bin = std::string("\0\0\0\0", 4);
    EXPECT_EQ(box::hash::crc32(reinterpret_cast<const uint8_t*>(bin.data()), bin.size()), 0x2144df1cu);
}

/* ---- devtools.hash 模块：各算法 / 格式 ---- */

TEST_F(CodecCompatTest, HashModuleFormats) {
    j::Value h = run(rt_, "devtools.hash", R"({"text":"abc","algo":"md5","format":"hex"})");
    ASSERT_NE(h.find("hex"), nullptr);
    EXPECT_EQ(h.find("hex")->as_string(), "900150983cd24fb0d6963f7d28e17f72");
    j::Value b = run(rt_, "devtools.hash", R"({"text":"abc","algo":"sha1","format":"base64"})");
    EXPECT_EQ(b.find("digest")->as_string(), "qZk+NkcGgWq6PiVxeFDCbJzQ2J0=");
    j::Value c = run(rt_, "devtools.hash", R"({"text":"123456789","algo":"crc32","format":"hex"})");
    EXPECT_EQ(c.find("hex")->as_string(), "cbf43926");
}

/* ---- devtools.codec：宽松 base64 / hex 的既有语义 ---- */

TEST_F(CodecCompatTest, CodecLooseBase64Semantics) {
    // 去填充后长度 %4==0 的省略填充 / 含空白输入都接受
    EXPECT_EQ(run(rt_, "devtools.codec", R"({"text":"Zm9vYg","method":"base64","op":"decode"})")
                  .find("text")->as_string(), "foob");
    EXPECT_EQ(run(rt_, "devtools.codec", R"({"text":"Zm9v\r\nYmFy\n","method":"base64","op":"decode"})")
                  .find("text")->as_string(), "foobar");
    // 旧实现完全忽略 '='：多余填充也接受（yc 严格，封装层须先剥离）
    EXPECT_EQ(run(rt_, "devtools.codec", R"({"text":"Zg===","method":"base64","op":"decode"})")
                  .find("text")->as_string(), "f");
    // 长度非法 / 非法字符：ok=false 且报错含 Base64
    j::Value bad1 = run(rt_, "devtools.codec", R"({"text":"Z","method":"base64","op":"decode"})");
    EXPECT_FALSE(bad1.find("ok")->as_bool());
    EXPECT_NE(bad1.find("error")->as_string().find("Base64"), std::string::npos);
    j::Value bad2 = run(rt_, "devtools.codec", R"({"text":"!!","method":"base64","op":"decode"})");
    EXPECT_FALSE(bad2.find("ok")->as_bool());
    EXPECT_NE(bad2.find("error")->as_string().find("Base64"), std::string::npos);
    // 二进制往返（含 NUL 与 0xFF）
    j::Value e = run(rt_, "devtools.codec",
                     R"({"text":"/wABAA==","method":"base64","op":"decode"})");
    EXPECT_EQ(e.find("text")->as_string(), std::string("\xff\x00\x01\x00", 4));
}

TEST_F(CodecCompatTest, CodecHexSemantics) {
    EXPECT_EQ(run(rt_, "devtools.codec", R"({"text":"01abFF","method":"hex","op":"decode"})")
                  .find("text")->as_string(), std::string("\x01\xab\xff", 3));
    j::Value odd = run(rt_, "devtools.codec", R"({"text":"abc","method":"hex","op":"decode"})");
    EXPECT_FALSE(odd.find("ok")->as_bool());
    EXPECT_NE(odd.find("error")->as_string().find("偶数"), std::string::npos);
    j::Value bad = run(rt_, "devtools.codec", R"({"text":"gg","method":"hex","op":"decode"})");
    EXPECT_FALSE(bad.find("ok")->as_bool());
    EXPECT_NE(bad.find("error")->as_string().find("十六进制"), std::string::npos);
}

/* ---- security.aes / media.image.inspect：各自的宽松 base64 入口 ---- */

TEST_F(CodecCompatTest, AesRejectsBadBase64WithMessage) {
    j::Value v = run(rt_, "security.aes",
                     R"({"text":"x","key":"pass","op":"decrypt","format":"cryptojs","mode":"cbc"})");
    EXPECT_FALSE(v.find("ok")->as_bool());
    EXPECT_NE(v.find("error")->as_string().find("Base64"), std::string::npos);
}

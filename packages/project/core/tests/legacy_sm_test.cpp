// legacy_sm_test —— DES / 3DES / RC4 / SM4 / SM3 标准向量与互通对拍（DEV-30）
// 向量来源：
//   SM3  GB/T 32905-2016 + `openssl dgst -sm3`
//   SM4  GB/T 32907-2016 + `openssl enc -sm4-cbc` / `-sm4-ecb`（OpenSSL 4.1.0）
//   DES  FIPS 46-3 经典向量 + CryptoJS 4.x（crypto-js npm）与 Node crypto（--openssl-legacy-provider）
//   3DES OpenSSL `des-ede3-cbc` / `des-ede-cbc` + CryptoJS TripleDES
//   RC4  RFC 6229 样例 + CryptoJS RC4 / Node crypto
//   信封 CryptoJS（固定盐 76799f24134a8769、口令 secret、明文 "hello 世界"）与 `openssl enc -md md5`
#include "box/box.h"
#include "support/crypto.hpp"
#include "support/hash.hpp"
#include "support/json.hpp"

#include <gtest/gtest.h>
#include <string>

namespace crypto = box::crypto;
namespace bh = box::hash;
namespace j = box::json;

namespace {

std::string unhex(const std::string& h) {
    std::string r;
    const auto hv = [](char c) {
        if (c >= '0' && c <= '9') return c - '0';
        if (c >= 'a' && c <= 'f') return c - 'a' + 10;
        return c - 'A' + 10;
    };
    for (size_t i = 0; i + 1 < h.size(); i += 2) r.push_back(char(hv(h[i]) * 16 + hv(h[i + 1])));
    return r;
}

std::string hex(const std::string& s) {
    return bh::to_hex(reinterpret_cast<const uint8_t*>(s.data()), s.size());
}

const std::string k_msg = "hello 世界";
const std::string k_salt_hex = "76799f24134a8769";

std::string enc_raw(const std::string& algo, const std::string& key_hex, const std::string& iv_hex,
                    const std::string& in) {
    std::string out, err;
    const std::string mode = iv_hex.empty() ? "ecb" : "cbc";
    const std::string data = algo == "rc4" ? in : crypto::pad_pkcs7_n(in, algo == "sm4" ? 16 : 8);
    bool ok;
    if (algo == "sm4") {
        ok = crypto::sm4_raw("encrypt", mode, unhex(key_hex), unhex(iv_hex), data, &out, &err);
    } else if (algo == "rc4") {
        ok = crypto::rc4_raw(unhex(key_hex), data, &out, &err);
    } else {
        ok = crypto::des_raw("encrypt", mode, unhex(key_hex), unhex(iv_hex), data, &out, &err);
    }
    if (!ok) ADD_FAILURE() << "encrypt failed: " << err;
    return hex(out);
}

} // namespace

/* ---- SM3 ---- */

TEST(Sm3Test, StandardVectors) {
    EXPECT_EQ(bh::sm3_hex("abc"),
              "66c7f0f462eeedd9d1f2d46bdc10e4e24167c4875cf2f7a2297da02b8f4ba8e0");
    EXPECT_EQ(bh::sm3_hex(""), "1ab21d8355cfa17f8e61194831e81a8f22bec8c728fefb747ed035eb5082aa2b");
}

TEST(Sm3Test, OpenSslDifferential) {
    // openssl dgst -sm3：64 字节 "abcd"×16 与 UTF-8 中文
    std::string abcd;
    for (int i = 0; i < 16; i++) abcd += "abcd";
    EXPECT_EQ(abcd.size(), 64u);
    EXPECT_EQ(bh::sm3_hex(abcd), "debe9ff92275b8a138604889c18e5a4d6fdb70e5387e5765293dcba39c0c5732");
    EXPECT_EQ(bh::sm3_hex(k_msg), "ff0b151ceda39c50f703d795eeda41a011e8be89ca7a16aa1dba4a732609a18e");
}

/* ---- DES ---- */

TEST(DesTest, ClassicVector) {
    // FIPS 46-3 经典单块（不填充）
    std::string out, err;
    ASSERT_TRUE(crypto::des_raw("encrypt", "ecb", unhex("133457799bbcdff1"), "",
                                unhex("0123456789abcdef"), &out, &err));
    EXPECT_EQ(hex(out), "85e813540f0ab405");
    ASSERT_TRUE(crypto::des_raw("decrypt", "ecb", unhex("133457799bbcdff1"), "", out, &out, &err));
    EXPECT_EQ(hex(out), "0123456789abcdef");
}

TEST(DesTest, CbcMatchesCryptoJSAndNode) {
    EXPECT_EQ(enc_raw("des", "0123456789abcdef", "fedcba9876543210", k_msg),
              "1b0edbe59f100fd4c3246555fc65edea");
}

TEST(DesTest, EcbMatchesCryptoJS) {
    EXPECT_EQ(enc_raw("des", "0123456789abcdef", "", k_msg),
              "17f07fa3991ea9fdecaecc627025aad2");
}

TEST(DesTest, RejectsBadArgs) {
    std::string out, err;
    EXPECT_FALSE(crypto::des_raw("encrypt", "cbc", "short", unhex("fedcba9876543210"), "8bytes..", &out, &err));
    EXPECT_NE(err.find("8"), std::string::npos);
    EXPECT_FALSE(crypto::des_raw("encrypt", "cbc", unhex("0123456789abcdef"), "iv", "8bytes..", &out, &err));
    EXPECT_NE(err.find("IV"), std::string::npos);
    EXPECT_FALSE(crypto::des_raw("encrypt", "ecb", unhex("0123456789abcdef"), unhex("fedcba9876543210"),
                                 "8bytes..", &out, &err));
    EXPECT_FALSE(crypto::des_raw("encrypt", "cbc", unhex("0123456789abcdef"), unhex("fedcba9876543210"),
                                 "7bytes", &out, &err));
    EXPECT_FALSE(crypto::des_raw("sign", "cbc", unhex("0123456789abcdef"), unhex("fedcba9876543210"),
                                 "8bytes..", &out, &err));
}

/* ---- 3DES ---- */

TEST(TripleDesTest, CbcMatchesOpenSSL) {
    EXPECT_EQ(enc_raw("3des", "0123456789abcdef11111111111111112222222222222222",
                      "fedcba9876543210", k_msg),
              "ecf843843144994261034742d9d5ce8e");
}

TEST(TripleDesTest, TwoKeyCbcMatchesOpenSSL) {
    EXPECT_EQ(enc_raw("3des", "0123456789abcdef1111111111111111", "fedcba9876543210", k_msg),
              "5b8cc245a58933ee18bb15a99ec3e3b1");
}

TEST(TripleDesTest, SingleKeyEqualsDes) {
    EXPECT_EQ(enc_raw("3des", "0123456789abcdef", "fedcba9876543210", k_msg),
              "1b0edbe59f100fd4c3246555fc65edea");
}

TEST(TripleDesTest, EcbMatchesCryptoJS) {
    EXPECT_EQ(enc_raw("3des", "0123456789abcdef11111111111111112222222222222222", "", k_msg),
              "ebd19edf027dff2e1626da9615866064");
}

/* ---- RC4 ---- */

TEST(Rc4Test, StandardAndCryptoJSVectors) {
    EXPECT_EQ(enc_raw("rc4", "4b6579", "", "Plaintext"), "bbf316e8d940af0ad3");
    EXPECT_EQ(enc_raw("rc4", "4b6579", "", k_msg), "83fa1bedd8142eca31fedfa4");
    EXPECT_EQ(enc_raw("rc4", "0123456789abcdef", "", k_msg), "1cf1ae8b7f6becc19bac40df");
}

TEST(Rc4Test, KeyLengthBounds) {
    std::string out, err;
    EXPECT_FALSE(crypto::rc4_raw("", "x", &out, &err));
    EXPECT_NE(err.find("1 到 256"), std::string::npos);
    EXPECT_TRUE(crypto::rc4_raw("1", "x", &out, &err));
    EXPECT_TRUE(crypto::rc4_raw(std::string(256, 'k'), "x", &out, &err));
    EXPECT_FALSE(crypto::rc4_raw(std::string(257, 'k'), "x", &out, &err));
}

TEST(Rc4Test, StreamSameLengthAndSymmetric) {
    std::string out, back, err;
    ASSERT_TRUE(crypto::rc4_raw("Key", k_msg, &out, &err));
    EXPECT_EQ(out.size(), k_msg.size());
    ASSERT_TRUE(crypto::rc4_raw("Key", out, &back, &err));
    EXPECT_EQ(back, k_msg);
}

/* ---- SM4 ---- */

TEST(Sm4Test, StandardVector) {
    // GB/T 32907-2016 附录 A：单块（不填充）
    std::string out, err;
    ASSERT_TRUE(crypto::sm4_raw("encrypt", "ecb", unhex("0123456789abcdeffedcba9876543210"), "",
                                unhex("0123456789abcdeffedcba9876543210"), &out, &err));
    EXPECT_EQ(hex(out), "681edf34d206965e86b3e94f536e4246");
}

TEST(Sm4Test, IteratedMillion) {
    // GB/T 32907-2016 附录 A：同一密钥迭代 100 万次
    const std::string key = unhex("0123456789abcdeffedcba9876543210");
    std::string x = key;
    std::string err;
    for (int i = 0; i < 1000000; i++) {
        std::string y;
        ASSERT_TRUE(crypto::sm4_raw("encrypt", "ecb", key, "", x, &y, &err));
        x = y;
    }
    EXPECT_EQ(hex(x), "595298c7c6fd271f0402f804c33d3f66");
}

TEST(Sm4Test, CbcAndEcbMatchOpenSSL) {
    EXPECT_EQ(enc_raw("sm4", "0123456789abcdeffedcba9876543210", "0123456789abcdeffedcba9876543210", k_msg),
              "0a0808d3258481183079c69bfdd5b9f4");
    EXPECT_EQ(enc_raw("sm4", "0123456789abcdeffedcba9876543210", "000102030405060708090a0b0c0d0e0f", k_msg),
              "515ddebf36a09084ccc064e516f1a803");
    EXPECT_EQ(enc_raw("sm4", "0123456789abcdeffedcba9876543210", "", k_msg),
              "af9e54dffbdce79d0534d39d9e18c5f3");
}

/* ---- 口令信封 ---- */

TEST(LegacyEnvelopeTest, MatchesCryptoJSFixedSalt) {
    // CryptoJS.DES/TripleDES/RC4.encrypt("hello 世界", "secret", {salt}) 的输出（去头）
    struct Case {
        const char* kind;
        const char* body_hex;
    };
    const Case cases[] = {
        {"des", "540c4340c63a86a0599aa14ac98bc2ab"},
        {"3des", "5668919f311fdfb8e7a139ac96d6789a"},
        {"rc4", "c489bcd6ffe9fb568d15b56a"},
    };
    for (const Case& c : cases) {
        std::string env, err;
        ASSERT_TRUE(crypto::legacy_envelope(c.kind, "encrypt", "secret", unhex(k_salt_hex), k_msg, &env, &err))
            << c.kind << ": " << err;
        EXPECT_EQ(hex(env), std::string("53616c7465645f5f") + k_salt_hex + c.body_hex) << c.kind;
        std::string plain;
        ASSERT_TRUE(crypto::legacy_envelope(c.kind, "decrypt", "secret", "", env, &plain, &err));
        EXPECT_EQ(plain, k_msg) << c.kind;
    }
}

TEST(LegacyEnvelopeTest, Sm4MatchesOpenSsl) {
    // printf 'hello 世界' | openssl enc -sm4-cbc -md md5 -pass pass:secret -S 76799f24134a8769
    std::string env, err;
    ASSERT_TRUE(crypto::legacy_envelope("sm4", "encrypt", "secret", unhex(k_salt_hex), k_msg, &env, &err));
    EXPECT_EQ(hex(env), "53616c7465645f5f76799f24134a8769f0a4cbc36f78d8bcd98f1b6ae35f1c8b");
}

TEST(LegacyEnvelopeTest, WrongPassphraseAndMalformed) {
    std::string env, out, err;
    ASSERT_TRUE(crypto::legacy_envelope("des", "encrypt", "secret", unhex(k_salt_hex), k_msg, &env, &err));
    EXPECT_FALSE(crypto::legacy_envelope("des", "decrypt", "wrong", "", env, &out, &err));
    EXPECT_FALSE(crypto::legacy_envelope("3des", "decrypt", "secret", "", "not-an-envelope", &out, &err));
    // RC4 加密空文本的信封就是「只有头和盐」，解密得到空串（流密码无填充，属合法输入）
    EXPECT_TRUE(crypto::legacy_envelope("rc4", "decrypt", "secret", "", "Salted__" + unhex(k_salt_hex), &out, &err));
    EXPECT_TRUE(out.empty());
    EXPECT_FALSE(crypto::legacy_envelope("sm4", "decrypt", "secret", "", "Salted__" + unhex(k_salt_hex) + "ab", &out, &err));
    EXPECT_FALSE(crypto::legacy_envelope("aes", "encrypt", "secret", unhex(k_salt_hex), k_msg, &out, &err));
}

TEST(Pkcs7NTest, Block8RoundtripAndReject) {
    std::string err;
    EXPECT_EQ(hex(crypto::pad_pkcs7_n("", 8)), "0808080808080808");
    EXPECT_EQ(hex(crypto::pad_pkcs7_n("abc", 8)), "6162630505050505");
    std::string a = crypto::pad_pkcs7_n(k_msg, 8);
    ASSERT_TRUE(crypto::unpad_pkcs7_n(&a, 8, &err));
    EXPECT_EQ(a, k_msg);
    std::string b = unhex("6162630505050404");
    EXPECT_FALSE(crypto::unpad_pkcs7_n(&b, 8, &err));
    std::string c = unhex("61626300");
    EXPECT_FALSE(crypto::unpad_pkcs7_n(&c, 8, &err));
}

/* ---- 模块层（box_invoke） ---- */

class LegacySmModuleTest : public ::testing::Test {
protected:
    void SetUp() override { rt_ = box_runtime_create(); }
    void TearDown() override { box_runtime_destroy(rt_); }

    j::Value invoke_ok(const char* module, const std::string& request) {
        char* r = box_invoke(rt_, module, request.c_str());
        EXPECT_NE(r, nullptr) << (r ? "" : box_last_error(rt_));
        if (!r) return j::Value::object();
        std::string err;
        j::Value v = j::Value::parse(r, &err);
        box_free(r);
        EXPECT_TRUE(err.empty()) << err;
        return v;
    }
    // 调模块并断言业务级失败（ok=false）；返回错误描述
    std::string invoke_bad(const char* module, const std::string& request) {
        char* r = box_invoke(rt_, module, request.c_str());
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

TEST_F(LegacySmModuleTest, LegacyCryptoJSEnvelope) {
    // 固定盐加密：与 CryptoJS 输出逐字节一致
    EXPECT_EQ(invoke_ok("security.legacy",
                        R"({"text":"hello 世界","key":"secret","algo":"des","salt":")" + k_salt_hex + R"("})")
                  .find("text")->as_string(),
              "U2FsdGVkX192eZ8kE0qHaVQMQ0DGOoagWZqhSsmLwqs=");
    EXPECT_EQ(invoke_ok("security.legacy",
                        R"({"text":"hello 世界","key":"secret","algo":"3des","salt":")" + k_salt_hex + R"("})")
                  .find("text")->as_string(),
              "U2FsdGVkX192eZ8kE0qHaVZokZ8xH9+456E5rJbWeJo=");
    EXPECT_EQ(invoke_ok("security.legacy",
                        R"({"text":"hello 世界","key":"secret","algo":"rc4","salt":")" + k_salt_hex + R"("})")
                  .find("text")->as_string(),
              "U2FsdGVkX192eZ8kE0qHacSJvNb/6ftWjRW1ag==");
    // 解开 CryptoJS 随机盐样例
    EXPECT_EQ(invoke_ok("security.legacy",
                        R"({"text":"U2FsdGVkX19vqQ3iH3Y2LWKlmtn6ro/HwLWf89bQaGg=","key":"secret","algo":"des","op":"decrypt"})")
                  .find("text")->as_string(),
              k_msg);
    EXPECT_EQ(invoke_ok("security.legacy",
                        R"({"text":"U2FsdGVkX1+Lob/vq82rXnky0JNZHqUNX7Q70sAEjyQ=","key":"secret","algo":"3des","op":"decrypt"})")
                  .find("text")->as_string(),
              k_msg);
    EXPECT_EQ(invoke_ok("security.legacy",
                        R"({"text":"U2FsdGVkX1+thP7/D1BWYqYRleQv6v5pKZ/bng==","key":"secret","algo":"rc4","op":"decrypt"})")
                  .find("text")->as_string(),
              k_msg);
}

TEST_F(LegacySmModuleTest, LegacyInsecureWarning) {
    for (const char* algo : {"des", "3des", "rc4"}) {
        j::Value v = invoke_ok("security.legacy",
                               std::string(R"({"text":"x","key":"secret","algo":")") + algo + R"("})");
        EXPECT_NE(v.find("warning")->as_string().find("不安全"), std::string::npos) << algo;
    }
}

TEST_F(LegacySmModuleTest, LegacyRawVectors) {
    EXPECT_EQ(invoke_ok("security.legacy",
                        R"({"text":"hello 世界","key":"0123456789abcdef","algo":"des","format":"raw","iv":"fedcba9876543210"})")
                  .find("text")->as_string(),
              "1b0edbe59f100fd4c3246555fc65edea");
    EXPECT_EQ(invoke_ok("security.legacy",
                        R"({"text":"hello 世界","key":"0123456789abcdef1111111111111111","algo":"3des","format":"raw","iv":"fedcba9876543210"})")
                  .find("text")->as_string(),
              "5b8cc245a58933ee18bb15a99ec3e3b1");
    j::Value rc4 = invoke_ok("security.legacy",
                             R"({"text":"hello 世界","key":"4b6579","algo":"rc4","format":"raw"})");
    EXPECT_EQ(rc4.find("text")->as_string(), "83fa1bedd8142eca31fedfa4");
    EXPECT_EQ(rc4.find("iv"), nullptr);
    // 解密回原明文
    EXPECT_EQ(invoke_ok("security.legacy",
                        R"({"text":"1b0edbe59f100fd4c3246555fc65edea","key":"0123456789abcdef","algo":"des","format":"raw","iv":"fedcba9876543210","op":"decrypt"})")
                  .find("text")->as_string(),
              k_msg);
}

TEST_F(LegacySmModuleTest, LegacyRejectsBadInput) {
    EXPECT_NE(invoke_bad("security.legacy",
                         R"({"text":"x","key":"0123","algo":"des","format":"raw","iv":"fedcba9876543210"})")
                  .find("DES 密钥"),
              std::string::npos);
    EXPECT_NE(invoke_bad("security.legacy",
                         R"({"text":"x","key":"0123456789abcdef","algo":"3des","format":"raw","iv":"fedcba9876543210"})")
                  .find("3DES 密钥"),
              std::string::npos);
    EXPECT_NE(invoke_bad("security.legacy",
                         R"({"text":"x","key":"0123456789abcdef","algo":"des","format":"raw","iv":"00"})")
                  .find("IV"),
              std::string::npos);
    EXPECT_NE(invoke_bad("security.legacy",
                         R"({"text":"x","key":"0123456789abcdef","algo":"des","format":"raw"})")
                  .find("IV"),
              std::string::npos);
    EXPECT_NE(invoke_bad("security.legacy",
                         R"({"text":"x","key":"0123456789abcdef","algo":"aes","format":"raw"})")
                  .find("算法"),
              std::string::npos);
    EXPECT_NE(invoke_bad("security.legacy",
                         R"({"text":"x","key":"0123456789abcdef","algo":"rc4","mode":"ecb","format":"raw"})")
                  .find("流密码"),
              std::string::npos);
    EXPECT_NE(invoke_bad("security.legacy",
                         R"({"text":"x","key":"secret","algo":"des","mode":"ecb"})")
                  .find("信封"),
              std::string::npos);
    EXPECT_NE(invoke_bad("security.legacy",
                         R"({"text":"x","key":"0123456789abcdef","algo":"des","format":"pem"})")
                  .find("格式"),
              std::string::npos);
}

TEST_F(LegacySmModuleTest, SmRawAndEnvelope) {
    j::Value raw = invoke_ok("security.sm",
                             R"({"text":"hello 世界","key":"0123456789abcdeffedcba9876543210","iv":"0123456789abcdeffedcba9876543210"})");
    EXPECT_EQ(raw.find("text")->as_string(), "0a0808d3258481183079c69bfdd5b9f4");
    EXPECT_EQ(raw.find("format")->as_string(), "raw");
    EXPECT_EQ(invoke_ok("security.sm",
                        R"({"text":"0a0808d3258481183079c69bfdd5b9f4","key":"0123456789abcdeffedcba9876543210","iv":"0123456789abcdeffedcba9876543210","op":"decrypt"})")
                  .find("text")->as_string(),
              k_msg);
    // 口令信封：与 openssl enc -sm4-cbc -md md5 一致
    EXPECT_EQ(invoke_ok("security.sm",
                        R"({"text":"hello 世界","key":"secret","format":"openssl","salt":")" + k_salt_hex + R"("})")
                  .find("text")->as_string(),
              "U2FsdGVkX192eZ8kE0qHafCky8NveNi82Y8bauNfHIs=");
}

TEST_F(LegacySmModuleTest, SmRejectsBadInput) {
    EXPECT_NE(invoke_bad("security.sm", R"({"text":"x","key":"00","format":"raw"})")
                  .find("SM4 密钥"),
              std::string::npos);
    EXPECT_NE(invoke_bad("security.sm", R"({"text":"x","key":"0123456789abcdeffedcba9876543210"})")
                  .find("IV"),
              std::string::npos);
    EXPECT_NE(invoke_bad("security.sm", R"({"text":"x","key":"0123456789abcdeffedcba9876543210","format":"cryptojs"})")
                  .find("格式"),
              std::string::npos);
    EXPECT_NE(invoke_bad("security.sm", R"({"text":"x","key":"0123456789abcdeffedcba9876543210","algo":"des"})")
                  .find("算法"),
              std::string::npos);
}

TEST_F(LegacySmModuleTest, HashSm3) {
    j::Value h = invoke_ok("devtools.hash", R"({"text":"abc","algo":"sm3"})");
    EXPECT_EQ(h.find("text")->as_string(),
              "66c7f0f462eeedd9d1f2d46bdc10e4e24167c4875cf2f7a2297da02b8f4ba8e0");
    EXPECT_EQ(h.find("format")->as_string(), "hex");
    // base64：由 hex 向量换算
    EXPECT_EQ(invoke_ok("devtools.hash", R"({"text":"abc","algo":"sm3","format":"base64"})")
                  .find("text")->as_string(),
              "Zsfw9GLu7dnR8tRr3BDk4kFnxIdc8veiKX2gK49LqOA=");
    EXPECT_EQ(invoke_ok("devtools.hash", R"({"text":"abc","algo":"sm3","uppercase":true})")
                  .find("text")->as_string(),
              "66C7F0F462EEEDD9D1F2D46BDC10E4E24167C4875CF2F7A2297DA02B8F4BA8E0");
    // 默认算法与既有结果不变
    EXPECT_EQ(invoke_ok("devtools.hash", R"({"text":"abc"})").find("text")->as_string(),
              "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad");
    EXPECT_NE(invoke_bad("devtools.hash", R"({"text":"x","algo":"sm3","key":"k"})").find("HMAC"),
              std::string::npos);
}

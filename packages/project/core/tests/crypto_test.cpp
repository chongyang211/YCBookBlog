// crypto_test —— SHA-512 / HMAC-SHA256 / CRC32 / PBKDF2 / AES 标准向量与互通对拍
// 向量来源：shasum -a 512、python hmac/zlib、NIST SP 800-38A、RFC 7914、openssl enc
#include "support/crypto.hpp"
#include "support/hash.hpp"

#include <gtest/gtest.h>
#include <string>

namespace crypto = box::crypto;
namespace bh = box::hash;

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

std::string hex(const std::string& s) { return bh::to_hex(  // NOLINT(readability-identifier-length)
    reinterpret_cast<const uint8_t*>(s.data()), s.size()); }

std::string repeat(char c, int n) { return std::string(size_t(n), c); }

} // namespace

/* ---- SHA-512 ---- */

TEST(Sha512Test, StandardVectors) {
    EXPECT_EQ(bh::sha512_hex(""),
              "cf83e1357eefb8bdf1542850d66d8007d620e4050b5715dc83f4a921d36ce9ce"
              "47d0d13c5d85f2b0ff8318d2877eec2f63b931bd47417a81a538327af927da3e");
    EXPECT_EQ(bh::sha512_hex("abc"),
              "ddaf35a193617abacc417349ae20413112e6fa4e89a97ea20a9eeee64b55d39a"
              "2192992a274fc1a836ba3c23a3feebbd454d4423643ce80e2a9ac94fa54ca49f");
    EXPECT_EQ(bh::sha512_hex("abcdbcdecdefdefgefghfghighijhijkijkljklmklmnlmnomnopnopq"),
              "204a8fc6dda82f0a0ced7beb8e08a41657c16ef468b228a8279be331a703c335"
              "96fd15c13b1b07f9aa1d3bea57789ca031ad85c7a71dd70354ec631238ca3445");
    EXPECT_EQ(bh::sha512_hex(repeat('a', 1000)),
              "67ba5535a46e3f86dbfbed8cbbaf0125c76ed549ff8b0b9e03e0c88cf90fa634"
              "fa7b12b47d77b694de488ace8d9a65967dc96df599727d3292a8d9d447709c97");
}

/* ---- HMAC-SHA256 ---- */

TEST(HmacSha256Test, StandardVectors) {
    // python3: hmac.new(b"key", b"abc", hashlib.sha256)
    EXPECT_EQ(bh::hmac_sha256_hex("key", "abc"),
              "9c196e32dc0175f86f4b1cb89289d6619de6bee699e4c378e68309ed97a1a6ab");
    EXPECT_EQ(bh::hmac_sha256_hex("key", ""),
              "5d5d139563c95b5967b9bd9a8c9b233a9dedb45072794cd232dc1b74832607d0");
    // 超过块长（64 字节）的密钥要先哈希
    EXPECT_EQ(bh::hmac_sha256_hex(repeat('x', 100), "abc"),
              "c943ae4ba853256e0d741769bad8e0151afddacc654539f0be4776e9fe7b6e89");
}

/* ---- CRC-32 ---- */

TEST(Crc32Test, StandardVectors) {
    // python3 zlib.crc32
    EXPECT_EQ(bh::crc32(reinterpret_cast<const uint8_t*>("fox"), 3), 0x0fa0e0e6u);
    EXPECT_EQ(bh::crc32_hex("123456789"), "cbf43926");
    EXPECT_EQ(bh::crc32_hex("百宝箱"), "1e20254c");
    EXPECT_EQ(bh::crc32_hex(""), "00000000");
}

/* ---- PBKDF2-HMAC-SHA256（RFC 7914 §11 向量） ---- */

TEST(Pbkdf2Test, Rfc7914Vectors) {
    EXPECT_EQ(hex(crypto::pbkdf2_hmac_sha256("password", "salt", 1, 32)),
              "120fb6cffcf8b32c43e7225256c4f837a86548c92ccc35480805987cb70be17b");
    EXPECT_EQ(hex(crypto::pbkdf2_hmac_sha256("password", "salt", 4096, 32)).substr(0, 32),
              "c5e478d59288c841aa530db6845c4c8d");
}

/* ---- AES 原始模式（NIST SP 800-38A / openssl 对拍） ---- */

TEST(AesRawTest, NistAes128Cbc) {
    std::string err;
    std::string out;
    ASSERT_TRUE(crypto::aes_raw("encrypt", "cbc",
                                unhex("2b7e151628aed2a6abf7158809cf4f3c"),
                                unhex("000102030405060708090a0b0c0d0e0f"),
                                unhex("6bc1bee22e409f96e93d7e117393172a"), &out, &err))
        << err;
    EXPECT_EQ(hex(out), "7649abac8119b246cee98e9b12e9197d"); // SP 800-38A F.2.1 Block #1
    std::string back;
    ASSERT_TRUE(crypto::aes_raw("decrypt", "cbc",
                                unhex("2b7e151628aed2a6abf7158809cf4f3c"),
                                unhex("000102030405060708090a0b0c0d0e0f"), out, &back, &err))
        << err;
    EXPECT_EQ(hex(back), "6bc1bee22e409f96e93d7e117393172a");
}

TEST(AesRawTest, NistAes256Cbc) {
    std::string err;
    std::string out;
    ASSERT_TRUE(crypto::aes_raw(
        "encrypt", "cbc",
        unhex("603deb1015ca71be2b73aef0857d77811f352c073b6108d72d9813103d4ea2cd"),
        unhex("000102030405060708090a0b0c0d0e0f"),
        unhex("6bc1bee22e409f96e93d7e117393172a"), &out, &err)) << err;
    EXPECT_EQ(hex(out), "855bb86abd133aa7f1413088c9ccc6a5"); // openssl 权威生成
    std::string back;
    ASSERT_TRUE(crypto::aes_raw(
        "decrypt", "cbc",
        unhex("603deb1015ca71be2b73aef0857d77811f352c073b6108d72d9813103d4ea2cd"),
        unhex("000102030405060708090a0b0c0d0e0f"), out, &back, &err)) << err;
    EXPECT_EQ(hex(back), "6bc1bee22e409f96e93d7e117393172a");
}

TEST(AesRawTest, CtrStreamRoundtripArbitraryLength) {
    const std::string key = unhex("2b7e151628aed2a6abf7158809cf4f3c");
    const std::string iv = unhex("f0f1f2f3f4f5f6f7f8f9fafbfcfdfeff");
    std::string err;
    for (const char* text : {"", "a", "ab", "abc", "百宝箱百宝箱百宝箱"}) {
        std::string enc;
        ASSERT_TRUE(crypto::aes_raw("encrypt", "ctr", key, iv, text, &enc, &err)) << err;
        EXPECT_EQ(enc.size(), std::string(text).size());
        std::string dec;
        ASSERT_TRUE(crypto::aes_raw("decrypt", "ctr", key, iv, enc, &dec, &err)) << err;
        EXPECT_EQ(dec, text);
    }
    // NIST SP 800-38A F.5.1 CTR-AES128：首块
    std::string out;
    ASSERT_TRUE(crypto::aes_raw("encrypt", "ctr", key, iv,
                                unhex("6bc1bee22e409f96e93d7e117393172a"), &out, &err));
    EXPECT_EQ(hex(out), "874d6191b620e3261bef6864990db6ce"); // F.5.1 Block #1
}

TEST(AesRawTest, RejectsBadArgs) {
    std::string err, out;
    EXPECT_FALSE(crypto::aes_raw("encrypt", "cbc", std::string(15, '\0'), std::string(16, '\0'),
                                 std::string(16, '\0'), &out, &err));
    EXPECT_NE(err.find("16、24 或 32"), std::string::npos);
    EXPECT_FALSE(crypto::aes_raw("encrypt", "cbc", std::string(16, '\0'), std::string(8, '\0'),
                                 std::string(16, '\0'), &out, &err));
    EXPECT_FALSE(crypto::aes_raw("encrypt", "cbc", std::string(16, '\0'), std::string(16, '\0'),
                                 std::string(15, '\0'), &out, &err));
    EXPECT_NE(err.find("16 的倍数"), std::string::npos);
    EXPECT_FALSE(crypto::aes_raw("xor", "cbc", std::string(16, '\0'), std::string(16, '\0'),
                                 std::string(16, '\0'), &out, &err));
    // ECB 拒绝带 IV
    EXPECT_FALSE(crypto::aes_raw("encrypt", "ecb", std::string(16, '\0'), std::string(16, '\0'),
                                 std::string(16, '\0'), &out, &err));
    EXPECT_NE(err.find("ECB"), std::string::npos);
}

/* ---- CryptoJS / OpenSSL 信封 ---- */

TEST(AesEnvelopeTest, MatchesOpenSSLReference) {
    // printf 'hello 百宝箱' | openssl enc -aes-256-cbc -pass pass:pass -md md5 -S 6162636465666768
    std::string err, out;
    ASSERT_TRUE(crypto::aes_envelope("encrypt", "cbc", "pass", "abcdefgh", "hello 百宝箱",
                                     &out, &err)) << err;
    EXPECT_EQ(hex(out),
              "53616c7465645f5f6162636465666768c4b451c8d2a01e935254a5b90155e64d");
}

TEST(AesEnvelopeTest, RoundtripAndUtf8) {
    std::string err, env, plain;
    ASSERT_TRUE(crypto::aes_envelope("encrypt", "cbc", "口令", "12345678", "数据 secret 🔐",
                                     &env, &err)) << err;
    ASSERT_TRUE(env.compare(0, 8, "Salted__") == 0);
    ASSERT_TRUE(crypto::aes_envelope("decrypt", "cbc", "口令", "", env, &plain, &err)) << err;
    EXPECT_EQ(plain, "数据 secret 🔐");
}

TEST(AesEnvelopeTest, WrongPassphraseFailsUnpad) {
    std::string err, env, plain;
    ASSERT_TRUE(crypto::aes_envelope("encrypt", "cbc", "right", "abcdefgh", "hello", &env, &err));
    EXPECT_FALSE(crypto::aes_envelope("decrypt", "cbc", "wrong", "", env, &plain, &err));
    EXPECT_NE(err.find("填充校验失败"), std::string::npos);
}

TEST(AesEnvelopeTest, CtrNoPadding) {
    std::string err, env, plain;
    ASSERT_TRUE(crypto::aes_envelope("encrypt", "ctr", "p", "abcdefgh", "hello", &env, &err))
        << err;
    // 信封头(16) + 5 字节密文（CTR 不填充）
    EXPECT_EQ(env.size(), 21u);
    ASSERT_TRUE(crypto::aes_envelope("decrypt", "ctr", "p", "", env, &plain, &err)) << err;
    EXPECT_EQ(plain, "hello");
}

TEST(AesEnvelopeTest, MalformedEnvelopeRejected) {
    std::string err, out;
    EXPECT_FALSE(crypto::aes_envelope("decrypt", "cbc", "p", "", "garbage!!", &out, &err));
    EXPECT_NE(err.find("Salted__"), std::string::npos);
    EXPECT_FALSE(crypto::aes_envelope("encrypt", "cbc", "", "abcdefgh", "x", &out, &err));
}

/* ---- PKCS7 ---- */

TEST(Pkcs7Test, PadUnpadRoundtrip) {
    for (size_t n = 0; n <= 32; n++) {
        const std::string data = repeat('x', int(n));
        std::string padded = crypto::pad_pkcs7(data);
        EXPECT_EQ(padded.size(), (n / 16 + 1) * 16);
        std::string err;
        ASSERT_TRUE(crypto::unpad_pkcs7(&padded, &err)) << "n=" << n;
        EXPECT_EQ(padded, data);
    }
    std::string err;
    std::string bad(15, 'x');
    EXPECT_FALSE(crypto::unpad_pkcs7(&bad, &err)); // 长度不是 16 的倍数
    bad = std::string(16, '\x11');
    bad[15] = '\x05'; // 声称填充 5 但内容不对
    EXPECT_FALSE(crypto::unpad_pkcs7(&bad, &err));
}

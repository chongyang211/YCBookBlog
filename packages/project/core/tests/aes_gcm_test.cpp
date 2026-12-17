// AES-GCM / AES-192 测试：NIST SP 800-38D 固定向量 + roundtrip + 篡改检测
// 向量由 Python cryptography（OpenSSL 后端）实算生成。
#include <gtest/gtest.h>

#include "support/crypto.hpp"
#include "support/hash.hpp"

namespace crypto = box::crypto;

namespace {

std::string unhex(const std::string& h) {
    const auto hv = [](char c) -> int {
        if (c >= '0' && c <= '9') return c - '0';
        if (c >= 'a' && c <= 'f') return c - 'a' + 10;
        return c - 'A' + 10;
    };
    std::string out;
    for (size_t i = 0; i + 1 < h.size(); i += 2)
        out.push_back(char(hv(h[i]) * 16 + hv(h[i + 1])));
    return out;
}

std::string hex(const std::string& s) { return box::hash::to_hex( // NOLINT(readability-identifier-length)
    reinterpret_cast<const uint8_t*>(s.data()), s.size()); }

} // namespace

TEST(AesGcmTest, NistAes128WithAad) {
    // NIST SP 800-38D Test Case 4（60 字节明文 + 20 字节 AAD）
    const std::string key = unhex("feffe9928665731c6d6a8f9467308308");
    const std::string iv = unhex("cafebabefacedbaddecaf888");
    const std::string aad = unhex("feedfacedeadbeeffeedfacedeadbeefabaddad2");
    const std::string pt = unhex(
        "d9313225f88406e5a55909c5aff5269a"
        "86a7a9531534f7da2e4c303d8a318a72"
        "1c3c0c95956809532fcf0e2449a6b525"
        "b16aedf5aa0de657ba637dc1");
    std::string ct, tag, err;
    ASSERT_TRUE(crypto::aes_gcm("encrypt", key, iv, aad, pt, "", &ct, &tag, &err)) << err;
    EXPECT_EQ(hex(ct),
              "42831ec2217774244b7221b784d0d49c"
              "e3aa212f2c02a4e035c17e2329aca12e"
              "21d514b25466931c7d8f6a5aac84aa05"
              "1ba30b396a0aac973d58e669");
    EXPECT_EQ(hex(tag), "e3e84d0ed32e10744bd4e7f5af9a3379");
    std::string back;
    ASSERT_TRUE(crypto::aes_gcm("decrypt", key, iv, aad, ct, tag, &back, nullptr, &err))
        << err;
    EXPECT_EQ(back, pt);
}

TEST(AesGcmTest, NistAes192WithAad) {
    const std::string key = unhex("feffe9928665731c6d6a8f9467308308feffe9928665731c");
    const std::string iv = unhex("cafebabefacedbaddecaf888");
    const std::string aad = unhex("feedfacedeadbeeffeedfacedeadbeefabaddad2");
    const std::string pt = unhex(
        "d9313225f88406e5a55909c5aff5269a"
        "86a7a9531534f7da2e4c303d8a318a72"
        "1c3c0c95956809532fcf0e2449a6b525"
        "b16aedf5aa0de657ba637dc1");
    std::string ct, tag, err;
    ASSERT_TRUE(crypto::aes_gcm("encrypt", key, iv, aad, pt, "", &ct, &tag, &err)) << err;
    EXPECT_EQ(hex(ct),
              "3980ca0b3c00e841eb06fac4872a2757"
              "859e1ceaa6efd984628593b40ca1e19c"
              "7d773d00c144c525ac619d18c84a3f47"
              "18e2448b2fe324d9ccda21e8");
    EXPECT_EQ(hex(tag), "b32bfde61504c4809bdd5710671a870b");
    std::string back;
    ASSERT_TRUE(crypto::aes_gcm("decrypt", key, iv, aad, ct, tag, &back, nullptr, &err));
    EXPECT_EQ(back, pt);
}

TEST(AesGcmTest, NistAes256WithAad) {
    const std::string key =
        unhex("feffe9928665731c6d6a8f9467308308feffe9928665731c6d6a8f9467308308");
    const std::string iv = unhex("cafebabefacedbaddecaf888");
    const std::string aad = unhex("feedfacedeadbeeffeedfacedeadbeefabaddad2");
    const std::string pt = unhex(
        "d9313225f88406e5a55909c5aff5269a"
        "86a7a9531534f7da2e4c303d8a318a72"
        "1c3c0c95956809532fcf0e2449a6b525"
        "b16aedf5aa0de657ba637dc1");
    std::string ct, tag, err;
    ASSERT_TRUE(crypto::aes_gcm("encrypt", key, iv, aad, pt, "", &ct, &tag, &err)) << err;
    EXPECT_EQ(hex(ct),
              "522dc1f099567d07f47f37a32a84427d"
              "643a8cdcbfe5c0c97598a2bd2555d1aa"
              "8cb08e48590dbb3da7b08b1056828838"
              "c5f61e6393ba7a0abcc9f09a");
    EXPECT_EQ(hex(tag), "063425bc9713ec049719bd826366d87a");
    std::string back;
    ASSERT_TRUE(crypto::aes_gcm("decrypt", key, iv, aad, ct, tag, &back, nullptr, &err));
    EXPECT_EQ(back, pt);
}

TEST(AesGcmTest, EmptyPlaintextTagMatchesNistTc1) {
    // NIST Test Case 1：全零密钥、全零 nonce、空明文、空 AAD → tag 58e2fcce…
    std::string ct, tag, err;
    ASSERT_TRUE(crypto::aes_gcm("encrypt", std::string(16, '\0'), std::string(12, '\0'),
                                "", "", "", &ct, &tag, &err))
        << err;
    EXPECT_TRUE(ct.empty());
    EXPECT_EQ(hex(tag), "58e2fccefa7e3061367f1d57a4e7455a");
}

TEST(AesGcmTest, NonMultipleLengthRoundtrip) {
    const std::string key(16, '\0');
    const std::string iv(12, '\0');
    std::string ct, tag, err;
    ASSERT_TRUE(crypto::aes_gcm("encrypt", key, iv, "x", "abc", "", &ct, &tag, &err))
        << err;
    EXPECT_EQ(hex(ct), "62eab9");
    EXPECT_EQ(hex(tag), "a9bb0087a63d4d9b1fd3e10c0f9a5356");
    std::string back;
    ASSERT_TRUE(crypto::aes_gcm("decrypt", key, iv, "x", ct, tag, &back, nullptr, &err));
    EXPECT_EQ(back, "abc");
}

TEST(AesGcmTest, TamperDetection) {
    const std::string key(16, '\x42');
    const std::string iv(12, '\0');
    std::string ct, tag, err;
    ASSERT_TRUE(crypto::aes_gcm("encrypt", key, iv, "aad", "百宝箱 toolbox!", "", &ct, &tag,
                                &err));
    // 篡改密文
    std::string bad_ct = ct;
    bad_ct[0] = char(bad_ct[0] ^ 1);
    std::string out;
    EXPECT_FALSE(crypto::aes_gcm("decrypt", key, iv, "aad", bad_ct, tag, &out, nullptr, &err));
    EXPECT_NE(err.find("认证失败"), std::string::npos);
    // 篡改 AAD
    err.clear();
    EXPECT_FALSE(crypto::aes_gcm("decrypt", key, iv, "aaE", ct, tag, &out, nullptr, &err));
    EXPECT_NE(err.find("认证失败"), std::string::npos);
    // 篡改 tag
    err.clear();
    std::string bad_tag = tag;
    bad_tag[15] = char(bad_tag[15] ^ 0x80);
    EXPECT_FALSE(crypto::aes_gcm("decrypt", key, iv, "aad", ct, bad_tag, &out, nullptr, &err));
}

TEST(AesGcmTest, RejectsBadArgs) {
    std::string out, tag, err;
    // nonce 非 12 字节
    EXPECT_FALSE(crypto::aes_gcm("encrypt", std::string(16, '\0'), std::string(11, '\0'),
                                 "", "x", "", &out, &tag, &err));
    EXPECT_NE(err.find("12"), std::string::npos);
    // 密钥长度非法
    err.clear();
    EXPECT_FALSE(crypto::aes_gcm("encrypt", std::string(15, '\0'), std::string(12, '\0'),
                                 "", "x", "", &out, &tag, &err));
    // 解密缺 tag
    err.clear();
    EXPECT_FALSE(crypto::aes_gcm("decrypt", std::string(16, '\0'), std::string(12, '\0'),
                                 "", "x", "", &out, &tag, &err));
    EXPECT_NE(err.find("16"), std::string::npos);
}

TEST(Aes192Test, NistEcbSingleBlock) {
    std::string out, err;
    ASSERT_TRUE(crypto::aes_raw("encrypt", "ecb",
                                unhex("feffe9928665731c6d6a8f9467308308feffe9928665731c"),
                                "", unhex("6bc1bee22e409f96e93d7e117393172a"), &out, &err))
        << err;
    EXPECT_EQ(hex(out), "9ba54d55d7ad88bb2d8be47953cb4c1c");
    std::string back;
    ASSERT_TRUE(crypto::aes_raw("decrypt", "ecb",
                                unhex("feffe9928665731c6d6a8f9467308308feffe9928665731c"),
                                "", out, &back, &err));
    EXPECT_EQ(back, unhex("6bc1bee22e409f96e93d7e117393172a"));
}

TEST(Aes192Test, NistCtrFirstBlock) {
    std::string out, err;
    ASSERT_TRUE(crypto::aes_raw("encrypt", "ctr",
                                unhex("feffe9928665731c6d6a8f9467308308feffe9928665731c"),
                                unhex("cafebabefacedbaddecaf888deadbeef"),
                                unhex("6bc1bee22e409f96e93d7e117393172a"), &out, &err))
        << err;
    EXPECT_EQ(hex(out), "0bff0bb67cd6ae9f6798a5f82c10f51b");
}

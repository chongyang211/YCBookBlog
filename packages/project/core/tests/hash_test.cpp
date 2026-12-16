// hash_test —— MD5 / SHA-1 / SHA-256 标准向量（值经 macOS shasum/md5 生成固化）
#include "support/hash.hpp"

#include <gtest/gtest.h>
#include <string>

namespace {

const char k_alpha[] = "abcdefghijklmnopqrstuvwxyz";
const char k_fox56[] =
    "abcdbcdecdefdefgefghfghighijhijkijkljklmklmnlmnomnopnopq"; // 56 字节：恰好单块填充

std::string repeat(char c, int n) { return std::string(size_t(n), c); }

} // namespace

TEST(Md5Test, StandardVectors) {
    EXPECT_EQ(box::hash::md5_hex(""), "d41d8cd98f00b204e9800998ecf8427e");
    EXPECT_EQ(box::hash::md5_hex("a"), "0cc175b9c0f1b6a831c399e269772661");
    EXPECT_EQ(box::hash::md5_hex("abc"), "900150983cd24fb0d6963f7d28e17f72");
    EXPECT_EQ(box::hash::md5_hex("message digest"), "f96b697d7cb7938d525a2f31aaf161d0");
    EXPECT_EQ(box::hash::md5_hex(k_alpha), "c3fcd3d76192e4007dfb496cca67e13b");
    EXPECT_EQ(box::hash::md5_hex(repeat('a', 1000)), "cabe45dcc9ae5b66ba86600cca6b8ba8");
}

TEST(Sha1Test, StandardVectors) {
    EXPECT_EQ(box::hash::sha1_hex(""), "da39a3ee5e6b4b0d3255bfef95601890afd80709");
    EXPECT_EQ(box::hash::sha1_hex("abc"), "a9993e364706816aba3e25717850c26c9cd0d89d");
    EXPECT_EQ(box::hash::sha1_hex(k_fox56), "84983e441c3bd26ebaae4aa1f95129e5e54670f1");
    EXPECT_EQ(box::hash::sha1_hex(k_alpha), "32d10c7b8cf96570ca04ce37f2a19d84240d3a89");
}

TEST(Sha256Test, StandardVectors) {
    EXPECT_EQ(box::hash::sha256_hex(""),
              "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855");
    EXPECT_EQ(box::hash::sha256_hex("abc"),
              "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad");
    EXPECT_EQ(box::hash::sha256_hex(k_fox56),
              "248d6a61d20638b8e5c026930c3e6039a33ce45964ff2167f6ecedd419db06c1");
    EXPECT_EQ(box::hash::sha256_hex(k_alpha),
              "71c480df93d6ae2f1efad1447c66c9525e316218cf51fc8d9ed832f2daf18b73");
    EXPECT_EQ(box::hash::sha256_hex(repeat('a', 1000)),
              "41edece42d63e8d9bf515a9ba6932e1c20cbc9f5a5d134645adb5db1b9737ea3");
}

TEST(HashUtf8ChineseTest, SystemToolVectors) {
    // 系统工具固化：printf '百宝箱' | md5 / shasum -a 256 / shasum -a 1
    EXPECT_EQ(box::hash::md5_hex("百宝箱"), "542da5728b75b8ea362272a9b4cf19d5");
    EXPECT_EQ(box::hash::sha1_hex("百宝箱"), "e451aef5a0da5fa63eb4910c3a0509911af05431");
    EXPECT_EQ(box::hash::sha256_hex("百宝箱"),
              "7b2a5133349a7018b0710a84a0fbb31de8467e03a37e5e727fdf330f9a99aaab");
}

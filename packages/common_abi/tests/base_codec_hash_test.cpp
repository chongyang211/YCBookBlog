// base / codec / hash 测试
#include <cstring>
#include <string>

#include "test_util.h"
#include "yc_test.h"

namespace {

std::string b64(const std::string& s, int url = 0, int pad = 1) {
  char* out = nullptr;
  size_t n = 0;
  if (yc_base64_encode(s.data(), s.size(), url, pad, &out, &n) != YC_OK) return "<err>";
  std::string r(out, n);
  yc_free(out);
  return r;
}

int b64d(const std::string& s, std::string* out) {
  void* p = nullptr;
  size_t n = 0;
  const int rc = yc_base64_decode(s.data(), s.size(), &p, &n);
  if (rc == YC_OK) {
    out->assign(static_cast<char*>(p), n);
    yc_free(p);
  }
  return rc;
}

std::string digest_hex(int algo, const std::string& s) {
  uint8_t d[YC_HASH_MAX_DIGEST];
  size_t n = 0;
  if (yc_hash(algo, s.data(), s.size(), d, sizeof(d), &n) != YC_OK) return "<err>";
  char* hex = nullptr;
  size_t hn = 0;
  yc_hex_encode(d, n, 0, &hex, &hn);
  std::string r(hex, hn);
  yc_free(hex);
  return r;
}

}  // namespace

YC_TEST(base, version) {
  YC_EXPECT_EQ(yc_abi_version() >> 16, static_cast<uint32_t>(YC_ABI_VERSION_MAJOR));
  YC_EXPECT_TRUE(std::strstr(yc_version_string(), "yc_common ") != nullptr);
#ifdef YC_TEST_NO_THREADS
  YC_EXPECT_EQ(yc_has_feature("threads"), 0);
#else
  YC_EXPECT_EQ(yc_has_feature("threads"), 1);
#endif
  YC_EXPECT_EQ(yc_has_feature("nope"), 0);
  YC_EXPECT_EQ(yc_has_feature(nullptr), 0);
}

YC_TEST(base, error_strings) {
  YC_EXPECT_STREQ(yc_error_name(YC_E_FORMAT), "YC_E_FORMAT");
  YC_EXPECT_STREQ(yc_error_name(12345), "YC_E_UNKNOWN");
  YC_EXPECT_TRUE(yc_error_message(-777) != nullptr);
  YC_EXPECT_TRUE(yc_last_error_message() != nullptr);
}

YC_TEST(base, last_error_is_thread_local_and_detailed) {
  void* p = nullptr;
  size_t n = 0;
  YC_EXPECT_EQ(yc_hex_decode("zz", 2, &p, &n), YC_E_FORMAT);
  YC_EXPECT_TRUE(std::strstr(yc_last_error_message(), "yc_hex_decode") != nullptr);
  YC_EXPECT_TRUE(p == nullptr);
}

YC_TEST(codec, base64_rfc4648_vectors) {
  YC_EXPECT_EQ(b64(""), "");
  YC_EXPECT_EQ(b64("f"), "Zg==");
  YC_EXPECT_EQ(b64("fo"), "Zm8=");
  YC_EXPECT_EQ(b64("foo"), "Zm9v");
  YC_EXPECT_EQ(b64("foob"), "Zm9vYg==");
  YC_EXPECT_EQ(b64("fooba"), "Zm9vYmE=");
  YC_EXPECT_EQ(b64("foobar"), "Zm9vYmFy");
  YC_EXPECT_EQ(b64("f", 0, 0), "Zg");
  YC_EXPECT_EQ(b64("\xfb\xff", 1, 0), "-_8");
  YC_EXPECT_EQ(b64("\xfb\xff", 0, 1), "+/8=");
}

YC_TEST(codec, base64_decode_variants_and_errors) {
  std::string out;
  YC_EXPECT_EQ(b64d("Zm9vYmFy", &out), YC_OK);
  YC_EXPECT_EQ(out, "foobar");
  YC_EXPECT_EQ(b64d("Zm9vYg", &out), YC_OK);  // 缺省填充
  YC_EXPECT_EQ(out, "foob");
  YC_EXPECT_EQ(b64d("-_8", &out), YC_OK);  // url-safe
  YC_EXPECT_EQ(out, "\xfb\xff");
  YC_EXPECT_EQ(b64d("Zm9v\r\nYmFy\n", &out), YC_OK);  // 空白
  YC_EXPECT_EQ(out, "foobar");
  YC_EXPECT_EQ(b64d("Zm9v!", &out), YC_E_FORMAT);
  YC_EXPECT_EQ(b64d("Z", &out), YC_E_FORMAT);
  YC_EXPECT_EQ(b64d("Zg=x", &out), YC_E_FORMAT);
  YC_EXPECT_EQ(b64d("Zg===", &out), YC_E_FORMAT);
  // 二进制往返
  std::string bin;
  for (int i = 0; i < 256; ++i) bin += static_cast<char>(i);
  YC_EXPECT_EQ(b64d(b64(bin), &out), YC_OK);
  YC_EXPECT_EQ(out, bin);
  // NUL 结尾长度
  void* p = nullptr;
  size_t n = 0;
  YC_EXPECT_EQ(yc_base64_decode("Zm9v", YC_NUL_TERMINATED, &p, &n), YC_OK);
  YC_EXPECT_EQ(n, 3u);
  YC_EXPECT_EQ(static_cast<char*>(p)[3], '\0');  // 输出带 NUL
  yc_free(p);
}

YC_TEST(codec, hex) {
  char* s = nullptr;
  size_t n = 0;
  YC_EXPECT_EQ(yc_hex_encode("\x01\xab\xff", 3, 1, &s, &n), YC_OK);
  YC_EXPECT_STREQ(s, "01ABFF");
  yc_free(s);
  void* p = nullptr;
  YC_EXPECT_EQ(yc_hex_decode("01abFF", YC_NUL_TERMINATED, &p, &n), YC_OK);
  YC_EXPECT_EQ(n, 3u);
  YC_EXPECT_EQ(std::memcmp(p, "\x01\xab\xff", 3), 0);
  yc_free(p);
  YC_EXPECT_EQ(yc_hex_decode("abc", 3, &p, &n), YC_E_FORMAT);
  YC_EXPECT_EQ(yc_hex_decode("g0", 2, &p, &n), YC_E_FORMAT);
  YC_EXPECT_EQ(yc_hex_decode("\x01" "0", 2, &p, &n), YC_E_FORMAT);  // 控制字符不得被当成 hex
  YC_EXPECT_EQ(yc_hex_encode(nullptr, 1, 0, &s, &n), YC_E_INVALID_ARG);
  YC_EXPECT_EQ(yc_hex_encode(nullptr, 0, 0, &s, &n), YC_OK);
  YC_EXPECT_STREQ(s, "");
  yc_free(s);
}

YC_TEST(codec, percent) {
  char* s = nullptr;
  size_t n = 0;
  YC_EXPECT_EQ(yc_percent_encode("a b&c=中", YC_NUL_TERMINATED, 0, &s, &n), YC_OK);
  YC_EXPECT_STREQ(s, "a%20b%26c%3D%E4%B8%AD");
  yc_free(s);
  YC_EXPECT_EQ(yc_percent_encode("a b", YC_NUL_TERMINATED, 1, &s, &n), YC_OK);
  YC_EXPECT_STREQ(s, "a+b");
  yc_free(s);
  YC_EXPECT_EQ(yc_percent_decode("a+b%2B%e4%b8%ad", YC_NUL_TERMINATED, 1, &s, &n), YC_OK);
  YC_EXPECT_STREQ(s, "a b+中");
  yc_free(s);
  YC_EXPECT_EQ(yc_percent_decode("a+b", YC_NUL_TERMINATED, 0, &s, &n), YC_OK);
  YC_EXPECT_STREQ(s, "a+b");
  yc_free(s);
  YC_EXPECT_EQ(yc_percent_decode("%4", YC_NUL_TERMINATED, 0, &s, &n), YC_E_FORMAT);
  YC_EXPECT_EQ(yc_percent_decode("%", YC_NUL_TERMINATED, 0, &s, &n), YC_E_FORMAT);
  YC_EXPECT_EQ(yc_percent_decode("%zz", YC_NUL_TERMINATED, 0, &s, &n), YC_E_FORMAT);
}

YC_TEST(codec, utf8_validate) {
  size_t off = 99;
  YC_EXPECT_EQ(yc_utf8_validate("hello 中文 😀", YC_NUL_TERMINATED, &off), YC_OK);
  YC_EXPECT_EQ(yc_utf8_validate("ab\xC0\xAF", 4, &off), YC_E_FORMAT);  // 过长编码
  YC_EXPECT_EQ(off, 2u);
  YC_EXPECT_EQ(yc_utf8_validate("\xED\xA0\x80", 3, &off), YC_E_FORMAT);  // 代理区
  YC_EXPECT_EQ(yc_utf8_validate("\xF4\x90\x80\x80", 4, &off), YC_E_FORMAT);  // > U+10FFFF
  YC_EXPECT_EQ(yc_utf8_validate("\xE4\xB8", 2, &off), YC_E_FORMAT);  // 截断
  YC_EXPECT_EQ(yc_utf8_validate("x\xFF", 2, &off), YC_E_FORMAT);
  YC_EXPECT_EQ(off, 1u);
  YC_EXPECT_EQ(yc_utf8_validate("", 0, nullptr), YC_OK);
}

YC_TEST(hash, known_vectors) {
  YC_EXPECT_EQ(digest_hex(YC_HASH_CRC32, "123456789"), "cbf43926");
  YC_EXPECT_EQ(digest_hex(YC_HASH_CRC32, ""), "00000000");
  YC_EXPECT_EQ(digest_hex(YC_HASH_MD5, ""), "d41d8cd98f00b204e9800998ecf8427e");
  YC_EXPECT_EQ(digest_hex(YC_HASH_MD5, "abc"), "900150983cd24fb0d6963f7d28e17f72");
  YC_EXPECT_EQ(digest_hex(YC_HASH_SHA1, "abc"), "a9993e364706816aba3e25717850c26c9cd0d89d");
  YC_EXPECT_EQ(digest_hex(YC_HASH_SHA256, ""), "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855");
  YC_EXPECT_EQ(digest_hex(YC_HASH_SHA256, "abc"), "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad");
  // 跨块边界（56 / 64 字节）
  YC_EXPECT_EQ(digest_hex(YC_HASH_SHA256, "abcdbcdecdefdefgefghfghighijhijkijkljklmklmnlmnomnopnopq"),
               "248d6a61d20638b8e5c026930c3e6039a33ce45964ff2167f6ecedd419db06c1");
  YC_EXPECT_EQ(digest_hex(YC_HASH_SHA1, "abcdbcdecdefdefgefghfghighijhijkijkljklmklmnlmnomnopnopq"),
               "84983e441c3bd26ebaae4aa1f95129e5e54670f1");
  YC_EXPECT_EQ(digest_hex(YC_HASH_MD5, "12345678901234567890123456789012345678901234567890123456789012345678901234567890"),
               "57edf4a22be3c955ac49da2e2107b67a");
}

YC_TEST(hash, streaming_equals_oneshot) {
  std::string big(100000, '\0');
  for (size_t i = 0; i < big.size(); ++i) big[i] = static_cast<char>((i * 31 + 7) & 0xFF);
  for (int algo = YC_HASH_CRC32; algo <= YC_HASH_SHA256; ++algo) {
    yc_hasher* h = nullptr;
    YC_ASSERT_EQ(yc_hasher_create(algo, &h), YC_OK);
    size_t pos = 0, step = 1;
    while (pos < big.size()) {
      const size_t take = std::min(step, big.size() - pos);
      yc_hasher_update(h, big.data() + pos, take);
      pos += take;
      step = step * 3 % 97 + 1;
    }
    uint8_t a[64], b[64];
    size_t na = 0, nb = 0;
    YC_EXPECT_EQ(yc_hasher_final(h, a, sizeof(a), &na), YC_OK);
    YC_EXPECT_EQ(yc_hash(algo, big.data(), big.size(), b, sizeof(b), &nb), YC_OK);
    YC_EXPECT_EQ(na, nb);
    YC_EXPECT_EQ(std::memcmp(a, b, na), 0);
    YC_EXPECT_EQ(yc_hasher_reset(h), YC_OK);
    yc_hasher_update(h, "abc", 3);
    YC_EXPECT_EQ(yc_hasher_final(h, a, sizeof(a), &na), YC_OK);
    yc_hash(algo, "abc", 3, b, sizeof(b), &nb);
    YC_EXPECT_EQ(std::memcmp(a, b, na), 0);
    yc_hasher_destroy(h);
  }
}

YC_TEST(hash, errors) {
  uint8_t small[8];
  size_t n = 0;
  YC_EXPECT_EQ(yc_hash(YC_HASH_SHA256, "x", 1, small, sizeof(small), &n), YC_E_BUFFER_TOO_SMALL);
  YC_EXPECT_EQ(n, 32u);
  YC_EXPECT_EQ(yc_hash(99, "x", 1, small, sizeof(small), &n), YC_E_UNSUPPORTED);
  YC_EXPECT_EQ(yc_hash_digest_size(YC_HASH_SHA1), 20);
  yc_hasher* h = nullptr;
  YC_EXPECT_EQ(yc_hasher_create(0, &h), YC_E_UNSUPPORTED);
  YC_EXPECT_TRUE(h == nullptr);
  yc_hasher_destroy(nullptr);
}

// yc.codec — base64 / hex / percent / ValidateUtf8 单元测试
#include "codec/codec.h"

#include <cstdint>
#include <string>

#include "yc_test.h"

YC_TEST(codec, base64_roundtrip_and_urlsafe) {
  const std::string text = "hello";
  YC_EXPECT_STREQ(common::codec::Base64Encode(text.data(), text.size()), "aGVsbG8=");
  std::string out;
  YC_EXPECT_TRUE(common::codec::Base64Decode("aGVsbG8=", &out).ok());
  YC_EXPECT_EQ(out, text);
  // url-safe 无填充也能解；空白被忽略
  const std::string url = common::codec::Base64Encode(text.data(), text.size(), true, false);
  YC_EXPECT_TRUE(common::codec::Base64Decode(url, &out).ok());
  YC_EXPECT_EQ(out, text);
  YC_EXPECT_TRUE(common::codec::Base64Decode("aGVs bG8=", &out).ok());
  YC_EXPECT_EQ(out, text);
  YC_EXPECT_TRUE(common::codec::Base64Decode("a!b", &out).code() == common::Errc::kFormat);
}

YC_TEST(codec, hex_case_and_invalid) {
  const uint8_t bytes[4] = {0xde, 0xad, 0xbe, 0xef};
  YC_EXPECT_STREQ(common::codec::HexEncode(bytes, sizeof(bytes)), "deadbeef");
  YC_EXPECT_STREQ(common::codec::HexEncode(bytes, sizeof(bytes), true), "DEADBEEF");
  std::string out;
  YC_EXPECT_TRUE(common::codec::HexDecode("AaBb", &out).ok());
  YC_EXPECT_EQ(out.size(), 2u);
  YC_EXPECT_EQ(static_cast<uint8_t>(out[0]), 0xaa);
  YC_EXPECT_TRUE(common::codec::HexDecode("abc", &out).code() == common::Errc::kFormat);
  YC_EXPECT_TRUE(common::codec::HexDecode("zz", &out).code() == common::Errc::kFormat);
}

YC_TEST(codec, percent_and_form_mode) {
  YC_EXPECT_STREQ(common::codec::PercentEncode("a b/c"), "a%20b%2Fc");
  std::string out;
  YC_EXPECT_TRUE(common::codec::PercentDecode("%2Fa%20b", false, &out).ok());
  YC_EXPECT_EQ(out, "/a b");
  YC_EXPECT_STREQ(common::codec::PercentEncode("a b", true), "a+b");
  YC_EXPECT_TRUE(common::codec::PercentDecode("a+b", true, &out).ok());
  YC_EXPECT_EQ(out, "a b");
  YC_EXPECT_TRUE(common::codec::PercentDecode("a+b", false, &out).ok());
  YC_EXPECT_EQ(out, "a+b");
  YC_EXPECT_TRUE(common::codec::PercentDecode("%zz", false, &out).code() == common::Errc::kFormat);
}

YC_TEST(codec, validate_utf8_error_offset) {
  size_t off = 12345;
  YC_EXPECT_TRUE(common::codec::ValidateUtf8("ok", &off).ok());
  YC_EXPECT_EQ(off, 0u);
  YC_EXPECT_TRUE(common::codec::ValidateUtf8("ok\xff", &off).code() == common::Errc::kFormat);
  YC_EXPECT_EQ(off, 2u);
  YC_EXPECT_TRUE(common::codec::ValidateUtf8(std::string(1, '\xff')).code() == common::Errc::kFormat);
}

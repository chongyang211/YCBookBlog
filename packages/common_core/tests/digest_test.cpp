// yc.digest — CRC32 / MD5 / SHA 已知答案与流式一致性单元测试
#include "codec/codec.h"
#include "digest/digest.h"

#include <cstdint>
#include <string>

#include "yc_test.h"

YC_TEST(digest, is_known_and_digest_size) {
  using common::digest::Algorithm;
  YC_EXPECT_TRUE(common::digest::IsKnown(static_cast<int32_t>(Algorithm::kCrc32)));
  YC_EXPECT_TRUE(common::digest::IsKnown(static_cast<int32_t>(Algorithm::kSha256)));
  YC_EXPECT_FALSE(common::digest::IsKnown(0));
  YC_EXPECT_FALSE(common::digest::IsKnown(99));
  YC_EXPECT_EQ(common::digest::DigestSize(Algorithm::kCrc32), 4u);
  YC_EXPECT_EQ(common::digest::DigestSize(Algorithm::kMd5), 16u);
  YC_EXPECT_EQ(common::digest::DigestSize(Algorithm::kSha1), 20u);
  YC_EXPECT_EQ(common::digest::DigestSize(Algorithm::kSha256), 32u);
  YC_EXPECT_EQ(common::digest::kMaxDigestSize, 64u);
}

YC_TEST(digest, known_answers) {
  using common::digest::Algorithm;
  const std::string abc = "abc";
  YC_EXPECT_STREQ(common::digest::ComputeHex(Algorithm::kCrc32, "123456789", 9), "cbf43926");
  YC_EXPECT_STREQ(common::digest::ComputeHex(Algorithm::kMd5, abc.data(), abc.size()),
                  "900150983cd24fb0d6963f7d28e17f72");
  YC_EXPECT_STREQ(common::digest::ComputeHex(Algorithm::kSha1, abc.data(), abc.size()),
                  "a9993e364706816aba3e25717850c26c9cd0d89d");
  YC_EXPECT_STREQ(common::digest::ComputeHex(Algorithm::kSha256, abc.data(), abc.size()),
                  "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad");
  YC_EXPECT_STREQ(common::digest::ComputeHex(Algorithm::kSha256, "", 0),
                  "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855");
}

YC_TEST(digest, streaming_matches_one_shot) {
  using common::digest::Algorithm;
  const std::string abc = "abc";
  const std::string once = common::digest::ComputeHex(Algorithm::kSha256, abc.data(), abc.size());
  common::digest::Hasher h(Algorithm::kSha256);
  YC_EXPECT_EQ(h.digest_size(), 32u);
  h.Update("ab", 2);
  h.Update("c", 1);
  uint8_t digest[64] = {0};
  h.Final(digest);
  YC_EXPECT_STREQ(common::codec::HexEncode(digest, h.digest_size()), once);
  h.Reset();
  h.Update(abc.data(), abc.size());
  h.Final(digest);
  YC_EXPECT_STREQ(common::codec::HexEncode(digest, h.digest_size()), once);
}

YC_TEST(digest, raw_compute_length) {
  const std::string raw = common::digest::Compute(common::digest::Algorithm::kCrc32, "123456789", 9);
  YC_EXPECT_EQ(raw.size(), 4u);
  YC_EXPECT_STREQ(common::codec::HexEncode(raw.data(), raw.size()), "cbf43926");
}

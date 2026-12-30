// yc.media — 格式嗅探 / LRC 解析单元测试
#include "media/media.h"

#include <string>

#include "yc_test.h"

YC_TEST(media, sniff_by_header) {
  using common::media::Format;
  using common::media::Sniff;
  const unsigned char mp3[] = {'I', 'D', '3', 4, 0, 0, 0, 0, 0, 0};
  const unsigned char flac[] = {'f', 'L', 'a', 'C', 0, 0, 0, 0x22};
  const unsigned char mp4[] = {0, 0, 0, 0x18, 'f', 't', 'y', 'p', 'i', 's', 'o', 'm', 0, 0, 2, 0};
  const unsigned char m4a[] = {0, 0, 0, 0x18, 'f', 't', 'y', 'p', 'M', '4', 'A', ' ', 0, 0, 2, 0};
  const unsigned char webm[] = {0x1A, 0x45, 0xDF, 0xA3, 1, 0, 0, 0, 0, 0, 0, 0x1F, 'w', 'e', 'b', 'm'};
  const unsigned char aac[] = {0xFF, 0xF1, 0x50, 0x80, 0, 0x1F, 0xFC};
  const unsigned char avi[] = {'R', 'I', 'F', 'F', 0, 0, 0, 0, 'A', 'V', 'I', ' '};
  YC_EXPECT_TRUE(Sniff(mp3, sizeof(mp3)) == Format::kMp3);
  YC_EXPECT_TRUE(Sniff(flac, sizeof(flac)) == Format::kFlac);
  YC_EXPECT_TRUE(Sniff(mp4, sizeof(mp4)) == Format::kMp4);
  YC_EXPECT_TRUE(Sniff(m4a, sizeof(m4a)) == Format::kM4a);
  YC_EXPECT_TRUE(Sniff(webm, sizeof(webm)) == Format::kWebm);
  YC_EXPECT_TRUE(Sniff(aac, sizeof(aac)) == Format::kAac);
  YC_EXPECT_TRUE(Sniff(avi, sizeof(avi)) == Format::kAvi);
  YC_EXPECT_TRUE(Sniff(nullptr, 0) == Format::kUnknown);
  YC_EXPECT_TRUE(common::media::IsVideo(Format::kMp4));
  YC_EXPECT_FALSE(common::media::IsVideo(Format::kFlac));
}

YC_TEST(media, lrc_parse_offset_translation_and_index) {
  const std::string text =
      "[ti:测试歌曲]\n[ar:某歌手]\n[offset:+100]\n"
      "[00:01.00][00:05.00]第一句\n[00:01.00]Line one\n[00:03.50]第二句\n";
  common::media::Lrc lrc;
  const common::Status st = common::media::Lrc::Parse(text, &lrc);
  YC_ASSERT_TRUE(st.ok());
  YC_EXPECT_EQ(lrc.line_count(), 3);  // 多时间戳行计两行
  YC_EXPECT_EQ(lrc.lines()[0].time_ms, 900);  // offset +100 → 1000-100
  YC_EXPECT_EQ(lrc.lines()[0].translation, "Line one");  // 同时间戳行变译文
  YC_EXPECT_EQ(lrc.IndexAt(0), -1);
  YC_EXPECT_EQ(lrc.IndexAt(3200), 0);
  YC_EXPECT_EQ(lrc.IndexAt(3500), 1);
  YC_EXPECT_TRUE(lrc.tag("ti") != nullptr && *lrc.tag("ti") == "测试歌曲");
  YC_EXPECT_TRUE(lrc.tag("AR") != nullptr && *lrc.tag("AR") == "某歌手");  // 大小写不敏感
}

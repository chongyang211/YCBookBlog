// media 测试：格式嗅探、各格式标签与时长、LRC 歌词、截断边界
#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

#include "media_fixtures.h"
#include "test_util.h"
#include "yc_test.h"

namespace {

yc_test::TempDir g_dir;  // 夹具文件统一写到临时目录

std::string WriteFile(const std::string& name, const std::string& bytes) {
  const std::string path = g_dir.file(name);
  std::ofstream(path, std::ios::binary).write(bytes.data(), static_cast<std::streamsize>(bytes.size()));
  return path;
}

int32_t Probe(const std::string& bytes) {
  int32_t fmt = -1;
  YC_EXPECT_EQ(yc_media_probe_bytes(bytes.data(), bytes.size(), &fmt), YC_OK);
  return fmt;
}

// 构建关闭 YC_WITH_MEDIA 时，函数仍可链接但返回 YC_E_UNSUPPORTED；功能用例此时跳过
bool media_enabled() { return yc_has_feature("media") == 1; }

std::string Field(const char* p) { return p ? std::string(p) : std::string("<null>"); }

// 读取并检查基本信息，返回 info（调用方负责 yc_media_info_free）
yc_media_info* Read(const std::string& path, int32_t with_cover = 1) {
  yc_media_info* info = nullptr;
  const int32_t rc = yc_media_read_info(path.c_str(), with_cover, &info);
  YC_EXPECT_EQ(rc, YC_OK);
  if (rc != YC_OK) return nullptr;
  YC_EXPECT_TRUE(info != nullptr);
  YC_EXPECT_EQ(info->struct_size, static_cast<uint32_t>(sizeof(yc_media_info)));
  return info;
}

}  // namespace

YC_TEST(media, probe_bytes) {
  if (!media_enabled()) return;
  YC_EXPECT_EQ(Probe(fixture::Mp3V23()), YC_MEDIA_MP3);
  YC_EXPECT_EQ(Probe(fixture::FlacFile()), YC_MEDIA_FLAC);
  YC_EXPECT_EQ(Probe(fixture::Mp4File()), YC_MEDIA_MP4);
  YC_EXPECT_EQ(Probe(fixture::OggVorbisFile()), YC_MEDIA_OGG);
  YC_EXPECT_EQ(Probe(fixture::OpusFile()), YC_MEDIA_OPUS);
  YC_EXPECT_EQ(Probe(fixture::WavFile()), YC_MEDIA_WAV);
  YC_EXPECT_EQ(Probe(fixture::AacFile()), YC_MEDIA_AAC);
  YC_EXPECT_EQ(Probe("M4A x"), YC_MEDIA_UNKNOWN);  // 不是合法文件头
  // 文件头用逐字节拼装，避免 "\x00A" 这类转义被编译器吞成一个十六进制转义
  std::string avi = "RIFF";
  fixture::Be32(&avi, 4);
  fixture::Str(&avi, "AVI ");
  YC_EXPECT_EQ(Probe(avi), YC_MEDIA_AVI);
  std::string mov;
  fixture::Be32(&mov, 20);
  fixture::Str(&mov, "ftyp");
  fixture::Str(&mov, "qt  ");
  fixture::Be32(&mov, 0);
  YC_EXPECT_EQ(Probe(mov), YC_MEDIA_MOV);
  std::string webm;
  for (uint8_t b : {0x1A, 0x45, 0xDF, 0xA3, 1, 0, 0, 0, 0, 0, 0, 0x1F}) fixture::U8(&webm, b);
  fixture::Str(&webm, "webm");
  YC_EXPECT_EQ(Probe(webm), YC_MEDIA_WEBM);
  std::string mkv = webm.substr(0, 12) + "matroska";
  YC_EXPECT_EQ(Probe(mkv), YC_MEDIA_MKV);
  YC_EXPECT_EQ(Probe(""), YC_MEDIA_UNKNOWN);
  YC_EXPECT_STREQ(yc_media_format_name(YC_MEDIA_FLAC), "flac");
  YC_EXPECT_STREQ(yc_media_format_name(999), "unknown");
  YC_EXPECT_EQ(yc_media_is_video(YC_MEDIA_MKV), 1);
  YC_EXPECT_EQ(yc_media_is_video(YC_MEDIA_M4A), 0);
}

YC_TEST(media, mp3_id3v2_3_utf16_cover_and_xing_duration) {
  if (!media_enabled()) return;
  const std::string path = WriteFile("v23.mp3", fixture::Mp3V23());
  int32_t fmt = 0;
  YC_EXPECT_EQ(yc_media_probe_file(path.c_str(), &fmt), YC_OK);
  YC_EXPECT_EQ(fmt, YC_MEDIA_MP3);
  yc_media_info* info = Read(path);
  if (!info) return;
  YC_EXPECT_STREQ(Field(info->title).c_str(), "Title V2");
  YC_EXPECT_STREQ(Field(info->artist).c_str(), "Artist V2");
  YC_EXPECT_STREQ(Field(info->album).c_str(), "Album V2");
  YC_EXPECT_STREQ(Field(info->album_artist).c_str(), "AA V2");
  YC_EXPECT_STREQ(Field(info->genre).c_str(), "Rock");
  YC_EXPECT_EQ(info->year, 2021);
  YC_EXPECT_EQ(info->track, 3);
  YC_EXPECT_EQ(info->disc, 2);
  YC_EXPECT_STREQ(Field(info->lyrics).c_str(), "Line one\nLine two");
  YC_EXPECT_EQ(info->duration_ms, 26122);  // 1000 帧 × 1152 采样 ÷ 44100Hz
  YC_EXPECT_EQ(info->sample_rate, 44100);
  YC_EXPECT_EQ(info->channels, 2);
  YC_EXPECT_EQ(info->cover_size, fixture::JpegBytes().size());
  YC_EXPECT_STREQ(Field(info->cover_mime).c_str(), "image/jpeg");
  YC_EXPECT_TRUE(info->cover != nullptr && std::string(static_cast<const char*>(info->cover), info->cover_size) == fixture::JpegBytes());
  yc_media_info_free(info);

  // 不读封面
  yc_media_info* nocover = Read(path, 0);
  if (!nocover) return;
  YC_EXPECT_TRUE(nocover->cover == nullptr);
  YC_EXPECT_EQ(nocover->cover_size, static_cast<size_t>(0));
  YC_EXPECT_STREQ(Field(nocover->title).c_str(), "Title V2");
  yc_media_info_free(nocover);
}

YC_TEST(media, mp3_id3v2_4_and_v2_2) {
  if (!media_enabled()) return;
  const std::string v24 = WriteFile("v24.mp3", fixture::Mp3V24());
  yc_media_info* info = Read(v24);
  if (!info) return;
  YC_EXPECT_STREQ(Field(info->title).c_str(), "Title V4");
  YC_EXPECT_STREQ(Field(info->artist).c_str(), "Artist V4");
  YC_EXPECT_EQ(info->year, 2024);
  YC_EXPECT_EQ(info->format, YC_MEDIA_MP3);
  yc_media_info_free(info);

  const std::string v22 = WriteFile("v22.mp3", fixture::Mp3V22());
  info = Read(v22);
  if (!info) return;
  YC_EXPECT_STREQ(Field(info->title).c_str(), "Title V22");
  YC_EXPECT_STREQ(Field(info->artist).c_str(), "Artist V22");
  YC_EXPECT_EQ(info->year, 1999);
  YC_EXPECT_EQ(info->cover_size, fixture::JpegBytes().size());
  YC_EXPECT_STREQ(Field(info->cover_mime).c_str(), "image/jpeg");
  yc_media_info_free(info);
}

YC_TEST(media, mp3_id3v1_fallback) {
  if (!media_enabled()) return;
  const std::string path = WriteFile("v1.mp3", fixture::Mp3V1Only());
  yc_media_info* info = Read(path);
  if (!info) return;
  YC_EXPECT_STREQ(Field(info->title).c_str(), "V1 Title");
  YC_EXPECT_STREQ(Field(info->artist).c_str(), "V1 Artist");
  YC_EXPECT_STREQ(Field(info->album).c_str(), "V1 Album");
  YC_EXPECT_STREQ(Field(info->genre).c_str(), "Rock");
  YC_EXPECT_EQ(info->year, 2001);
  YC_EXPECT_EQ(info->track, 7);
  // 文件尾部有 ID3v1：帧数据从 0 开始，时长按 Xing 帧数算
  YC_EXPECT_EQ(info->duration_ms, 26122);
  yc_media_info_free(info);
}

YC_TEST(media, flac_vorbis_comment_and_picture) {
  if (!media_enabled()) return;
  const std::string path = WriteFile("a.flac", fixture::FlacFile());
  int32_t fmt = 0;
  YC_EXPECT_EQ(yc_media_probe_file(path.c_str(), &fmt), YC_OK);
  YC_EXPECT_EQ(fmt, YC_MEDIA_FLAC);
  yc_media_info* info = Read(path);
  if (!info) return;
  YC_EXPECT_STREQ(Field(info->title).c_str(), "Flac Title");
  YC_EXPECT_STREQ(Field(info->artist).c_str(), "Flac Artist");
  YC_EXPECT_STREQ(Field(info->album).c_str(), "Flac Album");
  YC_EXPECT_STREQ(Field(info->genre).c_str(), "Jazz");
  YC_EXPECT_STREQ(Field(info->lyrics).c_str(), "la la la");
  YC_EXPECT_EQ(info->track, 4);
  YC_EXPECT_EQ(info->year, 2019);
  YC_EXPECT_EQ(info->duration_ms, 2000);  // 88200 采样 ÷ 44100Hz
  YC_EXPECT_EQ(info->sample_rate, 44100);
  YC_EXPECT_EQ(info->channels, 2);
  YC_EXPECT_EQ(info->cover_size, fixture::JpegBytes().size());
  YC_EXPECT_STREQ(Field(info->cover_mime).c_str(), "image/jpeg");
  // 夹具文件很小，平均码率按整数计算为 0
  YC_EXPECT_TRUE(info->bitrate_kbps >= 0);
  yc_media_info_free(info);
}

YC_TEST(media, mp4_ilst_trkn_and_covr) {
  if (!media_enabled()) return;
  const std::string path = WriteFile("a.m4a", fixture::Mp4File());
  int32_t fmt = 0;
  YC_EXPECT_EQ(yc_media_probe_file(path.c_str(), &fmt), YC_OK);
  YC_EXPECT_EQ(fmt, YC_MEDIA_MP4);
  yc_media_info* info = Read(path);
  if (!info) return;
  YC_EXPECT_STREQ(Field(info->title).c_str(), "Mp4 Title");
  YC_EXPECT_STREQ(Field(info->artist).c_str(), "Mp4 Artist");
  YC_EXPECT_STREQ(Field(info->album).c_str(), "Mp4 Album");
  YC_EXPECT_STREQ(Field(info->genre).c_str(), "Pop");
  YC_EXPECT_EQ(info->year, 2022);
  YC_EXPECT_EQ(info->track, 5);
  YC_EXPECT_EQ(info->duration_ms, 5000);  // mvhd：5000 ÷ 1000
  YC_EXPECT_TRUE(info->cover_size > 0);
  YC_EXPECT_STREQ(Field(info->cover_mime).c_str(), "image/png");
  yc_media_info_free(info);
}

YC_TEST(media, ogg_vorbis_comment_and_last_granule) {
  if (!media_enabled()) return;
  const std::string path = WriteFile("a.ogg", fixture::OggVorbisFile());
  int32_t fmt = 0;
  YC_EXPECT_EQ(yc_media_probe_file(path.c_str(), &fmt), YC_OK);
  YC_EXPECT_EQ(fmt, YC_MEDIA_OGG);
  yc_media_info* info = Read(path);
  if (!info) return;
  YC_EXPECT_STREQ(Field(info->title).c_str(), "Ogg Title");
  YC_EXPECT_STREQ(Field(info->artist).c_str(), "Ogg Artist");
  YC_EXPECT_EQ(info->track, 9);
  YC_EXPECT_EQ(info->sample_rate, 44100);
  YC_EXPECT_EQ(info->channels, 2);
  YC_EXPECT_EQ(info->duration_ms, 2000);  // 末页 granule 88200
  yc_media_info_free(info);
}

YC_TEST(media, opus_tags) {
  if (!media_enabled()) return;
  const std::string path = WriteFile("a.opus", fixture::OpusFile());
  int32_t fmt = 0;
  YC_EXPECT_EQ(yc_media_probe_file(path.c_str(), &fmt), YC_OK);
  YC_EXPECT_EQ(fmt, YC_MEDIA_OPUS);
  yc_media_info* info = Read(path);
  if (!info) return;
  YC_EXPECT_STREQ(Field(info->title).c_str(), "Opus Title");
  YC_EXPECT_STREQ(Field(info->album).c_str(), "Opus Album");
  YC_EXPECT_EQ(info->channels, 2);
  YC_EXPECT_EQ(info->duration_ms, 2000);  // granule 按 48kHz 计
  yc_media_info_free(info);
}

YC_TEST(media, wav_fmt_info_and_duration) {
  if (!media_enabled()) return;
  const std::string path = WriteFile("a.wav", fixture::WavFile());
  int32_t fmt = 0;
  YC_EXPECT_EQ(yc_media_probe_file(path.c_str(), &fmt), YC_OK);
  YC_EXPECT_EQ(fmt, YC_MEDIA_WAV);
  yc_media_info* info = Read(path);
  if (!info) return;
  YC_EXPECT_STREQ(Field(info->title).c_str(), "Wav Title");
  YC_EXPECT_STREQ(Field(info->artist).c_str(), "Wav Artist");
  YC_EXPECT_STREQ(Field(info->album).c_str(), "Wav Album");
  YC_EXPECT_EQ(info->duration_ms, 1000);  // 176400 字节 ÷ 176400 字节/秒
  YC_EXPECT_EQ(info->sample_rate, 44100);
  YC_EXPECT_EQ(info->channels, 2);
  YC_EXPECT_EQ(info->bitrate_kbps, 1411);  // 176400 × 8 ÷ 1000
  yc_media_info_free(info);
}

YC_TEST(media, aac_adts_duration) {
  if (!media_enabled()) return;
  const std::string path = WriteFile("a.aac", fixture::AacFile(10));
  yc_media_info* info = Read(path);
  if (!info) return;
  YC_EXPECT_EQ(info->format, YC_MEDIA_AAC);
  YC_EXPECT_EQ(info->sample_rate, 44100);
  YC_EXPECT_EQ(info->channels, 2);
  // 10 帧 × 1024 采样 ÷ 44100Hz = 232ms
  YC_EXPECT_EQ(info->duration_ms, 232);
  yc_media_info_free(info);
}

YC_TEST(media, unsupported_and_missing_file) {
  if (!media_enabled()) return;
  yc_media_info* info = nullptr;
  YC_EXPECT_EQ(yc_media_read_info("/nonexistent/path/x.mp3", 1, &info), YC_E_NOT_FOUND);
  YC_EXPECT_TRUE(info == nullptr);
  int32_t fmt = 1;
  YC_EXPECT_EQ(yc_media_probe_file("/nonexistent/path/x.mp3", &fmt), YC_E_IO);
  const std::string path = WriteFile("junk.bin", "just some text that is not media at all");
  YC_EXPECT_EQ(yc_media_read_info(path.c_str(), 1, &info), YC_E_UNSUPPORTED);
  YC_EXPECT_TRUE(info == nullptr);
  YC_EXPECT_EQ(yc_media_read_info(nullptr, 1, &info), YC_E_INVALID_ARG);
  YC_EXPECT_EQ(yc_media_read_info(path.c_str(), 1, nullptr), YC_E_INVALID_ARG);
  YC_EXPECT_TRUE(yc_lrc_count(nullptr) == 0);
  yc_media_info_free(nullptr);  // NULL 安全
}

YC_TEST(media, truncated_files_never_crash) {
  if (!media_enabled()) return;
  // 每种夹具按不同长度截断：解析器必须只做边界检查，不越界（ASan 下运行）
  const std::vector<std::pair<std::string, std::string>> files = {
      {"mp3.mp3", fixture::Mp3V23()}, {"v24.mp3", fixture::Mp3V24()},  {"v22.mp3", fixture::Mp3V22()},
      {"flac.flac", fixture::FlacFile()}, {"mp4.m4a", fixture::Mp4File()}, {"ogg.ogg", fixture::OggVorbisFile()},
      {"opus.opus", fixture::OpusFile()}, {"wav.wav", fixture::WavFile()}, {"aac.aac", fixture::AacFile(3)}};
  for (const auto& f : files) {
    for (size_t n : {size_t(0), size_t(1), size_t(3), size_t(4), size_t(9), size_t(10), size_t(11), size_t(27),
                      size_t(40), size_t(64), f.second.size() / 2, f.second.size() - 1}) {
      const std::string path = WriteFile("trunc.bin", f.second.substr(0, n));
      yc_media_info* info = nullptr;
      const int32_t rc = yc_media_read_info(path.c_str(), 1, &info);
      YC_EXPECT_TRUE(rc == YC_OK || rc == YC_E_UNSUPPORTED || rc == YC_E_IO || rc == YC_E_FORMAT);
      if (info) yc_media_info_free(info);
      int32_t fmt = 0;
      yc_media_probe_file(path.c_str(), &fmt);
    }
  }
}

// 畸形长度：ID3v2.3 帧长度超出标签区、FLAC 块长度为 0xFFFFFF、MP4 原子长度越界
YC_TEST(media, malformed_lengths_are_rejected) {
  if (!media_enabled()) return;
  {
    std::string tag = "ID3\x03\x00\x00\x00\x00\x00\x0A";  // 标签 10 字节
    tag += "TIT2\377\377\377\377\0\0\1\3abc";   // 帧长度 4GB
    const std::string path = WriteFile("bad_id3.mp3", tag + fixture::Mp3Audio());
    yc_media_info* info = nullptr;
    YC_EXPECT_EQ(yc_media_read_info(path.c_str(), 1, &info), YC_OK);
    if (info) yc_media_info_free(info);
  }
  {
    const std::string path = WriteFile("bad_flac.flac", "fLaC\x00\xFF\xFF\xFF" + std::string(8, '\0'));
    yc_media_info* info = nullptr;
    YC_EXPECT_EQ(yc_media_read_info(path.c_str(), 1, &info), YC_OK);
    if (info) yc_media_info_free(info);
  }
  {
    std::string mp4 = "\x00\x00\x00\x08ftyp";
    mp4 += "\xFF\xFF\xFF\xFFmoov\x00\x00\x00\x10mvhd";
    const std::string path = WriteFile("bad_mp4.mp4", mp4);
    yc_media_info* info = nullptr;
    YC_EXPECT_EQ(yc_media_read_info(path.c_str(), 1, &info), YC_OK);
    if (info) yc_media_info_free(info);
  }
}

YC_TEST(media, lrc_multi_stamp_offset_bilingual_and_tags) {
  if (!media_enabled()) return;
  const std::string text =
      "[ti:演示歌曲]\n[ar:某歌手]\r\n[al:专辑]\n[offset:+100]\n"
      "[00:01.00][00:05.00]第一句\n[00:01.00]Line one\n[00:03.50]第二句\n"
      "[00:07]第三句\r\n[by:maker]\n[bad line without bracket]\n";
  yc_lrc* lrc = nullptr;
  YC_EXPECT_EQ(yc_lrc_parse(text.c_str(), text.size(), &lrc), YC_OK);
  if (!lrc) return;
  YC_EXPECT_EQ(yc_lrc_count(lrc), 4);  // 多时间戳行计两行
  yc_lrc_line line;
  line.struct_size = sizeof(line);
  YC_EXPECT_EQ(yc_lrc_line_at(lrc, 0, &line), YC_OK);
  YC_EXPECT_EQ(line.time_ms, 900);  // offset +100 表示提前 100ms
  YC_EXPECT_STREQ(line.text, "第一句");
  YC_EXPECT_STREQ(line.translation, "Line one");  // 同一时间戳的下一行作为译文
  YC_EXPECT_EQ(yc_lrc_line_at(lrc, 1, &line), YC_OK);
  YC_EXPECT_STREQ(line.text, "第二句");
  YC_EXPECT_TRUE(line.translation == nullptr);
  YC_EXPECT_EQ(yc_lrc_line_at(lrc, 2, &line), YC_OK);  // 00:05.00 - 100ms
  YC_EXPECT_STREQ(line.text, "第一句");
  YC_EXPECT_EQ(line.time_ms, 4900);
  YC_EXPECT_EQ(yc_lrc_line_at(lrc, 3, &line), YC_OK);
  YC_EXPECT_STREQ(line.text, "第三句");
  YC_EXPECT_EQ(line.time_ms, 6900);
  YC_EXPECT_EQ(yc_lrc_line_at(lrc, 4, &line), YC_E_INVALID_ARG);  // 越界
  YC_EXPECT_EQ(yc_lrc_line_at(lrc, -1, &line), YC_E_INVALID_ARG);
  YC_EXPECT_STREQ(yc_lrc_tag(lrc, "ti"), "演示歌曲");
  YC_EXPECT_STREQ(yc_lrc_tag(lrc, "AR"), "某歌手");  // 不区分大小写
  YC_EXPECT_STREQ(yc_lrc_tag(lrc, "by"), "maker");
  YC_EXPECT_TRUE(yc_lrc_tag(lrc, "nope") == nullptr);
  yc_lrc_free(lrc);
}

YC_TEST(media, lrc_index_at_and_tag) {
  if (!media_enabled()) return;
  const std::string text = "[ti:T]\n[ar:A]\n[00:10.00]x\n[00:20.00]y\n[00:30.00]z\n";
  yc_lrc* lrc = nullptr;
  YC_EXPECT_EQ(yc_lrc_parse(text.c_str(), YC_NUL_TERMINATED, &lrc), YC_OK);
  if (!lrc) return;
  YC_EXPECT_EQ(yc_lrc_index_at(lrc, 0), -1);
  YC_EXPECT_EQ(yc_lrc_index_at(lrc, 9999), -1);
  YC_EXPECT_EQ(yc_lrc_index_at(lrc, 10000), 0);
  yc_lrc_free(lrc);
  YC_EXPECT_EQ(yc_lrc_index_at(nullptr, 0), -1);
  YC_EXPECT_EQ(yc_lrc_parse(text.c_str(), text.size(), nullptr), YC_E_INVALID_ARG);
  yc_lrc* bad = nullptr;
  YC_EXPECT_EQ(yc_lrc_parse("[ti:only a tag]\nno stamps here", YC_NUL_TERMINATED, &bad), YC_E_FORMAT);
  YC_EXPECT_TRUE(bad == nullptr);
  YC_EXPECT_TRUE(yc_lrc_tag(nullptr, "ti") == nullptr);
  yc_lrc_free(nullptr);
}

YC_TEST(media, lrc_index_at_mid) {
  if (!media_enabled()) return;
  const std::string text = "[00:10.00]x\n[00:20.00]y\n[00:30.00]z\n";
  yc_lrc* lrc = nullptr;
  YC_EXPECT_EQ(yc_lrc_parse(text.c_str(), text.size(), &lrc), YC_OK);
  if (!lrc) return;
  YC_EXPECT_EQ(yc_lrc_index_at(lrc, 10000), 0);
  YC_EXPECT_EQ(yc_lrc_index_at(lrc, 19999), 0);
  YC_EXPECT_EQ(yc_lrc_index_at(lrc, 25000), 1);
  YC_EXPECT_EQ(yc_lrc_index_at(lrc, 60000), 2);
  // 第二次调用 yc_lrc_index_at 不改变行数据
  yc_lrc_line line;
  line.struct_size = sizeof(line);
  YC_EXPECT_EQ(yc_lrc_line_at(lrc, 2, &line), YC_OK);
  YC_EXPECT_STREQ(line.text, "z");
  yc_lrc_free(lrc);
}

YC_TEST(media, disabled_build_returns_unsupported) {
  yc_media_info* info = nullptr;
  yc_lrc* lrc = nullptr;
  int32_t fmt = -1;
  const uint8_t flac[] = {'f', 'L', 'a', 'C', 0, 0, 0, 0};
  if (media_enabled()) {
    YC_EXPECT_EQ(yc_media_read_info("/nonexistent/x.mp3", 1, &info), YC_E_NOT_FOUND);
    return;
  }
  YC_EXPECT_EQ(yc_media_probe_file("/nonexistent/x.mp3", &fmt), YC_E_UNSUPPORTED);
  YC_EXPECT_EQ(yc_media_probe_bytes(flac, sizeof(flac), &fmt), YC_E_UNSUPPORTED);
  YC_EXPECT_EQ(fmt, YC_MEDIA_UNKNOWN);
  YC_EXPECT_EQ(yc_media_read_info("/nonexistent/x.mp3", 1, &info), YC_E_UNSUPPORTED);
  YC_EXPECT_TRUE(info == nullptr);
  YC_EXPECT_EQ(yc_lrc_parse("[00:01.00]x", YC_NUL_TERMINATED, &lrc), YC_E_UNSUPPORTED);
  YC_EXPECT_TRUE(lrc == nullptr);
  YC_EXPECT_STREQ(yc_media_format_name(YC_MEDIA_MP3), "unknown");
  YC_EXPECT_EQ(yc_media_is_video(YC_MEDIA_MP4), 0);
  YC_EXPECT_EQ(yc_lrc_count(nullptr), 0);
  YC_EXPECT_EQ(yc_lrc_index_at(nullptr, 0), -1);
  YC_EXPECT_TRUE(yc_lrc_tag(nullptr, "ti") == nullptr);
  yc_lrc_free(nullptr);
  yc_media_info_free(nullptr);
}

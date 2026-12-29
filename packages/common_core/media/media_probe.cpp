// media/media_probe.cpp —— 媒体格式嗅探
#include "media/media.h"

#include <algorithm>
#include <cstring>

#include "base/platform.h"
#include "media/media_internal.h"

namespace common {
namespace media {

const char* FormatName(Format format) {
  switch (format) {
    case Format::kMp3: return "mp3";
    case Format::kFlac: return "flac";
    case Format::kM4a: return "m4a";
    case Format::kWav: return "wav";
    case Format::kOgg: return "ogg";
    case Format::kOpus: return "opus";
    case Format::kAac: return "aac";
    case Format::kMp4: return "mp4";
    case Format::kMkv: return "mkv";
    case Format::kWebm: return "webm";
    case Format::kMov: return "mov";
    case Format::kAvi: return "avi";
    case Format::kUnknown: break;
  }
  return "unknown";
}

bool IsVideo(Format format) {
  return format == Format::kMp4 || format == Format::kMkv || format == Format::kWebm ||
         format == Format::kMov || format == Format::kAvi;
}

namespace {

// 在 [data, data + n) 内查找子串
bool Contains(const uint8_t* data, size_t n, const char* needle) {
  const size_t m = std::strlen(needle);
  if (n < m) return false;
  for (size_t i = 0; i + m <= n; ++i) {
    if (std::memcmp(data + i, needle, m) == 0) return true;
  }
  return false;
}

// MPEG 音频帧同步字：区分 Layer 为 0 的 ADTS AAC 与 MP3
Format SniffMpegAudio(const uint8_t* p) {
  // 同步字之后的 layer 两位为 00 是 ADTS AAC；MPEG 音频的 layer 00 是保留值
  return (p[1] & 0x06) == 0 ? Format::kAac : Format::kMp3;
}

}  // namespace

Format Sniff(const uint8_t* p, size_t n) {
  if (!p || n < 4) return Format::kUnknown;

  if (detail::HasPrefix(p, n, "ID3", 3)) return Format::kMp3;
  if (detail::HasPrefix(p, n, "fLaC", 4)) return Format::kFlac;

  if (detail::HasPrefix(p, n, "OggS", 4)) {
    // 首页的段表之后紧跟识别包：Vorbis 是 "\x01vorbis"，Opus 是 "OpusHead"
    if (n >= 36) {
      const uint8_t* id = p + 28;
      if (detail::HasPrefix(id, n - 28, "\x01vorbis", 7)) return Format::kOgg;
      if (detail::HasPrefix(id, n - 28, "OpusHead", 8)) return Format::kOpus;
    }
    if (Contains(p, n, "OpusHead")) return Format::kOpus;
    if (Contains(p, n, "\x01vorbis")) return Format::kOgg;
    return Format::kOgg;
  }

  if (detail::HasPrefix(p, n, "RIFF", 4) && n >= 12) {
    if (detail::HasTag(p + 8, "WAVE")) return Format::kWav;
    if (detail::HasTag(p + 8, "AVI ")) return Format::kAvi;
  }

  if (n >= 12 && detail::HasTag(p + 4, "ftyp")) {
    const uint8_t* brand = p + 8;
    if (detail::HasTag(brand, "qt  ")) return Format::kMov;
    if (detail::HasTag(brand, "M4A ") || detail::HasTag(brand, "M4B ")) return Format::kM4a;
    // 兼容品牌列表里出现 M4A 也按音频处理
    const size_t box = std::min<size_t>(detail::Be32(p), n);
    if (box > 16 && Contains(p + 16, box - 16, "M4A ")) return Format::kM4a;
    return Format::kMp4;
  }

  if (p[0] == 0x1A && p[1] == 0x45 && p[2] == 0xDF && p[3] == 0xA3) {
    // EBML 头里有 DocType：webm 或 matroska
    return Contains(p, std::min<size_t>(n, 64), "webm") ? Format::kWebm : Format::kMkv;
  }

  if (p[0] == 0xFF && (p[1] & 0xE0) == 0xE0) return SniffMpegAudio(p);

  return Format::kUnknown;
}

Format ProbeFile(const std::string& path) {
  detail::FileReader reader(path);
  if (!reader.ok()) return Format::kUnknown;
  const std::vector<uint8_t> head = reader.Read(0, 64);
  return Sniff(head.data(), head.size());
}

std::string SniffImageMime(const uint8_t* data, size_t size) {
  if (data && size >= 3 && data[0] == 0xFF && data[1] == 0xD8 && data[2] == 0xFF) return "image/jpeg";
  if (data && size >= 8 && detail::HasPrefix(data, size, "\x89PNG\r\n\x1a\n", 8)) return "image/png";
  if (data && size >= 6 && (detail::HasPrefix(data, size, "GIF87a", 6) || detail::HasPrefix(data, size, "GIF89a", 6))) {
    return "image/gif";
  }
  return "image/unknown";
}

}  // namespace media
}  // namespace common

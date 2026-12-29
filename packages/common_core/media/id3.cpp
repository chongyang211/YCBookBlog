// media/id3.cpp —— MP3 / ADTS AAC：ID3v2.2–2.4、ID3v1 标签与时长
//
// 时长：优先用 Xing/Info/VBRI 头的帧数，否则按首个帧头的码率估算（CBR）。
#include <algorithm>
#include <cstring>
#include <string>
#include <vector>

#include "media/media_internal.h"

namespace common {
namespace media {
namespace detail {

namespace {

// 标签区读取上限：超大的封面不会把整个文件读进内存
constexpr int64_t kMaxTagBytes = 64 * 1024 * 1024;
constexpr int64_t kFrameScanBytes = 64 * 1024;

bool Synchsafe(const uint8_t* p, uint32_t* out) {
  uint32_t v = 0;
  for (int i = 0; i < 4; ++i) {
    if (p[i] & 0x80) return false;
    v = (v << 7) | p[i];
  }
  *out = v;
  return true;
}

// 反向 unsynchronisation：0xFF 0x00 → 0xFF
void DeUnsync(std::vector<uint8_t>* b) {
  size_t w = 0;
  for (size_t r = 0; r < b->size(); ++r) {
    (*b)[w++] = (*b)[r];
    if ((*b)[r] == 0xFF && r + 1 < b->size() && (*b)[r + 1] == 0x00) ++r;
  }
  b->resize(w);
}

// 描述字段（按编码找到终止符）的长度
size_t TermLen(const uint8_t* p, size_t n, int enc) {
  if (enc == 1 || enc == 2) {
    for (size_t i = 0; i + 1 < n; i += 2) {
      if (p[i] == 0 && p[i + 1] == 0) return i;
    }
    return n;
  }
  for (size_t i = 0; i < n; ++i) {
    if (p[i] == 0) return i;
  }
  return n;
}

size_t TerminatorSize(int enc) { return (enc == 1 || enc == 2) ? 2 : 1; }

// v2.2 的三字节帧 ID → v2.3 名称
const char* NormalizeFrameId(const char* id) {
  if (std::memcmp(id, "TT2", 3) == 0) return "TIT2";
  if (std::memcmp(id, "TP1", 3) == 0) return "TPE1";
  if (std::memcmp(id, "TP2", 3) == 0) return "TPE2";
  if (std::memcmp(id, "TAL", 3) == 0) return "TALB";
  if (std::memcmp(id, "TCO", 3) == 0) return "TCON";
  if (std::memcmp(id, "TYE", 3) == 0) return "TYER";
  if (std::memcmp(id, "TRK", 3) == 0) return "TRCK";
  if (std::memcmp(id, "TPA", 3) == 0) return "TPOS";
  if (std::memcmp(id, "PIC", 3) == 0) return "APIC";
  if (std::memcmp(id, "ULT", 3) == 0) return "USLT";
  return nullptr;
}

void HandleTextFrame(const char* id, const uint8_t* body, size_t len, MediaInfo* info) {
  if (len < 2) return;
  std::string text = DecodeId3Text(body[0], body + 1, len - 1);
  Trim(&text);
  if (text.empty()) return;
  if (std::memcmp(id, "TIT2", 4) == 0) SetIfNotEmpty(&info->title, text);
  else if (std::memcmp(id, "TPE1", 4) == 0) SetIfNotEmpty(&info->artist, text);
  else if (std::memcmp(id, "TPE2", 4) == 0) SetIfNotEmpty(&info->album_artist, text);
  else if (std::memcmp(id, "TALB", 4) == 0) SetIfNotEmpty(&info->album, text);
  else if (std::memcmp(id, "TCON", 4) == 0) SetIfNotEmpty(&info->genre, NormalizeGenre(text));
  else if (std::memcmp(id, "TYER", 4) == 0 || std::memcmp(id, "TDRC", 4) == 0) info->year = ParseYear(text);
  else if (std::memcmp(id, "TRCK", 4) == 0) info->track = ParseNumber(text);
  else if (std::memcmp(id, "TPOS", 4) == 0) info->disc = ParseNumber(text);
}

// APIC（v2.3/4）：enc mime\0 type desc<term> data
void HandleApic(const uint8_t* body, size_t len, bool v22, bool with_cover, MediaInfo* info) {
  if (len < 4 || !with_cover) return;
  const int enc = body[0];
  size_t p = 1;
  if (v22) {
    // PIC：enc fmt(3) type desc<term>
    const uint8_t* fmt = body + 1;
    info->cover_mime = std::memcmp(fmt, "PNG", 3) == 0 ? "image/png" : "image/jpeg";
    p = 4;  // 图片类型占一字节
  } else {
    size_t e = p;
    while (e < len && body[e] != 0) ++e;
    info->cover_mime = e > p ? std::string(reinterpret_cast<const char*>(body + p), e - p) : "image/jpeg";
    p = e + 1;  // type
  }
  if (p >= len) return;
  ++p;  // 图片类型
  p += TermLen(body + p, len - p, enc) + TerminatorSize(enc);
  if (p >= len) return;
  info->cover.assign(reinterpret_cast<const char*>(body + p), len - p);
}

void HandleUslt(const uint8_t* body, size_t len, MediaInfo* info) {
  if (len < 5) return;
  const int enc = body[0];
  size_t p = 4;  // enc + 语言
  p += TermLen(body + p, len - p, enc) + TerminatorSize(enc);
  if (p >= len) return;
  std::string text = DecodeId3Text(enc, body + p, len - p);
  Trim(&text);
  SetIfNotEmpty(&info->lyrics, text);
}

void HandleFrame(const char* id, int version, const uint8_t* body, size_t len, bool with_cover, MediaInfo* info) {
  const bool v22 = version == 2;
  char name[5] = {0, 0, 0, 0, 0};
  if (v22) {
    const char* n = NormalizeFrameId(id);
    if (!n) return;
    std::memcpy(name, n, 4);
  } else {
    std::memcpy(name, id, 4);
  }
  if (std::memcmp(name, "APIC", 4) == 0) {
    HandleApic(body, len, v22, with_cover, info);
  } else if (std::memcmp(name, "USLT", 4) == 0) {
    HandleUslt(body, len, info);
  } else if (name[0] == 'T') {
    HandleTextFrame(name, body, len, info);
  }
}

void ReadId3v2(FileReader& reader, MediaInfo* out, bool with_cover, int64_t* tag_end) {
  *tag_end = 0;
  const std::vector<uint8_t> h = reader.Read(0, 10);
  if (h.size() < 10 || !HasPrefix(h.data(), h.size(), "ID3", 3) || h[3] == 0xFF || h[4] == 0xFF) return;
  const int version = h[3];
  if (version < 2 || version > 4) return;
  uint32_t size = 0;
  if (!Synchsafe(h.data() + 6, &size)) return;
  const int64_t total = 10 + static_cast<int64_t>(size);
  *tag_end = total;
  const size_t to_read = static_cast<size_t>(std::min<int64_t>(size, kMaxTagBytes));
  std::vector<uint8_t> body = reader.Read(10, to_read);
  if (body.empty()) return;
  const uint8_t flags = h[5];
  if (version == 3 && (flags & 0x80)) DeUnsync(&body);  // v2.3 的 unsync 作用于整个标签

  size_t pos = 0;
  if (version >= 3 && (flags & 0x40)) {
    // 扩展头：v2.3 的长度不含自身 4 字节，v2.4 含
    if (body.size() < 4) return;
    uint32_t ext = 0;
    if (version == 4) {
      if (!Synchsafe(body.data(), &ext)) return;
    } else {
      ext = Be32(body.data()) + 4;
    }
    pos = ext;
    if (pos > body.size()) return;
  }

  const size_t hdr_size = version == 2 ? 6 : 10;
  while (pos + hdr_size <= body.size()) {
    const uint8_t* f = body.data() + pos;
    if (f[0] == 0) break;  // 填充
    char id[5] = {0, 0, 0, 0, 0};
    std::memcpy(id, f, version == 2 ? 3 : 4);
    size_t len = 0;
    uint8_t frame_flags = 0;
    if (version == 2) {
      len = Be24(f + 3);
    } else {
      frame_flags = f[9];
      if (version == 4) {
        uint32_t ss = 0;
        if (!Synchsafe(f + 4, &ss)) return;
        len = ss;
        // 少数写入器在 2.4 里仍用普通 32 位长度
        if (pos + hdr_size + len > body.size()) {
          const uint32_t plain = Be32(f + 4);
          if (plain != ss && pos + hdr_size + plain <= body.size()) len = plain;
        }
      } else {
        len = Be32(f + 4);
      }
    }
    if (pos + hdr_size + len > body.size()) break;
    const uint8_t* data = f + hdr_size;
    size_t data_len = len;
    std::vector<uint8_t> tmp;
    if (version == 4 && (frame_flags & 0x01)) {  // 数据长度指示
      if (data_len < 4) break;
      data += 4;
      data_len -= 4;
    }
    if (version == 4 && (frame_flags & 0x02) && data_len) {  // 帧级 unsync
      tmp.assign(data, data + data_len);
      DeUnsync(&tmp);
      data = tmp.data();
      data_len = tmp.size();
    }
    HandleFrame(id, version, data, data_len, with_cover, out);
    if (len == 0) break;
    pos += hdr_size + len;
  }
}

void ReadId3v1(FileReader& reader, MediaInfo* out) {
  if (reader.size() < 128) return;
  const std::vector<uint8_t> t = reader.Read(reader.size() - 128, 128);
  if (t.size() != 128 || !HasPrefix(t.data(), t.size(), "TAG", 3)) return;
  auto field = [&](size_t off, size_t n) {
    std::string s(reinterpret_cast<const char*>(t.data() + off), n);
    Trim(&s);
    return s;
  };
  SetIfNotEmpty(&out->title, field(3, 30));
  SetIfNotEmpty(&out->artist, field(33, 30));
  SetIfNotEmpty(&out->album, field(63, 30));
  const int32_t year = ParseYear(field(93, 4));
  if (year && !out->year) out->year = year;
  if (!out->track && t[126] != 0 && t[125] == 0) out->track = t[126];
  if (out->genre.empty() && t[127] < 192) out->genre = StandardGenre(t[127]);
}

// ---- MPEG 音频帧头 ----
struct MpegFrame {
  int version = 1;  // 1 / 2 / 25
  int layer = 3;    // 1 / 2 / 3
  int bitrate_kbps = 0;
  int sample_rate = 0;
  int samples_per_frame = 0;
  int frame_bytes = 0;
  bool mono = false;
};

bool ParseMpegHeader(const uint8_t* p, MpegFrame* f) {
  if (p[0] != 0xFF || (p[1] & 0xE0) != 0xE0) return false;
  const int ver = (p[1] >> 3) & 3;
  const int layer = (p[1] >> 1) & 3;
  const int bri = p[2] >> 4;
  const int sri = (p[2] >> 2) & 3;
  if (ver == 1 || layer == 0 || bri == 0 || bri == 15 || sri == 3) return false;
  static const int kBrV1[3][14] = {{32, 64, 96, 128, 160, 192, 224, 256, 288, 320, 352, 384, 416, 448},
                                  {32, 48, 56, 64, 80, 96, 112, 128, 160, 192, 224, 256, 320, 384},
                                  {32, 40, 48, 56, 64, 80, 96, 112, 128, 160, 192, 224, 256, 320}};
  static const int kBrV2[3][14] = {{32, 48, 56, 64, 80, 96, 112, 128, 144, 160, 176, 192, 224, 256},
                                  {8, 16, 24, 32, 40, 48, 56, 64, 80, 96, 112, 128, 144, 160},
                                  {8, 16, 24, 32, 40, 48, 56, 64, 80, 96, 112, 128, 144, 160}};
  static const int kRate[3][3] = {{44100, 48000, 32000}, {22050, 24000, 16000}, {11025, 12000, 8000}};
  f->version = ver == 3 ? 1 : ver == 2 ? 2 : 25;
  f->layer = 4 - layer;
  f->bitrate_kbps = (f->version == 1 ? kBrV1 : kBrV2)[f->layer - 1][bri - 1];
  f->sample_rate = kRate[f->version == 1 ? 0 : f->version == 2 ? 1 : 2][sri];
  f->samples_per_frame = f->layer == 1 ? 384 : (f->layer == 3 && f->version != 1) ? 576 : 1152;
  f->mono = (p[3] >> 6) == 3;
  const int padding = (p[2] >> 1) & 1;
  if (f->layer == 1) {
    f->frame_bytes = (12 * f->bitrate_kbps * 1000 / f->sample_rate + padding) * 4;
  } else {
    f->frame_bytes = f->samples_per_frame / 8 * f->bitrate_kbps * 1000 / f->sample_rate + padding;
  }
  return f->frame_bytes > 4;
}

// 从 start 起扫描首个合法帧（要求其后紧跟的帧头也合法，减少误判）
bool FindFirstFrame(FileReader& reader, int64_t start, int64_t end, int64_t* pos, MpegFrame* f) {
  const int64_t limit = std::min<int64_t>(end, start + kFrameScanBytes + 4);
  if (start >= end) return false;
  const std::vector<uint8_t> buf = reader.Read(start, static_cast<size_t>(limit - start));
  for (size_t i = 0; i + 4 <= buf.size(); ++i) {
    MpegFrame m;
    if (!ParseMpegHeader(buf.data() + i, &m)) continue;
    const size_t next = i + static_cast<size_t>(m.frame_bytes);
    MpegFrame m2;
    if (next + 4 <= buf.size() && !ParseMpegHeader(buf.data() + next, &m2)) continue;
    *pos = start + static_cast<int64_t>(i);
    *f = m;
    return true;
  }
  return false;
}

// 用 Xing / Info / VBRI 头计算时长与平均码率；没有则返回 false
bool ReadVbrHeader(FileReader& reader, int64_t frame_pos, const MpegFrame& f, MediaInfo* out) {
  const int offset = f.version == 1 ? (f.mono ? 17 : 32) : (f.mono ? 9 : 17);
  const std::vector<uint8_t> x = reader.Read(frame_pos + 4 + offset, 24);
  uint32_t frames = 0;
  int64_t bytes = 0;
  if (x.size() >= 8 && (HasPrefix(x.data(), x.size(), "Xing", 4) || HasPrefix(x.data(), x.size(), "Info", 4))) {
    const uint32_t flags = Be32(x.data() + 4);
    size_t p = 8;
    if (flags & 1 && p + 4 <= x.size()) {
      frames = Be32(x.data() + p);
      p += 4;
    }
    if (flags & 2 && p + 4 <= x.size()) bytes = Be32(x.data() + p);
    if (frames == 0) return false;
  } else {
    const std::vector<uint8_t> v = reader.Read(frame_pos + 4 + 32, 26);
    if (v.size() < 26 || !HasPrefix(v.data(), v.size(), "VBRI", 4)) return false;
    frames = Be32(v.data() + 14);
    bytes = Be32(v.data() + 10);
  }
  const int64_t samples = static_cast<int64_t>(frames) * f.samples_per_frame;
  out->duration_ms = samples * 1000 / f.sample_rate;
  if (bytes > 0 && samples > 0) {
    out->bitrate_kbps = static_cast<int32_t>(bytes * 8 * f.sample_rate / (samples * 1000));
  }
  return true;
}

}  // namespace

Status ReadMp3(FileReader& reader, MediaInfo* out, bool with_cover) {
  int64_t tag_end = 0;
  ReadId3v2(reader, out, with_cover, &tag_end);
  ReadId3v1(reader, out);
  // 文件尾部可能有 ID3v1（128 字节）与 APE 标签，不参与帧扫描
  int64_t audio_end = reader.size();
  const std::vector<uint8_t> tail = reader.Read(reader.size() - 128, 128);
  if (tail.size() == 128 && HasPrefix(tail.data(), tail.size(), "TAG", 3)) audio_end -= 128;

  int64_t pos = 0;
  MpegFrame f;
  if (!FindFirstFrame(reader, tag_end, audio_end, &pos, &f)) return Status::Ok();
  out->sample_rate = f.sample_rate;
  out->channels = f.mono ? 1 : 2;
  if (ReadVbrHeader(reader, pos, f, out)) return Status::Ok();
  // CBR：按帧头码率估算
  out->bitrate_kbps = f.bitrate_kbps;
  if (f.bitrate_kbps > 0) {
    const int64_t audio_bytes = audio_end - pos;
    // 毫秒 = 比特数 / kbps
    out->duration_ms = audio_bytes * 8 / f.bitrate_kbps;
  }
  return Status::Ok();
}

Status ReadAac(FileReader& reader, MediaInfo* out) {
  const std::vector<uint8_t> h = reader.Read(0, 9);
  if (h.size() < 9) return Status::Ok();
  // ADTS 固定头：采样率索引 4 位、声道配置 3 位
  static const int kRates[] = {96000, 88200, 64000, 48000, 44100, 32000, 24000, 22050,
                               16000, 12000, 11025, 8000, 7350};
  const int sri = (h[2] >> 2) & 0x0F;
  const int channel_cfg = ((h[2] & 0x01) << 2) | ((h[3] >> 6) & 0x03);
  if (sri < 13) out->sample_rate = kRates[sri];
  if (channel_cfg >= 1 && channel_cfg <= 7) out->channels = channel_cfg;
  // 按前 20 帧的平均长度估算（每帧 1024 采样）
  int64_t pos = 0;
  int64_t total = 0;
  int frames = 0;
  while (frames < 20) {
    const std::vector<uint8_t> fh = reader.Read(pos, 8);
    if (fh.size() < 8) break;
    const int len = ((fh[3] & 0x03) << 11) | (fh[4] << 3) | ((fh[5] >> 5) & 0x07);
    if (fh[0] != 0xFF || (fh[1] & 0xE0) != 0xE0 || (fh[1] & 0x06) != 0 || len < 7) break;
    total += len;
    ++frames;
    pos += len;
  }
  if (frames > 0 && out->sample_rate > 0) {
    const int64_t avg = total / frames;
    const int64_t count = reader.size() / (avg > 0 ? avg : 1);
    out->duration_ms = count * 1024 * 1000 / out->sample_rate;
    if (out->duration_ms > 0) out->bitrate_kbps = static_cast<int32_t>(reader.size() * 8 / out->duration_ms);
  }
  return Status::Ok();
}

}  // namespace detail
}  // namespace media
}  // namespace common

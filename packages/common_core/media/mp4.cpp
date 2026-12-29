// media/mp4.cpp —— MP4 / M4A / MOV：mvhd 时长、ilst 标签（©nam 等，含 covr 封面）
//
// 原子（box）结构：size(4) type(4) [payload]；size==1 时后面跟 64 位长度，size==0 表示到父容器末尾。
#include <algorithm>
#include <cstring>
#include <string>
#include <vector>

#include "media/media_internal.h"

namespace common {
namespace media {
namespace detail {

namespace {

constexpr int kMaxDepth = 8;
constexpr size_t kMaxTagBoxBytes = 64 * 1024 * 1024;

// ilst 条目类型（FourCC，© 为 0xA9）
constexpr uint32_t kNam = 0xA96E616Du;    // ©nam 标题
constexpr uint32_t kArt = 0xA9415254u;    // ©ART 歌手
constexpr uint32_t kAlb = 0xA9616C62u;    // ©alb 专辑
constexpr uint32_t kAArt = 0x61415254u;   // aART 专辑歌手
constexpr uint32_t kGen = 0xA967656Eu;    // ©gen 流派（自定义文本）
constexpr uint32_t kGnre = 0x676E7265u;   // gnre 流派（标准序号）
constexpr uint32_t kDay = 0xA9646179u;    // ©day 发行日期
constexpr uint32_t kLyr = 0xA96C7972u;    // ©lyr 歌词
constexpr uint32_t kTrkn = 0x74726B6Eu;   // trkn 曲目号
constexpr uint32_t kDisk = 0x6469736Bu;   // disc 碟号
constexpr uint32_t kCovr = 0x636F7672u;   // covr 封面
constexpr uint32_t kData = 0x64617461u;   // data

void HandleData(const uint8_t* p, size_t n, uint32_t item, MediaInfo* out, bool with_cover) {
  if (n < 8) return;
  const uint32_t flags = Be32(p) & 0xFFFFFFu;
  const uint8_t* d = p + 8;
  const size_t dn = n - 8;
  if (item == kCovr) {
    if (!with_cover || dn == 0) return;
    out->cover.assign(reinterpret_cast<const char*>(d), dn);
    out->cover_mime = flags == 13 ? "image/jpeg" : flags == 14 ? "image/png" : SniffImageMime(d, dn);
    return;
  }
  if (item == kTrkn || item == kDisk) {
    // 00 00 序号(2) 总数(2) 00 00
    if (dn < 6) return;
    (item == kTrkn ? out->track : out->disc) = Be16(d + 2);
    return;
  }
  if (item == kGnre) {
    if (dn >= 2 && d[1] > 0 && d[1] < 192) out->genre = StandardGenre(d[1] - 1);
    return;
  }
  std::string s(reinterpret_cast<const char*>(d), dn);
  Trim(&s);  // 同时截断到第一个 NUL（多值取第一个）
  if (s.empty()) return;
  if (item == kNam) SetIfNotEmpty(&out->title, s);
  else if (item == kArt) SetIfNotEmpty(&out->artist, s);
  else if (item == kAlb) SetIfNotEmpty(&out->album, s);
  else if (item == kAArt) SetIfNotEmpty(&out->album_artist, s);
  else if (item == kGen) SetIfNotEmpty(&out->genre, s);
  else if (item == kDay) out->year = ParseYear(s);
  else if (item == kLyr) SetIfNotEmpty(&out->lyrics, s);
}

void HandleIlst(const uint8_t* p, size_t n, MediaInfo* out, bool with_cover) {
  size_t pos = 0;
  while (pos + 8 <= n) {
    uint64_t size = Be32(p + pos);
    const uint32_t item = Be32(p + pos + 4);
    size_t hdr = 8;
    if (size == 1) {
      if (pos + 16 > n) break;
      size = Be64(p + pos + 8);
      hdr = 16;
    } else if (size == 0) {
      size = n - pos;
    }
    if (size < hdr || pos + size > n) break;
    // 条目的子原子里找 data
    size_t cp = pos + hdr;
    const size_t end = pos + static_cast<size_t>(size);
    while (cp + 8 <= end) {
      uint64_t cs = Be32(p + cp);
      const uint32_t ct = Be32(p + cp + 4);
      size_t chdr = 8;
      if (cs == 1) {
        if (cp + 16 > end) break;
        cs = Be64(p + cp + 8);
        chdr = 16;
      } else if (cs == 0) {
        cs = end - cp;
      }
      if (cs < chdr || cp + cs > end) break;
      if (ct == kData) HandleData(p + cp + chdr, static_cast<size_t>(cs) - chdr, item, out, with_cover);
      cp += static_cast<size_t>(cs);
    }
    pos = end;
  }
}

void HandleMvhd(const uint8_t* p, size_t n, MediaInfo* out) {
  if (n < 4) return;
  uint64_t scale = 0, duration = 0;
  if (p[0] == 1) {
    if (n < 32) return;
    scale = Be32(p + 20);
    duration = Be64(p + 24);
  } else {
    if (n < 20) return;
    scale = Be32(p + 12);
    duration = Be32(p + 16);
  }
  if (scale > 0 && duration != 0xFFFFFFFFu) {
    out->duration_ms = static_cast<int64_t>(duration * 1000 / scale);
  }
}

// 递归遍历容器原子
void Walk(FileReader& reader, int64_t pos, int64_t end, int depth, MediaInfo* out, bool with_cover) {
  if (depth > kMaxDepth) return;
  while (pos + 8 <= end) {
    const std::vector<uint8_t> h = reader.Read(pos, 16);
    if (h.size() < 8) return;
    uint64_t size = Be32(h.data());
    const uint32_t type = Be32(h.data() + 4);
    size_t hdr = 8;
    if (size == 1) {
      if (h.size() < 16) return;
      size = Be64(h.data() + 8);
      hdr = 16;
    } else if (size == 0) {
      size = static_cast<uint64_t>(end - pos);
    }
    if (size < hdr) return;
    const int64_t box_end = pos + static_cast<int64_t>(std::min<uint64_t>(size, static_cast<uint64_t>(end - pos)));
    const int64_t body = pos + static_cast<int64_t>(hdr);
    const size_t body_len = static_cast<size_t>(box_end - body);
    if (type == 0x6D6F6F76u /* moov */ || type == 0x75647461u /* udta */) {
      Walk(reader, body, box_end, depth + 1, out, with_cover);
    } else if (type == 0x6D657461u /* meta */) {
      // FullBox：版本与标志占 4 字节
      Walk(reader, body + 4, box_end, depth + 1, out, with_cover);
    } else if (type == 0x696C7374u /* ilst */) {
      if (body_len > kMaxTagBoxBytes) return;
      const std::vector<uint8_t> b = reader.Read(body, body_len);
      HandleIlst(b.data(), b.size(), out, with_cover);
    } else if (type == 0x6D766864u /* mvhd */) {
      const std::vector<uint8_t> b = reader.Read(body, std::min<size_t>(body_len, 40));
      HandleMvhd(b.data(), b.size(), out);
    }
    if (box_end <= pos) return;
    pos = box_end;
  }
}

}  // namespace

Status ReadMp4(FileReader& reader, MediaInfo* out, bool with_cover) {
  Walk(reader, 0, reader.size(), 0, out, with_cover);
  if (out->duration_ms > 0) {
    out->bitrate_kbps = static_cast<int32_t>(reader.size() * 8 / out->duration_ms);
  }
  return Status::Ok();
}

}  // namespace detail
}  // namespace media
}  // namespace common

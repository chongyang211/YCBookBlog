// media/wav.cpp —— WAV：fmt（采样率 / 声道 / 码率）、data 时长、LIST/INFO 标签
// 块结构：id(4) size(4 LE，只含数据本身) payload
#include <algorithm>
#include <cstring>
#include <string>
#include <vector>

#include "media/media_internal.h"

namespace common {
namespace media {
namespace detail {

namespace {

// 四个可打印 ASCII 字符：像是一个块标识而不是填充字节
bool LooksLikeId(const uint8_t* p) {
  for (int i = 0; i < 4; ++i) {
    const uint8_t c = p[i];
    if (!(c == ' ' || (c >= '0' && c <= '9') || (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z'))) return false;
  }
  return true;
}

// 块的下一位置：奇数长度按规范补一个字节，个别写入器不补，按实际内容判断
size_t NextChunk(size_t pos, size_t size, const uint8_t* p, size_t n) {  // 用于 LIST/INFO 子块
  size_t next = pos + 8 + size;
  if ((size & 1) && next < n && !LooksLikeId(p + next)) ++next;
  return next;
}

void HandleInfo(const uint8_t* p, size_t n, MediaInfo* out) {
  size_t pos = 0;
  while (pos + 8 <= n) {
    const uint32_t size = Le32(p + pos + 4);
    const uint8_t* d = p + pos + 8;
    if (size > n - pos - 8) break;
    std::string s(reinterpret_cast<const char*>(d), size);
    Trim(&s);
    if (HasTag(p + pos, "INAM")) SetIfNotEmpty(&out->title, s);
    else if (HasTag(p + pos, "IART")) SetIfNotEmpty(&out->artist, s);
    else if (HasTag(p + pos, "IPRD")) SetIfNotEmpty(&out->album, s);
    else if (HasTag(p + pos, "IGNR")) SetIfNotEmpty(&out->genre, s);
    else if (HasTag(p + pos, "ICRD")) out->year = ParseYear(s);
    else if (HasTag(p + pos, "ITRK") || HasTag(p + pos, "ITRN")) out->track = ParseNumber(s);
    pos = NextChunk(pos, size, p, n);
  }
}

}  // namespace

Status ReadWav(FileReader& reader, MediaInfo* out) {
  int64_t pos = 12;
  int64_t data_bytes = -1;
  int64_t byte_rate = 0;
  while (pos + 8 <= reader.size()) {
    const std::vector<uint8_t> h = reader.Read(pos, 8);
    if (h.size() < 8) break;
    uint32_t size = Le32(h.data() + 4);
    const int64_t body = pos + 8;
    if (size == 0xFFFFFFFFu || body + size > reader.size()) size = static_cast<uint32_t>(reader.size() - body);
    if (HasTag(h.data(), "fmt ") && size >= 16) {
      const std::vector<uint8_t> b = reader.Read(body, 16);
      out->channels = Le16(b.data() + 2);
      out->sample_rate = static_cast<int32_t>(Le32(b.data() + 4));
      byte_rate = Le32(b.data() + 8);
      out->bitrate_kbps = static_cast<int32_t>(byte_rate * 8 / 1000);
    } else if (HasTag(h.data(), "data")) {
      data_bytes = size;
    } else if (HasTag(h.data(), "LIST") && size >= 4) {
      const std::vector<uint8_t> b = reader.Read(body, static_cast<size_t>(std::min<size_t>(size, 1024 * 1024)));
      if (b.size() > 4 && HasTag(b.data(), "INFO")) HandleInfo(b.data() + 4, b.size() - 4, out);
    }
    int64_t next = body + size;
    if (size & 1) {
      const std::vector<uint8_t> peek = reader.Read(next, 4);
      if (peek.size() == 4 && !LooksLikeId(peek.data())) ++next;  // 填充字节
    }
    pos = next;
  }
  if (data_bytes >= 0 && byte_rate > 0) out->duration_ms = data_bytes * 1000 / byte_rate;
  return Status::Ok();
}

}  // namespace detail
}  // namespace media
}  // namespace common

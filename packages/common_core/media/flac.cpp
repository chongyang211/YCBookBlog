// media/flac.cpp —— FLAC：STREAMINFO（时长 / 采样率 / 声道）、VORBIS_COMMENT、PICTURE
#include <cctype>
#include <string>
#include <vector>

#include "media/media_internal.h"

namespace common {
namespace media {
namespace detail {

namespace {

void HandleVorbisComment(const uint8_t* p, size_t n, MediaInfo* out) {
  if (n < 4) return;
  const uint32_t vendor_len = Le32(p);
  size_t pos = 4;
  if (vendor_len > n - pos) return;
  pos += vendor_len;
  if (pos + 4 > n) return;
  const uint32_t count = Le32(p + pos);
  pos += 4;
  for (uint32_t i = 0; i < count && pos + 4 <= n; ++i) {
    const uint32_t len = Le32(p + pos);
    pos += 4;
    if (len > n - pos) return;
    std::string entry(reinterpret_cast<const char*>(p + pos), len);
    pos += len;
    const size_t eq = entry.find('=');
    if (eq == std::string::npos) continue;
    std::string key = entry.substr(0, eq);
    for (auto& c : key) c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
    std::string value = entry.substr(eq + 1);
    Trim(&value);
    if (value.empty()) continue;
    if (key == "TITLE") SetIfNotEmpty(&out->title, value);
    else if (key == "ARTIST") SetIfNotEmpty(&out->artist, value);
    else if (key == "ALBUMARTIST" || key == "ALBUM ARTIST" || key == "ALBUM_ARTIST") SetIfNotEmpty(&out->album_artist, value);
    else if (key == "ALBUM") SetIfNotEmpty(&out->album, value);
    else if (key == "GENRE") SetIfNotEmpty(&out->genre, NormalizeGenre(value));
    else if (key == "DATE") out->year = ParseYear(value);
    else if (key == "TRACKNUMBER") out->track = ParseNumber(value);
    else if (key == "DISCNUMBER") out->disc = ParseNumber(value);
    else if (key == "LYRICS" || key == "UNSYNCEDLYRICS" || key == "UNSYNCED LYRICS") SetIfNotEmpty(&out->lyrics, value);
  }
}

void HandlePicture(const uint8_t* p, size_t n, MediaInfo* out) {
  size_t pos = 4;  // 图片类型
  if (n < pos + 4) return;
  const uint32_t mime_len = Be32(p + pos);
  pos += 4;
  if (mime_len > n - pos) return;
  std::string mime(reinterpret_cast<const char*>(p + pos), mime_len);
  pos += mime_len;
  if (n < pos + 4) return;
  const uint32_t desc_len = Be32(p + pos);
  pos += 4;
  if (desc_len > n - pos) return;
  pos += desc_len;
  pos += 16;  // 宽、高、色深、颜色数
  if (n < pos + 4) return;
  const uint32_t data_len = Be32(p + pos);
  pos += 4;
  if (data_len > n - pos) return;
  out->cover.assign(reinterpret_cast<const char*>(p + pos), data_len);
  out->cover_mime = !mime.empty() ? mime : SniffImageMime(p + pos, data_len);
}

}  // namespace

Status ReadFlac(FileReader& reader, MediaInfo* out, bool with_cover) {
  int64_t pos = 4;
  int64_t file_duration_ms = 0;
  for (int blocks = 0; blocks < 256 && pos + 4 <= reader.size(); ++blocks) {
    const std::vector<uint8_t> h = reader.Read(pos, 4);
    if (h.size() < 4) break;
    const bool last = (h[0] & 0x80) != 0;
    const int type = h[0] & 0x7F;
    const uint32_t len = Be24(h.data() + 1);
    pos += 4;
    if (type == 0) {
      const std::vector<uint8_t> b = reader.Read(pos, len);
      if (b.size() >= 18) {
        out->sample_rate = (static_cast<int32_t>(b[10]) << 12) | (static_cast<int32_t>(b[11]) << 4) | (b[12] >> 4);
        out->channels = ((b[12] >> 1) & 0x07) + 1;
        const uint64_t total = (static_cast<uint64_t>(b[13] & 0x0F) << 32) | Be32(b.data() + 14);
        if (out->sample_rate > 0) file_duration_ms = static_cast<int64_t>(total * 1000 / static_cast<uint64_t>(out->sample_rate));
      }
    } else if (type == 4) {
      const std::vector<uint8_t> b = reader.Read(pos, len);
      HandleVorbisComment(b.data(), b.size(), out);
    } else if (type == 6 && with_cover) {
      const std::vector<uint8_t> b = reader.Read(pos, len);
      HandlePicture(b.data(), b.size(), out);
    }
    pos += len;
    if (last) break;
  }
  if (file_duration_ms > 0) {
    out->duration_ms = file_duration_ms;
    out->bitrate_kbps = static_cast<int32_t>(reader.size() * 8 / file_duration_ms);
  }
  return Status::Ok();
}

}  // namespace detail
}  // namespace media
}  // namespace common

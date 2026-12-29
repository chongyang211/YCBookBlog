// media/ogg.cpp —— Ogg Vorbis / Opus：识别头（采样率 / 声道）、Comment 标签、末页 granule 时长
#include <cctype>
#include <cstring>
#include <string>
#include <vector>

#include "media/media_internal.h"

namespace common {
namespace media {
namespace detail {

namespace {

constexpr int64_t kTailBytes = 64 * 1024;  // 末页搜索窗口

struct Page {
  int64_t body = 0;      // 页数据在文件中的偏移
  int64_t next = 0;      // 下一页偏移
  uint8_t nseg = 0;
  uint8_t seg[255];
};

// 解析 pos 处的 Ogg 页；不是合法页返回 false
bool ReadPage(FileReader& reader, int64_t pos, Page* pg) {
  const std::vector<uint8_t> h = reader.Read(pos, 27);
  if (h.size() != 27 || !HasPrefix(h.data(), h.size(), "OggS", 4) || h[4] != 0) return false;
  pg->nseg = h[26];
  const std::vector<uint8_t> table = reader.Read(pos + 27, pg->nseg);
  if (table.size() != pg->nseg) return false;
  size_t body = 0;
  for (int i = 0; i < pg->nseg; ++i) {
    pg->seg[i] = table[i];
    body += table[i];
  }
  pg->body = pos + 27 + pg->nseg;
  pg->next = pg->body + static_cast<int64_t>(body);
  return true;
}

// 页内游标：记录读到了哪一段，便于连续读出同一页上的多个包
struct Cursor {
  Page pg;
  int seg = 0;
};

// 从游标处读出一个完整的数据包（跨页拼接），并把游标推进到下一个包的开头
bool ReadPacket(FileReader& reader, Cursor* c, std::vector<uint8_t>* packet) {
  packet->clear();
  for (int pages = 0; pages < 64; ++pages) {
    int64_t p = c->pg.body;
    for (int i = 0; i < c->seg; ++i) p += c->pg.seg[i];
    for (; c->seg < c->pg.nseg; ++c->seg) {
      const size_t len = c->pg.seg[c->seg];
      const std::vector<uint8_t> part = reader.Read(p, len);
      if (part.size() != len) return false;
      packet->insert(packet->end(), part.begin(), part.end());
      p += static_cast<int64_t>(len);
      if (len < 255) {  // 包结束
        ++c->seg;
        return true;
      }
    }
    // 本页剩余的段都是 255：包延续到下一页
    if (!ReadPage(reader, c->pg.next, &c->pg)) return false;
    c->seg = 0;
  }
  return false;
}

void HandleComment(const uint8_t* p, size_t n, size_t skip, MediaInfo* out) {
  if (n <= skip) return;
  p += skip;
  n -= skip;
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

// 从文件尾部向前找最后一页的 granule 位置
bool FindLastGranule(FileReader& reader, uint64_t* granule) {
  const int64_t size = reader.size();
  const int64_t start = size > kTailBytes ? size - kTailBytes : 0;
  const std::vector<uint8_t> tail = reader.Read(start, static_cast<size_t>(size - start));
  for (size_t i = tail.size(); i >= 27; --i) {
    const uint8_t* p = tail.data() + (i - 27);
    if (!HasPrefix(p, 27, "OggS", 4) || p[4] != 0) continue;
    const uint64_t g = Le64(p + 6);
    if (g == 0xFFFFFFFFFFFFFFFFull) continue;
    *granule = g;
    return true;
  }
  return false;
}

}  // namespace

Status ReadOgg(FileReader& reader, MediaInfo* out) {
  Page pg;
  if (!ReadPage(reader, 0, &pg)) return Status::Ok();
  const std::vector<uint8_t> head = reader.Read(pg.body, 64);
  bool opus = false;
  if (HasPrefix(head.data(), head.size(), "OpusHead", 8)) {
    opus = true;
    if (head.size() >= 11) out->channels = head[9];
  } else if (HasPrefix(head.data(), head.size(), "\x01vorbis", 7)) {
    if (head.size() >= 16) {
      out->channels = head[11];
      out->sample_rate = static_cast<int32_t>(Le32(head.data() + 12));
    }
  } else {
    return Status::Ok();
  }
  if (opus) out->sample_rate = 48000;  // Opus 的 granule 始终按 48kHz 计

  // 第一页起依次是识别包、Comment 包
  Cursor cur{pg, 0};
  std::vector<uint8_t> packet;
  if (ReadPacket(reader, &cur, &packet) && ReadPacket(reader, &cur, &packet)) {
    if (opus && HasPrefix(packet.data(), packet.size(), "OpusTags", 8)) {
      HandleComment(packet.data(), packet.size(), 8, out);
    } else if (!opus && HasPrefix(packet.data(), packet.size(), "\x03vorbis", 7)) {
      HandleComment(packet.data(), packet.size(), 7, out);
    }
  }

  uint64_t granule = 0;
  if (out->sample_rate > 0 && FindLastGranule(reader, &granule)) {
    out->duration_ms = static_cast<int64_t>(granule * 1000 / static_cast<uint64_t>(out->sample_rate));
    if (out->duration_ms > 0) out->bitrate_kbps = static_cast<int32_t>(reader.size() * 8 / out->duration_ms);
  }
  return Status::Ok();
}

}  // namespace detail
}  // namespace media
}  // namespace common

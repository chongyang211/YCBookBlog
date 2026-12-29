// media/media_info.cpp —— 媒体信息读取入口（按格式分派）与流派名称表
#include <string>

#include "base/platform.h"
#include "media/media_internal.h"

namespace common {
namespace media {

Status ReadMediaInfo(const std::string& path, bool with_cover, MediaInfo* out) {
  if (!out) return Status(Errc::kInvalidArg, "media: out is NULL");
  *out = MediaInfo();
  detail::FileReader reader(path);
  if (!reader.ok()) {
    if (!platform::file_exists(path)) return Status(Errc::kNotFound, "media: file not found: " + path);
    return Status(Errc::kIo, "media: cannot open file: " + path);
  }
  const std::vector<uint8_t> head = reader.Read(0, 64);
  const Format format = Sniff(head.data(), head.size());
  out->format = format;
  Status st;
  switch (format) {
    case Format::kMp3: st = detail::ReadMp3(reader, out, with_cover); break;
    case Format::kFlac: st = detail::ReadFlac(reader, out, with_cover); break;
    case Format::kM4a:
    case Format::kMp4:
    case Format::kMov: st = detail::ReadMp4(reader, out, with_cover); break;
    case Format::kOgg:
    case Format::kOpus: st = detail::ReadOgg(reader, out); break;
    case Format::kWav: st = detail::ReadWav(reader, out); break;
    case Format::kAac: st = detail::ReadAac(reader, out); break;
    default:
      // 容器格式存在但没有可解析的标签（mkv / webm / avi），或文件头无法识别
      return format == Format::kUnknown ? Status(Errc::kUnsupported, "media: unrecognized format: " + path)
                                        : Status::Ok();
  }
  if (!st.ok()) return st;
  if (!out->cover.empty() && out->cover_mime.empty()) {
    out->cover_mime = SniffImageMime(reinterpret_cast<const uint8_t*>(out->cover.data()), out->cover.size());
  }
  return Status::Ok();
}

namespace detail {

// ID3v1 标准流派表（序号 0–147），ID3v1 字节与 MP4 gnre 共用
const char* StandardGenre(int index) {
  static const char* const kGenres[] = {
      "Blues", "Classic Rock", "Country", "Dance", "Disco", "Funk", "Grunge", "Hip-Hop", "Jazz", "Metal",
      "New Age", "Oldies", "Other", "Pop", "R&B", "Rap", "Reggae", "Rock", "Techno", "Industrial",
      "Alternative", "Ska", "Death Metal", "Pranks", "Soundtrack", "Euro-Techno", "Ambient", "Trip-Hop", "Vocal", "Jazz+Funk",
      "Fusion", "Trance", "Classical", "Instrumental", "Acid", "House", "Game", "Sound Clip", "Gospel", "Noise",
      "Alternative Rock", "Bass", "Soul", "Punk", "Space", "Meditative", "Instrumental Pop", "Instrumental Rock", "Ethnic", "Gothic",
      "Darkwave", "Techno-Industrial", "Electronic", "Pop-Folk", "Eurodance", "Dream", "Southern Rock", "Comedy", "Cult", "Gangsta",
      "Top 40", "Christian Rap", "Pop/Funk", "Jungle", "Native American", "Cabaret", "New Wave", "Psychedelic", "Rave", "Showtunes",
      "Trailer", "Lo-Fi", "Tribal", "Acid Punk", "Acid Jazz", "Polka", "Retro", "Musical", "Rock & Roll", "Hard Rock",
      "Folk", "Folk-Rock", "National Folk", "Swing", "Fast Fusion", "Bebop", "Latin", "Revival", "Celtic", "Bluegrass",
      "Avantgarde", "Gothic Rock", "Progressive Rock", "Psychedelic Rock", "Symphonic Rock", "Slow Rock", "Big Band", "Chorus", "Easy Listening", "Acoustic",
      "Humour", "Speech", "Chanson", "Opera", "Chamber Music", "Sonata", "Symphony", "Booty Bass", "Primus", "Porn Groove",
      "Satire", "Slow Jam", "Club", "Tango", "Samba", "Folklore", "Ballad", "Power Ballad", "Rhythmic Soul", "Freestyle",
      "Duet", "Punk Rock", "Drum Solo", "A cappella", "Euro-House", "Dance Hall", "Goa", "Drum & Bass", "Club-House", "Hardcore",
      "Terror", "Indie", "BritPop", "Negerpunk", "Polsk Punk", "Beat", "Christian Gangsta Rap", "Heavy Metal", "Black Metal", "Crossover",
      "Contemporary Christian", "Christian Rock", "Merengue", "Salsa", "Trash Metal", "Anime", "Jpop", "Synthpop"};
  if (index < 0 || index >= static_cast<int>(sizeof(kGenres) / sizeof(kGenres[0]))) return "";
  return kGenres[index];
}

std::string NormalizeGenre(const std::string& raw) {
  // "(17)" 或 "(17)Rock"：括号里是 ID3v1 流派序号
  if (raw.size() >= 3 && raw[0] == '(') {
    const size_t close = raw.find(')');
    if (close > 1) {
      const int32_t n = ParseNumber(raw.substr(1, close - 1));
      std::string rest = raw.substr(close + 1);
      Trim(&rest);
      if (!rest.empty()) return rest;
      return StandardGenre(n);
    }
  }
  return raw;
}

}  // namespace detail
}  // namespace media
}  // namespace common

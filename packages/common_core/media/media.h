// ============================================================================
// media/media.h — common::media 媒体格式嗅探、标签读取与 LRC 歌词解析
//
// 功能：
//   1. 按文件头识别媒体格式（比扩展名可靠）；
//   2. 读取标签与时长：ID3v1 / ID3v2.2–2.4（含 APIC 封面、USLT 歌词、UTF-16 文本）、
//      FLAC Vorbis Comment + PICTURE、MP4 ilst（含 covr）、Ogg Vorbis/Opus Comment、
//      WAV LIST/INFO；
//   3. 解析 LRC 歌词（多时间戳、[offset]、同时间戳双语行）。
// 使用场景：播放器扫描曲库时读取标题 / 歌手 / 封面 / 时长；按播放进度定位歌词行
// 约定：
//   - 全部手写解析，不依赖 TagLib 等第三方库；每个解析器对截断、超长字段、
//     畸形长度都做边界检查，解析不出某个字段时该字段留空而不是整体失败；
//   - 只读文件需要的片段（文件头、标签区、Ogg 末页），不会把整个文件读进内存；
//   - 路径参数都是 UTF-8；字符串字段全部是 UTF-8；
//   - 不做音频解码，播放由宿主的平台能力承担。
// 关系：C ABI 层（common_abi）把本头文件的能力包装为 yc_media_* / yc_lrc_*
// ============================================================================
#ifndef COMMON_MEDIA_MEDIA_H_
#define COMMON_MEDIA_MEDIA_H_

#include <cstdint>
#include <map>
#include <string>
#include <string_view>
#include <vector>

#include "base/status.h"

namespace common {
namespace media {

// 媒体格式。数值与 C ABI 的 YC_MEDIA_* 一致，只追加不改值。
enum class Format : int32_t {
  kUnknown = 0,
  kMp3,
  kFlac,
  kM4a,
  kWav,
  kOgg,
  kOpus,
  kAac,
  kMp4,
  kMkv,
  kWebm,
  kMov,
  kAvi,
};

// 格式短名，如 "flac"；未知返回 "unknown"
const char* FormatName(Format format);

// 视频容器（mp4 / mkv / webm / mov / avi）返回 true
bool IsVideo(Format format);

// 按文件头嗅探。data 为空或无法识别返回 kUnknown
Format Sniff(const uint8_t* data, size_t size);

// 读取文件开头嗅探。文件打不开或无法识别返回 kUnknown
Format ProbeFile(const std::string& path);

// 媒体信息。读取成功的字段才有意义；字符串为空表示标签里没有该项。
struct MediaInfo {
  Format format = Format::kUnknown;
  int64_t duration_ms = 0;    // 0 表示无法得出
  int32_t bitrate_kbps = 0;   // 平均码率，0 表示无法得出
  int32_t sample_rate = 0;
  int32_t channels = 0;
  std::string title;
  std::string artist;
  std::string album;
  std::string album_artist;
  std::string genre;
  int32_t year = 0;
  int32_t track = 0;
  int32_t disc = 0;
  std::string cover;      // 图片原始字节
  std::string cover_mime;  // "image/jpeg" / "image/png" / "image/*"，无封面时为空
  std::string lyrics;    // 内嵌歌词（USLT / LYRICS），无则空
};

// 读取媒体文件的标签、时长与音频参数。
//   with_cover=false 时不读封面（扫描曲库时可明显加快）。
// 返回 kNotFound 文件不存在；kIo 读取失败；kUnsupported 格式未识别或不支持解析。
// 标签损坏不影响返回值：能读出的字段照常填充。
Status ReadMediaInfo(const std::string& path, bool with_cover, MediaInfo* out);

// 封面图片 MIME 嗅探：JPEG → "image/jpeg"，PNG → "image/png"，GIF → "image/gif"，
// 其他返回 "image/unknown"
std::string SniffImageMime(const uint8_t* data, size_t size);

// ============================================================================
// LRC 歌词
// ============================================================================
class Lrc {
 public:
  struct Line {
    int64_t time_ms = 0;
    std::string text;         // 本行歌词
    std::string translation;  // 同一时间戳的下一行（双语歌词），没有则空
  };

  // 解析 UTF-8 文本。一行可以有多个时间标签（每个时间标签生成一行）；
  // `[offset:+500]` 表示整体提前 500ms；`[ti:] [ar:] [al:] [by:]` 等记录为标签。
  // 一行有效歌词都没有返回 kFormat。
  static Status Parse(std::string_view text, Lrc* out);

  // 按时间升序排列的歌词行
  const std::vector<Line>& lines() const { return lines_; }
  size_t line_count() const { return lines_.size(); }

  // 当前播放位置对应的行（最后一个 time_ms <= position_ms 的行），没有返回 -1
  int IndexAt(int64_t position_ms) const;

  // 标签值（名称不区分大小写），不存在返回 nullptr
  const std::string* tag(std::string_view name) const;

 private:
  std::vector<Line> lines_;
  std::map<std::string, std::string, std::less<>> tags_;
};

}  // namespace media
}  // namespace common

#endif  // COMMON_MEDIA_MEDIA_H_

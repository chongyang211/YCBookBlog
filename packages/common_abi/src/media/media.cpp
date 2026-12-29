// media.cpp —— 媒体信息与 LRC 歌词（C ABI 薄转换）
//
// 解析在 packages/common_core/media（common::media）；本文件负责：
//   1. yc_media_info 的内存布局：结构体与全部字符串、封面数据放在同一块堆内存里，
//      yc_media_info_free 一次释放；
//   2. Status → 错误码；YC_WITH_MEDIA 关闭时全部返回 YC_E_UNSUPPORTED。
#include <yc/yc_media.h>

#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <new>

#include "../internal/yc_internal.h"
#include "base/platform.h"

#if YC_HAS_MEDIA
#include "media/media.h"
using common::media::Lrc;
using common::media::MediaInfo;
#endif

struct yc_lrc {
#if YC_HAS_MEDIA
  Lrc lrc;
#endif
};

namespace {

using namespace yc;

#if YC_HAS_MEDIA

// 把一块内存按顺序切给各字段
struct Arena {
  char* p;
  explicit Arena(void* base) : p(static_cast<char*>(base)) {}
  void* take(size_t n) {
    void* r = p;
    p += n;
    return r;
  }
};

// 在 arena 里放一份 NUL 结尾的副本；空串返回 NULL
const char* put_string(Arena* a, const std::string& s) {
  if (s.empty()) return nullptr;
  char* dst = static_cast<char*>(a->take(s.size() + 1));
  std::memcpy(dst, s.data(), s.size());
  dst[s.size()] = '\0';
  return dst;
}

#endif

}  // namespace

extern "C" {

YC_API int32_t YC_CALL yc_media_probe_file(const char* path, int32_t* out_format) {
  return guarded("yc_media_probe_file", [&]() -> int32_t {
    if (!out_format) return set_error(YC_E_INVALID_ARG, "yc_media_probe_file: out_format is NULL");
    *out_format = YC_MEDIA_UNKNOWN;
    if (!path) return set_error(YC_E_INVALID_ARG, "yc_media_probe_file: path is NULL");
#if YC_HAS_MEDIA
    const common::media::Format f = common::media::ProbeFile(path);
    if (f == common::media::Format::kUnknown && !common::platform::file_exists(path)) {
      return set_error(YC_E_IO, "yc_media_probe_file: cannot open %s", path);
    }
    *out_format = static_cast<int32_t>(f);
    return YC_OK;
#else
    return set_error(YC_E_UNSUPPORTED, "yc_media_probe_file: media module is disabled");
#endif
  });
}

YC_API int32_t YC_CALL yc_media_probe_bytes(const void* head, size_t size, int32_t* out_format) {
  return guarded("yc_media_probe_bytes", [&]() -> int32_t {
    if (!out_format) return set_error(YC_E_INVALID_ARG, "yc_media_probe_bytes: out_format is NULL");
    *out_format = YC_MEDIA_UNKNOWN;
    (void)head;
    (void)size;
#if YC_HAS_MEDIA
    const auto* p = static_cast<const uint8_t*>(head);
    *out_format = static_cast<int32_t>(common::media::Sniff(p, size));
    return YC_OK;
#else
    return set_error(YC_E_UNSUPPORTED, "yc_media_probe_bytes: media module is disabled");
#endif
  });
}

YC_API const char* YC_CALL yc_media_format_name(int32_t format) {
#if YC_HAS_MEDIA
  return common::media::FormatName(static_cast<common::media::Format>(format));
#else
  (void)format;
  return "unknown";
#endif
}

YC_API int32_t YC_CALL yc_media_is_video(int32_t format) {
#if YC_HAS_MEDIA
  return common::media::IsVideo(static_cast<common::media::Format>(format)) ? 1 : 0;
#else
  (void)format;
  return 0;
#endif
}

YC_API int32_t YC_CALL yc_media_read_info(const char* path, int32_t with_cover, yc_media_info** out) {
  return guarded("yc_media_read_info", [&]() -> int32_t {
    if (!out) return set_error(YC_E_INVALID_ARG, "yc_media_read_info: out is NULL");
    *out = nullptr;
    if (!path) return set_error(YC_E_INVALID_ARG, "yc_media_read_info: path is NULL");
    (void)with_cover;
#if YC_HAS_MEDIA
    MediaInfo info;
    const int32_t rc = from_status(common::media::ReadMediaInfo(path, with_cover != 0, &info), "yc_media_read_info");
    if (rc != YC_OK) return rc;
    const std::string* strings[] = {&info.title,    &info.artist,  &info.album,    &info.album_artist,
                                    &info.genre,    &info.lyrics,  &info.cover_mime};
    size_t total = sizeof(yc_media_info);
    for (const std::string* s : strings) total += s->size() + 1;
    total += info.cover.size();
    auto* info_out = static_cast<yc_media_info*>(std::malloc(total));
    if (!info_out) return set_error(YC_E_NO_MEMORY, "yc_media_read_info: out of memory");
    std::memset(info_out, 0, sizeof(*info_out));
    info_out->struct_size = static_cast<uint32_t>(sizeof(*info_out));
    info_out->format = static_cast<int32_t>(info.format);
    info_out->duration_ms = info.duration_ms;
    info_out->bitrate_kbps = info.bitrate_kbps;
    info_out->sample_rate = info.sample_rate;
    info_out->channels = info.channels;
    info_out->year = info.year;
    info_out->track = info.track;
    info_out->disc = info.disc;
    Arena a(info_out + 1);
    info_out->title = put_string(&a, info.title);
    info_out->artist = put_string(&a, info.artist);
    info_out->album = put_string(&a, info.album);
    info_out->album_artist = put_string(&a, info.album_artist);
    info_out->genre = put_string(&a, info.genre);
    info_out->lyrics = put_string(&a, info.lyrics);
    info_out->cover_mime = put_string(&a, info.cover_mime);
    if (!info.cover.empty()) {
      void* cover = a.take(info.cover.size());
      std::memcpy(cover, info.cover.data(), info.cover.size());
      info_out->cover = cover;
      info_out->cover_size = info.cover.size();
    }
    *out = info_out;
    return YC_OK;
#else
    return set_error(YC_E_UNSUPPORTED, "yc_media_read_info: media module is disabled");
#endif
  });
}

YC_API void YC_CALL yc_media_info_free(yc_media_info* info) {
  std::free(info);  // 字符串与封面都在同一块内存里
}

YC_API int32_t YC_CALL yc_lrc_parse(const char* text, size_t len, yc_lrc** out) {
  return guarded("yc_lrc_parse", [&]() -> int32_t {
    if (!out) return set_error(YC_E_INVALID_ARG, "yc_lrc_parse: out is NULL");
    *out = nullptr;
    (void)text;
    (void)len;
#if YC_HAS_MEDIA
    auto h = std::make_unique<yc_lrc>();
    const int32_t rc = from_status(Lrc::Parse(as_view(text, resolve_len(text, len)), &h->lrc), "yc_lrc_parse");
    if (rc != YC_OK) return rc;
    *out = h.release();
    return YC_OK;
#else
    return set_error(YC_E_UNSUPPORTED, "yc_lrc_parse: media module is disabled");
#endif
  });
}

YC_API int32_t YC_CALL yc_lrc_count(const yc_lrc* lrc) {
  if (!lrc) return 0;
#if YC_HAS_MEDIA
  const size_t n = lrc->lrc.line_count();
  return n > static_cast<size_t>(INT32_MAX) ? INT32_MAX : static_cast<int32_t>(n);
#else
  return 0;
#endif
}

YC_API int32_t YC_CALL yc_lrc_line_at(const yc_lrc* lrc, int32_t index, yc_lrc_line* out) {
  return guarded("yc_lrc_line_at", [&]() -> int32_t {
    if (!lrc || !out) return set_error(YC_E_INVALID_ARG, "yc_lrc_line_at: invalid argument");
    const int32_t count = yc_lrc_count(lrc);
    if (index < 0 || index >= count) return set_error(YC_E_INVALID_ARG, "yc_lrc_line_at: index out of range");
#if YC_HAS_MEDIA
    const Lrc::Line& line = lrc->lrc.lines()[static_cast<size_t>(index)];
    yc_lrc_line v;
    std::memset(&v, 0, sizeof(v));
    v.struct_size = static_cast<uint32_t>(sizeof(v));
    v.time_ms = line.time_ms;
    v.text = line.text.c_str();
    v.translation = line.translation.empty() ? nullptr : line.translation.c_str();
    return write_out(v, out, sizeof(v), "yc_lrc_line_at");
#else
    return set_error(YC_E_UNSUPPORTED, "yc_lrc_line_at: media module is disabled");
#endif
  });
}

YC_API int32_t YC_CALL yc_lrc_index_at(const yc_lrc* lrc, int64_t position_ms) {
  if (!lrc) return -1;
#if YC_HAS_MEDIA
  return lrc->lrc.IndexAt(position_ms);
#else
  (void)position_ms;
  return -1;
#endif
}

YC_API const char* YC_CALL yc_lrc_tag(const yc_lrc* lrc, const char* name) {
  if (!lrc || !name) return nullptr;
#if YC_HAS_MEDIA
  const std::string* v = lrc->lrc.tag(name);
  return v ? v->c_str() : nullptr;
#else
  return nullptr;
#endif
}

YC_API void YC_CALL yc_lrc_free(yc_lrc* lrc) {
  delete lrc;
}

}  // extern "C"

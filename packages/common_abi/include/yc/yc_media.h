/*
 * yc_media.h —— 媒体格式嗅探、标签读取与 LRC 歌词解析
 *
 * 编译开关：YC_WITH_MEDIA（默认开启）。关闭时所有函数仍可链接，
 * 但返回 YC_E_UNSUPPORTED，可先用 yc_has_feature("media") 判断。
 *
 * 解析器全部手写，对截断、超长字段、畸形长度做边界检查：标签损坏不会导致
 * 整体失败，读不出的字段留空。本模块不做音频解码。
 */
#ifndef YC_MEDIA_H
#define YC_MEDIA_H

#include "yc_types.h"

YC_EXTERN_C_BEGIN

/* 媒体格式；数值与 YC_MEDIA_* 一致，只追加 */
enum {
  YC_MEDIA_UNKNOWN = 0, YC_MEDIA_MP3, YC_MEDIA_FLAC, YC_MEDIA_M4A, YC_MEDIA_WAV, YC_MEDIA_OGG,
  YC_MEDIA_OPUS, YC_MEDIA_AAC, YC_MEDIA_MP4, YC_MEDIA_MKV, YC_MEDIA_WEBM, YC_MEDIA_MOV, YC_MEDIA_AVI
};

/* 按文件头嗅探文件格式；打不开返回 YC_E_IO。不认识的格式返回 YC_OK 且 *out_format = YC_MEDIA_UNKNOWN */
YC_API int32_t YC_CALL yc_media_probe_file(const char* path, int32_t* out_format);

/* 按给定的文件头嗅探（建议至少 64 字节） */
YC_API int32_t YC_CALL yc_media_probe_bytes(const void* head, size_t size, int32_t* out_format);

/* 格式短名（静态存储），如 "flac"；不认识的取值返回 "unknown" */
YC_API const char* YC_CALL yc_media_format_name(int32_t format);

/* 视频容器（mp4 / mkv / webm / mov / avi）返回 1，其他返回 0 */
YC_API int32_t YC_CALL yc_media_is_video(int32_t format);

typedef struct yc_media_info {
  uint32_t struct_size;
  int32_t format;
  int64_t duration_ms;      /* 0 表示无法得出 */
  int32_t bitrate_kbps;     /* 平均码率，0 表示无法得出 */
  int32_t sample_rate;
  int32_t channels;
  const char* title;        /* UTF-8；标签里没有的项为 NULL */
  const char* artist;
  const char* album;
  const char* album_artist;
  const char* genre;
  int32_t year;
  int32_t track;
  int32_t disc;
  const void* cover;        /* 图片原始字节；with_cover 为 0 或没有封面时为 NULL */
  size_t cover_size;
  const char* cover_mime;   /* "image/jpeg" / "image/png" / "image/unknown" */
  const char* lyrics;       /* 内嵌歌词（USLT / LYRICS），没有则 NULL */
} yc_media_info;

/*
 * 读取媒体文件的标签、时长与音频参数。
 * 支持的格式：MP3（ID3v1 / ID3v2.2–2.4）、FLAC、M4A / MP4 / MOV、Ogg Vorbis / Opus、WAV、AAC。
 * with_cover 为 0 时不读封面（扫描曲库时可明显加快）。
 * 文件不存在返回 YC_E_NOT_FOUND；读取失败返回 YC_E_IO；文件头无法识别返回 YC_E_UNSUPPORTED。
 * 返回的 info 用 yc_media_info_free 释放，其中的指针在释放前有效。
 */
YC_API int32_t YC_CALL yc_media_read_info(const char* path, int32_t with_cover, yc_media_info** out);

YC_API void YC_CALL yc_media_info_free(yc_media_info* info);

/* ---- LRC 歌词 ---- */

typedef struct yc_lrc yc_lrc;

typedef struct yc_lrc_line {
  uint32_t struct_size;
  int64_t time_ms;
  const char* text;         /* 指向 lrc 内部存储，yc_lrc_free 后失效 */
  const char* translation;  /* 同一时间戳的下一行（双语歌词），没有则 NULL */
} yc_lrc_line;

/*
 * 解析 UTF-8 文本。一行可以有多个时间标签（每个时间标签生成一行）；
 * [offset:+500] 表示整体提前 500 毫秒；[ti:] [ar:] [al:] 等记录为标签。
 * 没有任何带时间戳的行返回 YC_E_FORMAT。
 */
YC_API int32_t YC_CALL yc_lrc_parse(const char* text, size_t len, yc_lrc** out);

YC_API int32_t YC_CALL yc_lrc_count(const yc_lrc* lrc);

/* 按时间升序取出第 index 行（0 起）。越界返回 YC_E_INVALID_ARG。 */
YC_API int32_t YC_CALL yc_lrc_line_at(const yc_lrc* lrc, int32_t index, yc_lrc_line* out);

/* 播放位置对应的行号：最后一个 time_ms <= position_ms 的行，没有返回 -1 */
YC_API int32_t YC_CALL yc_lrc_index_at(const yc_lrc* lrc, int64_t position_ms);

/* 标签值（名称不区分大小写，如 "ti" / "ar" / "al" / "by"），没有返回 NULL */
YC_API const char* YC_CALL yc_lrc_tag(const yc_lrc* lrc, const char* name);

YC_API void YC_CALL yc_lrc_free(yc_lrc* lrc);

YC_EXTERN_C_END

#endif /* YC_MEDIA_H */

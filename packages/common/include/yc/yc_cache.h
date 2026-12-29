/*
 * yc_cache.h —— 内存缓存：LRU 淘汰 + TTL 过期
 *
 * 键为 UTF-8 字符串，值为任意字节。容量按条目数与字节数（键长 + 值长）双重限制，
 * 任一超限即淘汰最久未使用的条目。过期条目在访问时或 purge 时清除。
 * 淘汰回调在锁外调用，回调内可以再操作缓存。
 */
#ifndef YC_CACHE_H
#define YC_CACHE_H

#include "yc_types.h"

YC_EXTERN_C_BEGIN

typedef struct yc_cache yc_cache;

/* TTL 取值 */
#define YC_CACHE_TTL_DEFAULT (-1) /* 使用 default_ttl_ms */
#define YC_CACHE_TTL_NEVER 0      /* 永不过期 */

/* 淘汰原因 */
enum {
  YC_CACHE_EVICT_CAPACITY = 1, /* 超出容量 */
  YC_CACHE_EVICT_EXPIRED = 2,  /* 过期 */
  YC_CACHE_EVICT_REMOVED = 3,  /* erase / clear */
  YC_CACHE_EVICT_REPLACED = 4  /* 被同键 put 覆盖 */
};

typedef struct yc_cache_config {
  uint32_t struct_size;
  uint32_t max_entries;   /* 条目上限，默认 1000；0 不限 */
  uint64_t max_bytes;     /* 字节上限，默认 0 不限 */
  int64_t default_ttl_ms; /* 默认 TTL，默认 0 永不过期 */
} yc_cache_config;

typedef struct yc_cache_stats {
  uint32_t struct_size;
  uint64_t hits;
  uint64_t misses;
  uint64_t evicted; /* 因容量淘汰 */
  uint64_t expired; /* 因过期清除 */
  uint64_t entries; /* 当前条目数 */
  uint64_t bytes;   /* 当前字节数 */
} yc_cache_stats;

typedef void(YC_CALL* yc_cache_evict_fn)(const char* key, const void* data, size_t size,
                                         int32_t reason, void* user);

YC_API void YC_CALL yc_cache_config_init(yc_cache_config* cfg);
YC_API int32_t YC_CALL yc_cache_create(const yc_cache_config* cfg, yc_cache** out);

/* 写入。ttl_ms 取 YC_CACHE_TTL_DEFAULT / YC_CACHE_TTL_NEVER / 正数毫秒。
 * 单条大小超过 max_bytes 返回 YC_E_INVALID_ARG。 */
YC_API int32_t YC_CALL yc_cache_put(yc_cache* c, const char* key, const void* data, size_t size,
                                    int64_t ttl_ms);

/* 读取（拷贝一份，yc_free 释放），命中会刷新 LRU 位置。未命中返回 YC_E_NOT_FOUND。 */
YC_API int32_t YC_CALL yc_cache_get(yc_cache* c, const char* key, void** out_data, size_t* out_size);

/* 是否存在且未过期：返回 1/0，参数非法返回负数。不刷新 LRU 位置。 */
YC_API int32_t YC_CALL yc_cache_contains(yc_cache* c, const char* key);

YC_API int32_t YC_CALL yc_cache_erase(yc_cache* c, const char* key);
YC_API int32_t YC_CALL yc_cache_clear(yc_cache* c);

/* 清除全部过期条目，out_removed 可为 NULL */
YC_API int32_t YC_CALL yc_cache_purge_expired(yc_cache* c, uint64_t* out_removed);

YC_API int32_t YC_CALL yc_cache_get_stats(yc_cache* c, yc_cache_stats* out);

/* 设置淘汰回调（fn 为 NULL 表示取消）。 */
YC_API int32_t YC_CALL yc_cache_set_evict_callback(yc_cache* c, yc_cache_evict_fn fn, void* user);

/* 存盘：写临时文件后原子替换。过期时间按绝对时间保存。 */
YC_API int32_t YC_CALL yc_cache_save(yc_cache* c, const char* path);

/* 读盘并合并到当前缓存（同键覆盖）。已过期条目丢弃。
 * 文件不存在返回 YC_E_NOT_FOUND；文件损坏返回 YC_E_FORMAT 且不改动当前内容。 */
YC_API int32_t YC_CALL yc_cache_load(yc_cache* c, const char* path);

YC_API void YC_CALL yc_cache_destroy(yc_cache* c);

YC_EXTERN_C_END

#endif /* YC_CACHE_H */

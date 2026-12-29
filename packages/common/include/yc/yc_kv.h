/*
 * yc_kv.h —— 持久化键值存储
 *
 * 存储：目录下一个追加日志文件，每条记录带 CRC32 校验；全部数据常驻内存索引。
 * 适合配置、播放记录、曲库索引这类中小规模数据（建议总量在百 MB 以内）。
 *
 * 可靠性：每次写入后 fflush；需要确保落盘时调用 yc_kv_sync。打开时如发现
 * 尾部有半写或损坏的记录，丢弃该部分并自动整理文件，同时记录 WARN 日志。
 * 垃圾数据（被覆盖或删除的记录）超过一定比例时自动整理。
 *
 * 并发：同一进程内同一目录只能打开一次（重复打开返回 YC_E_STATE）；
 * 不保证多个进程同时打开同一目录的安全。
 *
 * 限制：键长 1–1024 字节，值长不超过 64MB。
 */
#ifndef YC_KV_H
#define YC_KV_H

#include "yc_types.h"

YC_EXTERN_C_BEGIN

typedef struct yc_kv yc_kv;

/* 遍历回调：返回 0 继续，非 0 提前停止 */
typedef int32_t(YC_CALL* yc_kv_visit_fn)(const char* key, const void* data, size_t size, void* user);

/* 打开目录（不存在则创建）。 */
YC_API int32_t YC_CALL yc_kv_open(const char* dir, yc_kv** out);

YC_API int32_t YC_CALL yc_kv_put(yc_kv* kv, const char* key, const void* data, size_t size);

/* 读取二进制值（拷贝，yc_free 释放）。不存在返回 YC_E_NOT_FOUND。 */
YC_API int32_t YC_CALL yc_kv_get(yc_kv* kv, const char* key, void** out_data, size_t* out_size);

/* 读取为 NUL 结尾字符串（yc_free 释放） */
YC_API int32_t YC_CALL yc_kv_get_string(yc_kv* kv, const char* key, char** out_text);

/* 删除。不存在返回 YC_E_NOT_FOUND。 */
YC_API int32_t YC_CALL yc_kv_remove(yc_kv* kv, const char* key);

/* 返回 1/0，参数非法返回负数 */
YC_API int32_t YC_CALL yc_kv_contains(yc_kv* kv, const char* key);

/* 条目数，参数非法返回负数 */
YC_API int64_t YC_CALL yc_kv_count(yc_kv* kv);

/* 按键的字节序遍历 prefix 开头的条目（prefix 为 NULL 或空串表示全部）。
 * 遍历的是调用时刻的快照，回调里可以读写本库。提前停止仍返回 YC_OK。 */
YC_API int32_t YC_CALL yc_kv_foreach(yc_kv* kv, const char* prefix, yc_kv_visit_fn fn, void* user);

/* 立即整理文件，只保留有效数据 */
YC_API int32_t YC_CALL yc_kv_compact(yc_kv* kv);

/* 强制落盘（fsync） */
YC_API int32_t YC_CALL yc_kv_sync(yc_kv* kv);

/* 关闭并释放。之后 kv 不可再用。 */
YC_API int32_t YC_CALL yc_kv_close(yc_kv* kv);

YC_EXTERN_C_END

#endif /* YC_KV_H */

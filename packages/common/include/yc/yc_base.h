/*
 * yc_base.h —— 版本、能力查询、错误描述与内存释放
 */
#ifndef YC_BASE_H
#define YC_BASE_H

#include "yc_types.h"
#include "yc_version.h"

YC_EXTERN_C_BEGIN

/* 版本描述，如 "yc_common 1.0.0 (abi 1.0)"。静态存储，永不为 NULL。 */
YC_API const char* YC_CALL yc_version_string(void);

/* 运行期 ABI 版本：(major << 16) | minor */
YC_API uint32_t YC_CALL yc_abi_version(void);

/* 查询当前构建是否启用某能力：返回 1 启用，0 未启用或不认识。
 * 已定义的名称："threads"、"media"、"curl"。 */
YC_API int32_t YC_CALL yc_has_feature(const char* name);

/* 错误码名称与中文描述。静态存储，未知错误码返回 "YC_E_UNKNOWN" / "未知错误"。 */
YC_API const char* YC_CALL yc_error_name(int32_t code);
YC_API const char* YC_CALL yc_error_message(int32_t code);

/* 本线程最近一次失败的详细描述（含上下文，如文件路径）。
 * 只在某个函数刚返回错误后读取才有意义；成功调用不会清空它。永不为 NULL。 */
YC_API const char* YC_CALL yc_last_error_message(void);

/* 由库的分配器分配内存。用于宿主需要把内存交给库接管的场景。 */
YC_API void* YC_CALL yc_alloc(size_t size);

/* 释放库通过 out 参数交出的普通内存（字符串、字节缓冲）。NULL 安全。 */
YC_API void YC_CALL yc_free(void* p);

YC_EXTERN_C_END

#endif /* YC_BASE_H */

/*
 * yc_codec.h —— 文本编解码：base64 / hex / percent，以及 UTF-8 校验
 *
 * 输出由库分配，调用方用 yc_free 释放。为方便当作 C 字符串使用，
 * 所有输出缓冲（包括解码得到的二进制）末尾都额外带一个 NUL，out_len 不含它。
 * 输入长度可传 YC_NUL_TERMINATED。
 */
#ifndef YC_CODEC_H
#define YC_CODEC_H

#include "yc_types.h"

YC_EXTERN_C_BEGIN

/* url_safe=1 使用 "-_" 字母表；pad=1 输出 '=' 填充 */
YC_API int32_t YC_CALL yc_base64_encode(const void* data, size_t len, int32_t url_safe, int32_t pad,
                                        char** out, size_t* out_len);

/* 同时接受标准与 url-safe 字母表，填充可省略，忽略空白字符（便于解析 PEM）。
 * 非法字符或长度返回 YC_E_FORMAT。 */
YC_API int32_t YC_CALL yc_base64_decode(const char* text, size_t len, void** out, size_t* out_len);

YC_API int32_t YC_CALL yc_hex_encode(const void* data, size_t len, int32_t upper, char** out,
                                     size_t* out_len);

/* 大小写均可；奇数长度或非 hex 字符返回 YC_E_FORMAT */
YC_API int32_t YC_CALL yc_hex_decode(const char* text, size_t len, void** out, size_t* out_len);

/* 百分号编码。保留 A-Z a-z 0-9 - . _ ~，其余字节编码为 %XX（大写）。
 * form=1 时按 application/x-www-form-urlencoded：空格编码为 '+'。 */
YC_API int32_t YC_CALL yc_percent_encode(const char* text, size_t len, int32_t form, char** out,
                                         size_t* out_len);

/* form=1 时 '+' 解码为空格。非法 %XX 返回 YC_E_FORMAT。 */
YC_API int32_t YC_CALL yc_percent_decode(const char* text, size_t len, int32_t form, char** out,
                                         size_t* out_len);

/* 严格 UTF-8 校验（拒绝过长编码、代理区、超出 U+10FFFF）。
 * 合法返回 YC_OK；非法返回 YC_E_FORMAT，out_error_offset（可为 NULL）给出首个非法字节偏移。 */
YC_API int32_t YC_CALL yc_utf8_validate(const char* text, size_t len, size_t* out_error_offset);

YC_EXTERN_C_END

#endif /* YC_CODEC_H */

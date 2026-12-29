/*
 * yc_hash.h —— 摘要算法：CRC32 / MD5 / SHA-1 / SHA-256
 *
 * CRC32 为 IEEE 802.3 多项式，结果按大端序输出 4 字节（与常见十六进制写法一致，
 * 例如 "123456789" → cbf43926）。
 * MD5 与 SHA-1 仅用于校验与兼容场景，不要用于安全用途。
 */
#ifndef YC_HASH_H
#define YC_HASH_H

#include "yc_types.h"

YC_EXTERN_C_BEGIN

enum {
  YC_HASH_CRC32 = 1,  /* 4 字节 */
  YC_HASH_MD5 = 2,    /* 16 字节 */
  YC_HASH_SHA1 = 3,   /* 20 字节 */
  YC_HASH_SHA256 = 4  /* 32 字节 */
};

/* 摘要长度上限，可用于栈上缓冲 */
#define YC_HASH_MAX_DIGEST 64

/* 返回算法的摘要字节数；不认识的算法返回 YC_E_UNSUPPORTED */
YC_API int32_t YC_CALL yc_hash_digest_size(int32_t algo);

/* 一次性计算。out_cap 不足时返回 YC_E_BUFFER_TOO_SMALL，out_len 给出所需长度。
 * len 可传 YC_NUL_TERMINATED。 */
YC_API int32_t YC_CALL yc_hash(int32_t algo, const void* data, size_t len, uint8_t* out,
                               size_t out_cap, size_t* out_len);

/* 流式计算。同一个 hasher 不要在多个线程上同时使用。 */
typedef struct yc_hasher yc_hasher;

YC_API int32_t YC_CALL yc_hasher_create(int32_t algo, yc_hasher** out);
YC_API int32_t YC_CALL yc_hasher_update(yc_hasher* h, const void* data, size_t len);
/* 输出摘要；之后再 update 前需要 reset */
YC_API int32_t YC_CALL yc_hasher_final(yc_hasher* h, uint8_t* out, size_t out_cap, size_t* out_len);
YC_API int32_t YC_CALL yc_hasher_reset(yc_hasher* h);
YC_API void YC_CALL yc_hasher_destroy(yc_hasher* h);

YC_EXTERN_C_END

#endif /* YC_HASH_H */

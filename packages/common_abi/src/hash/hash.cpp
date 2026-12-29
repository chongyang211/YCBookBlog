// hash.cpp —— CRC32 / MD5 / SHA-1 / SHA-256（C ABI 薄转换）
//
// 算法在 packages/common_core/digest（common::digest，纯 C++ 无外部依赖）；
// YC_HASH_* 与 digest::Algorithm 数值一一对应。
#include <yc/yc_hash.h>

#include "../internal/yc_internal.h"
#include "digest/digest.h"

namespace digest = common::digest;

struct yc_hasher {
  explicit yc_hasher(digest::Algorithm a) : h(a) {}
  digest::Hasher h;
};

namespace {

using namespace yc;

int32_t finish_into(digest::Hasher& hs, uint8_t* out, size_t out_cap, size_t* out_len, const char* where) {
  const size_t need = hs.digest_size();
  if (out_len) *out_len = need;
  if (!out || out_cap < need) return set_error(YC_E_BUFFER_TOO_SMALL, "%s: need %zu bytes", where, need);
  hs.Final(out);
  return YC_OK;
}

}  // namespace

extern "C" {

YC_API int32_t YC_CALL yc_hash_digest_size(int32_t algo) {
  if (!digest::IsKnown(algo)) return set_error(YC_E_UNSUPPORTED, "yc_hash_digest_size: unknown algorithm %d", algo);
  return static_cast<int32_t>(digest::DigestSize(static_cast<digest::Algorithm>(algo)));
}

YC_API int32_t YC_CALL yc_hash(int32_t algo, const void* data, size_t len, uint8_t* out, size_t out_cap,
                               size_t* out_len) {
  if (!digest::IsKnown(algo)) return set_error(YC_E_UNSUPPORTED, "yc_hash: unknown algorithm %d", algo);
  len = resolve_len(static_cast<const char*>(data), len);
  if (!data && len) return set_error(YC_E_INVALID_ARG, "yc_hash: data is NULL");
  digest::Hasher h(static_cast<digest::Algorithm>(algo));
  h.Update(data, len);
  return finish_into(h, out, out_cap, out_len, "yc_hash");
}

YC_API int32_t YC_CALL yc_hasher_create(int32_t algo, yc_hasher** out) {
  return guarded("yc_hasher_create", [&]() -> int32_t {
    if (!out) return set_error(YC_E_INVALID_ARG, "yc_hasher_create: out is NULL");
    *out = nullptr;
    if (!digest::IsKnown(algo)) return set_error(YC_E_UNSUPPORTED, "yc_hasher_create: unknown algorithm %d", algo);
    *out = new yc_hasher(static_cast<digest::Algorithm>(algo));
    return YC_OK;
  });
}

YC_API int32_t YC_CALL yc_hasher_update(yc_hasher* h, const void* data, size_t len) {
  if (!h || (!data && len)) return set_error(YC_E_INVALID_ARG, "yc_hasher_update: invalid argument");
  h->h.Update(data, len);
  return YC_OK;
}

YC_API int32_t YC_CALL yc_hasher_final(yc_hasher* h, uint8_t* out, size_t out_cap, size_t* out_len) {
  if (!h) return set_error(YC_E_INVALID_ARG, "yc_hasher_final: hasher is NULL");
  return finish_into(h->h, out, out_cap, out_len, "yc_hasher_final");
}

YC_API int32_t YC_CALL yc_hasher_reset(yc_hasher* h) {
  if (!h) return set_error(YC_E_INVALID_ARG, "yc_hasher_reset: hasher is NULL");
  h->h.Reset();
  return YC_OK;
}

YC_API void YC_CALL yc_hasher_destroy(yc_hasher* h) { delete h; }

}  // extern "C"

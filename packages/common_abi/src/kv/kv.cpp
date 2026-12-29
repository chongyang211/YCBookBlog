// kv.cpp —— 持久化键值存储（C ABI 薄转换）
//
// 实现在 packages/common_core/kv/kv_store（common::KvStore）：追加日志文件
// <dir>/yc_kv.log（格式不变）、打开重放与尾部截断、自动整理、同目录重复打开检测
// 都在那里。本文件负责 C 字符串入参校验、Status → 错误码（详情补 "yc_kv_*: " 前缀）
// 与输出拷贝。
#include <yc/yc_kv.h>

#include <memory>
#include <string>

#include "../internal/yc_internal.h"
#include "kv/kv_store.h"

using common::KvStore;

struct yc_kv {
  std::unique_ptr<KvStore> kv;
};

namespace {

using namespace yc;

KvStore* get(yc_kv* kv) { return kv ? kv->kv.get() : nullptr; }

}  // namespace

extern "C" {

YC_API int32_t YC_CALL yc_kv_open(const char* dir, yc_kv** out) {
  return guarded("yc_kv_open", [&]() -> int32_t {
    if (!out || !dir || !*dir) return set_error(YC_E_INVALID_ARG, "yc_kv_open: invalid argument");
    *out = nullptr;
    auto h = std::make_unique<yc_kv>();
    const int32_t rc = from_status(KvStore::Open(dir, &h->kv), "yc_kv_open");
    if (rc != YC_OK) return rc;
    *out = h.release();
    return YC_OK;
  });
}

YC_API int32_t YC_CALL yc_kv_put(yc_kv* kv, const char* key, const void* data, size_t size) {
  return guarded("yc_kv_put", [&]() -> int32_t {
    KvStore* s = get(kv);
    if (!s) return set_error(YC_E_INVALID_ARG, "yc_kv_put: kv is NULL");
    if (!key) return set_error(YC_E_INVALID_ARG, "yc_kv_put: key is NULL");
    if (!data && size) return set_error(YC_E_INVALID_ARG, "yc_kv_put: data is NULL");
    return from_status(s->Put(key, as_view(data, size)), "yc_kv_put");
  });
}

YC_API int32_t YC_CALL yc_kv_get(yc_kv* kv, const char* key, void** out_data, size_t* out_size) {
  return guarded("yc_kv_get", [&]() -> int32_t {
    KvStore* s = get(kv);
    if (!s || !out_data) return set_error(YC_E_INVALID_ARG, "yc_kv_get: invalid argument");
    *out_data = nullptr;
    if (out_size) *out_size = 0;
    if (!key) return set_error(YC_E_INVALID_ARG, "yc_kv_get: key is NULL");
    std::string v;
    const int32_t rc = from_status(s->Get(key, &v), "yc_kv_get");
    if (rc != YC_OK) return rc;
    return dup_out(v.data(), v.size(), out_data, out_size);
  });
}

YC_API int32_t YC_CALL yc_kv_get_string(yc_kv* kv, const char* key, char** out_text) {
  if (!out_text) return set_error(YC_E_INVALID_ARG, "yc_kv_get_string: out is NULL");
  void* p = nullptr;
  const int32_t rc = yc_kv_get(kv, key, &p, nullptr);
  *out_text = static_cast<char*>(p);  // dup_out 已补 NUL
  return rc;
}

YC_API int32_t YC_CALL yc_kv_remove(yc_kv* kv, const char* key) {
  return guarded("yc_kv_remove", [&]() -> int32_t {
    KvStore* s = get(kv);
    if (!s) return set_error(YC_E_INVALID_ARG, "yc_kv_remove: kv is NULL");
    if (!key) return set_error(YC_E_INVALID_ARG, "yc_kv_remove: key is NULL");
    return from_status(s->Remove(key), "yc_kv_remove");
  });
}

YC_API int32_t YC_CALL yc_kv_contains(yc_kv* kv, const char* key) {
  KvStore* s = get(kv);
  if (!s || !key) return set_error(YC_E_INVALID_ARG, "yc_kv_contains: invalid argument");
  return guarded("yc_kv_contains", [&]() -> int32_t { return s->Contains(key) ? 1 : 0; });
}

YC_API int64_t YC_CALL yc_kv_count(yc_kv* kv) {
  KvStore* s = get(kv);
  if (!s) return set_error(YC_E_INVALID_ARG, "yc_kv_count: kv is NULL");
  return s->Count();
}

YC_API int32_t YC_CALL yc_kv_foreach(yc_kv* kv, const char* prefix, yc_kv_visit_fn fn, void* user) {
  return guarded("yc_kv_foreach", [&]() -> int32_t {
    KvStore* s = get(kv);
    if (!s || !fn) return set_error(YC_E_INVALID_ARG, "yc_kv_foreach: invalid argument");
    s->ForEach(prefix ? prefix : "", [fn, user](const std::string& k, const std::string& v) {
      return fn(k.c_str(), v.data(), v.size(), user) == 0;  // 回调返回非 0 表示停止
    });
    return YC_OK;
  });
}

YC_API int32_t YC_CALL yc_kv_compact(yc_kv* kv) {
  return guarded("yc_kv_compact", [&]() -> int32_t {
    KvStore* s = get(kv);
    if (!s) return set_error(YC_E_INVALID_ARG, "yc_kv_compact: kv is NULL");
    return from_status(s->Compact(), "yc_kv_compact");
  });
}

YC_API int32_t YC_CALL yc_kv_sync(yc_kv* kv) {
  return guarded("yc_kv_sync", [&]() -> int32_t {
    KvStore* s = get(kv);
    if (!s) return set_error(YC_E_INVALID_ARG, "yc_kv_sync: kv is NULL");
    return from_status(s->Sync(), "yc_kv_sync");
  });
}

YC_API int32_t YC_CALL yc_kv_close(yc_kv* kv) {
  if (!get(kv)) return set_error(YC_E_INVALID_ARG, "yc_kv_close: kv is NULL");
  return guarded("yc_kv_close", [&]() -> int32_t {
    std::unique_ptr<yc_kv> h(kv);
    return from_status(h->kv->Close(), "yc_kv_close");
  });
}

}  // extern "C"

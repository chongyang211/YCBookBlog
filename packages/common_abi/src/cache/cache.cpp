// cache.cpp —— LRU + TTL 内存缓存（C ABI 薄转换）
//
// 实现在 packages/common_core/cache/byte_cache（common::ByteCache）：LRU 链表、
// TTL、容量淘汰、锁外淘汰回调、带 CRC32 的存盘格式都在那里（格式不变）。
// YC_CACHE_EVICT_* 与 ByteCache::EvictReason 数值一一对应。
#include <yc/yc_cache.h>

#include <memory>
#include <string>

#include "../internal/yc_internal.h"
#include "cache/byte_cache.h"

using common::ByteCache;

struct yc_cache {
  std::unique_ptr<ByteCache> c;
};

namespace {

using namespace yc;

ByteCache* get(yc_cache* c) { return c ? c->c.get() : nullptr; }

}  // namespace

extern "C" {

YC_API void YC_CALL yc_cache_config_init(yc_cache_config* cfg) {
  if (!cfg) return;
  std::memset(cfg, 0, sizeof(*cfg));
  cfg->struct_size = sizeof(*cfg);
  cfg->max_entries = 1000;
  cfg->max_bytes = 0;
  cfg->default_ttl_ms = 0;
}

YC_API int32_t YC_CALL yc_cache_create(const yc_cache_config* in, yc_cache** out) {
  return guarded("yc_cache_create", [&]() -> int32_t {
    if (!out) return set_error(YC_E_INVALID_ARG, "yc_cache_create: out is NULL");
    *out = nullptr;
    yc_cache_config cfg;
    yc_cache_config_init(&cfg);
    const int32_t rc = read_config(in, &cfg, sizeof(yc_cache_config), "yc_cache_create");
    if (rc != YC_OK) return rc;
    ByteCache::Options opt;
    opt.max_entries = cfg.max_entries;
    opt.max_bytes = cfg.max_bytes;
    opt.default_ttl_ms = cfg.default_ttl_ms;
    auto h = std::make_unique<yc_cache>();
    const int32_t st = from_status(ByteCache::Create(opt, &h->c), "yc_cache_create");
    if (st != YC_OK) return st;
    *out = h.release();
    return YC_OK;
  });
}

YC_API int32_t YC_CALL yc_cache_put(yc_cache* c, const char* key, const void* data, size_t size, int64_t ttl_ms) {
  return guarded("yc_cache_put", [&]() -> int32_t {
    ByteCache* bc = get(c);
    if (!bc || !key || (!data && size)) return set_error(YC_E_INVALID_ARG, "yc_cache_put: invalid argument");
    return from_status(bc->Put(key, as_view(data, size), ttl_ms), "yc_cache_put");
  });
}

YC_API int32_t YC_CALL yc_cache_get(yc_cache* c, const char* key, void** out_data, size_t* out_size) {
  return guarded("yc_cache_get", [&]() -> int32_t {
    ByteCache* bc = get(c);
    if (!bc || !key || !out_data) return set_error(YC_E_INVALID_ARG, "yc_cache_get: invalid argument");
    *out_data = nullptr;
    if (out_size) *out_size = 0;
    std::string v;
    const common::Status st = bc->Get(key, &v);
    if (st.code() == common::Errc::kNotFound) return YC_E_NOT_FOUND;  // 未命中是常态，不写错误详情
    const int32_t rc = from_status(st, "yc_cache_get");
    if (rc != YC_OK) return rc;
    return dup_out(v.data(), v.size(), out_data, out_size);
  });
}

YC_API int32_t YC_CALL yc_cache_contains(yc_cache* c, const char* key) {
  return guarded("yc_cache_contains", [&]() -> int32_t {
    ByteCache* bc = get(c);
    if (!bc || !key) return set_error(YC_E_INVALID_ARG, "yc_cache_contains: invalid argument");
    return bc->Contains(key) ? 1 : 0;
  });
}

YC_API int32_t YC_CALL yc_cache_erase(yc_cache* c, const char* key) {
  return guarded("yc_cache_erase", [&]() -> int32_t {
    ByteCache* bc = get(c);
    if (!bc || !key) return set_error(YC_E_INVALID_ARG, "yc_cache_erase: invalid argument");
    return from_status(bc->Erase(key), "yc_cache_erase");
  });
}

YC_API int32_t YC_CALL yc_cache_clear(yc_cache* c) {
  return guarded("yc_cache_clear", [&]() -> int32_t {
    ByteCache* bc = get(c);
    if (!bc) return set_error(YC_E_INVALID_ARG, "yc_cache_clear: cache is NULL");
    bc->Clear();
    return YC_OK;
  });
}

YC_API int32_t YC_CALL yc_cache_purge_expired(yc_cache* c, uint64_t* out_removed) {
  return guarded("yc_cache_purge_expired", [&]() -> int32_t {
    ByteCache* bc = get(c);
    if (!bc) return set_error(YC_E_INVALID_ARG, "yc_cache_purge_expired: cache is NULL");
    const uint64_t n = bc->PurgeExpired();
    if (out_removed) *out_removed = n;
    return YC_OK;
  });
}

YC_API int32_t YC_CALL yc_cache_get_stats(yc_cache* c, yc_cache_stats* out) {
  return guarded("yc_cache_get_stats", [&]() -> int32_t {
    ByteCache* bc = get(c);
    if (!bc) return set_error(YC_E_INVALID_ARG, "yc_cache_get_stats: cache is NULL");
    const ByteCache::Stats s = bc->GetStats();
    yc_cache_stats st{};
    st.hits = s.hits;
    st.misses = s.misses;
    st.evicted = s.evicted;
    st.expired = s.expired;
    st.entries = s.entries;
    st.bytes = s.bytes;
    return write_out(st, out, sizeof(yc_cache_stats), "yc_cache_get_stats");
  });
}

YC_API int32_t YC_CALL yc_cache_set_evict_callback(yc_cache* c, yc_cache_evict_fn fn, void* user) {
  return guarded("yc_cache_set_evict_callback", [&]() -> int32_t {
    ByteCache* bc = get(c);
    if (!bc) return set_error(YC_E_INVALID_ARG, "yc_cache_set_evict_callback: cache is NULL");
    if (!fn) {
      bc->SetEvictCallback(nullptr);
      return YC_OK;
    }
    bc->SetEvictCallback([fn, user](const std::string& k, const std::string& v, ByteCache::EvictReason r) {
      fn(k.c_str(), v.data(), v.size(), static_cast<int32_t>(r), user);
    });
    return YC_OK;
  });
}

YC_API int32_t YC_CALL yc_cache_save(yc_cache* c, const char* path) {
  return guarded("yc_cache_save", [&]() -> int32_t {
    ByteCache* bc = get(c);
    if (!bc || !path || !*path) return set_error(YC_E_INVALID_ARG, "yc_cache_save: invalid argument");
    return from_status(bc->Save(path), "yc_cache_save");
  });
}

YC_API int32_t YC_CALL yc_cache_load(yc_cache* c, const char* path) {
  return guarded("yc_cache_load", [&]() -> int32_t {
    ByteCache* bc = get(c);
    if (!bc || !path || !*path) return set_error(YC_E_INVALID_ARG, "yc_cache_load: invalid argument");
    return from_status(bc->Load(path), "yc_cache_load");
  });
}

YC_API void YC_CALL yc_cache_destroy(yc_cache* c) { delete c; }

}  // extern "C"

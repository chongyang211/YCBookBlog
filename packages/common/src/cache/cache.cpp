// cache.cpp —— LRU + TTL 内存缓存
//
// 结构：双向链表（表头 = 最近使用）+ 哈希表 key → 链表迭代器。
// 淘汰回调收集到 pending 列表，在释放锁之后统一调用，回调内可重入缓存。
//
// 存盘格式（小端）：
//   magic "YCC1" | u32 count | 每条 [u32 klen][u64 vlen][i64 expire_unix_ms][key][value] | u32 crc32(之前全部字节)
//   expire_unix_ms = 0 表示永不过期。
#include <yc/yc_cache.h>
#include <yc/yc_hash.h>

#include <list>
#include <mutex>
#include <string>
#include <unordered_map>
#include <vector>

#include "../internal/platform.h"
#include "../internal/yc_internal.h"

namespace {

using namespace yc;

struct Entry {
  std::string key;
  std::string value;
  int64_t expire_steady = 0;  // 0 = 永不过期
};

struct Evicted {
  std::string key;
  std::string value;
  int32_t reason;
};

struct Impl {
  std::mutex mu;
  yc_cache_config cfg{};
  std::list<Entry> lru;
  std::unordered_map<std::string, std::list<Entry>::iterator> index;
  uint64_t bytes = 0;
  uint64_t hits = 0, misses = 0, evicted = 0, expired = 0;
  yc_cache_evict_fn evict_fn = nullptr;
  void* evict_user = nullptr;

  static uint64_t cost(const Entry& e) { return e.key.size() + e.value.size(); }

  bool is_expired(const Entry& e, int64_t now) const { return e.expire_steady != 0 && e.expire_steady <= now; }

  void erase_it(std::list<Entry>::iterator it, int32_t reason, std::vector<Evicted>* pending) {
    bytes -= cost(*it);
    index.erase(it->key);
    if (pending && evict_fn) pending->push_back(Evicted{std::move(it->key), std::move(it->value), reason});
    lru.erase(it);
  }

  void enforce_capacity(std::vector<Evicted>* pending) {
    while (!lru.empty() && ((cfg.max_entries > 0 && lru.size() > cfg.max_entries) ||
                            (cfg.max_bytes > 0 && bytes > cfg.max_bytes))) {
      ++evicted;
      erase_it(std::prev(lru.end()), YC_CACHE_EVICT_CAPACITY, pending);
    }
  }

  int64_t resolve_ttl(int64_t ttl_ms) const { return ttl_ms == YC_CACHE_TTL_DEFAULT ? cfg.default_ttl_ms : ttl_ms; }

  void put_locked(std::string key, std::string value, int64_t expire_steady, std::vector<Evicted>* pending) {
    auto found = index.find(key);
    if (found != index.end()) erase_it(found->second, YC_CACHE_EVICT_REPLACED, pending);
    Entry e{std::move(key), std::move(value), expire_steady};
    bytes += cost(e);
    lru.push_front(std::move(e));
    index.emplace(lru.front().key, lru.begin());
    enforce_capacity(pending);
  }

  void notify(std::vector<Evicted>& pending) {
    yc_cache_evict_fn fn;
    void* user;
    {
      std::lock_guard<std::mutex> g(mu);
      fn = evict_fn;
      user = evict_user;
    }
    if (!fn) return;
    for (const Evicted& e : pending) {
      call_host("cache evict callback", [&] { fn(e.key.c_str(), e.value.data(), e.value.size(), e.reason, user); });
    }
  }
};

Impl* get(yc_cache* c) { return reinterpret_cast<Impl*>(c); }

void put_u32(std::string& s, uint32_t v) {
  for (int i = 0; i < 4; ++i) s += static_cast<char>((v >> (8 * i)) & 0xFF);
}
void put_u64(std::string& s, uint64_t v) {
  for (int i = 0; i < 8; ++i) s += static_cast<char>((v >> (8 * i)) & 0xFF);
}
bool get_u32(const std::string& s, size_t& off, uint32_t* v) {
  if (off > s.size() || s.size() - off < 4) return false;
  *v = 0;
  for (int i = 0; i < 4; ++i) *v |= uint32_t(static_cast<unsigned char>(s[off + i])) << (8 * i);
  off += 4;
  return true;
}
bool get_u64(const std::string& s, size_t& off, uint64_t* v) {
  if (off > s.size() || s.size() - off < 8) return false;
  *v = 0;
  for (int i = 0; i < 8; ++i) *v |= uint64_t(static_cast<unsigned char>(s[off + i])) << (8 * i);
  off += 8;
  return true;
}
uint32_t crc32_of(const std::string& s) {
  uint8_t d[4];
  size_t n = 0;
  yc_hash(YC_HASH_CRC32, s.data(), s.size(), d, sizeof(d), &n);
  return (uint32_t(d[0]) << 24) | (uint32_t(d[1]) << 16) | (uint32_t(d[2]) << 8) | d[3];
}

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
    auto* im = new Impl();
    yc_cache_config_init(&im->cfg);
    const int32_t rc = read_config(in, &im->cfg, sizeof(yc_cache_config), "yc_cache_create");
    if (rc != YC_OK || im->cfg.default_ttl_ms < 0) {
      delete im;
      return rc != YC_OK ? rc : set_error(YC_E_INVALID_ARG, "yc_cache_create: default_ttl_ms < 0");
    }
    *out = reinterpret_cast<yc_cache*>(im);
    return YC_OK;
  });
}

YC_API int32_t YC_CALL yc_cache_put(yc_cache* c, const char* key, const void* data, size_t size, int64_t ttl_ms) {
  return guarded("yc_cache_put", [&]() -> int32_t {
    Impl* im = get(c);
    if (!im || !key || (!data && size)) return set_error(YC_E_INVALID_ARG, "yc_cache_put: invalid argument");
    if (ttl_ms < YC_CACHE_TTL_DEFAULT) return set_error(YC_E_INVALID_ARG, "yc_cache_put: invalid ttl %lld", static_cast<long long>(ttl_ms));
    std::string k(key);
    std::vector<Evicted> pending;
    {
      std::lock_guard<std::mutex> g(im->mu);
      if (im->cfg.max_bytes > 0 && k.size() + size > im->cfg.max_bytes)
        return set_error(YC_E_INVALID_ARG, "yc_cache_put: entry larger than max_bytes");
      const int64_t ttl = im->resolve_ttl(ttl_ms);
      const int64_t exp = ttl > 0 ? platform::steady_ms() + ttl : 0;
      im->put_locked(std::move(k), std::string(static_cast<const char*>(data), size), exp, &pending);
    }
    im->notify(pending);
    return YC_OK;
  });
}

YC_API int32_t YC_CALL yc_cache_get(yc_cache* c, const char* key, void** out_data, size_t* out_size) {
  return guarded("yc_cache_get", [&]() -> int32_t {
    Impl* im = get(c);
    if (!im || !key || !out_data) return set_error(YC_E_INVALID_ARG, "yc_cache_get: invalid argument");
    *out_data = nullptr;
    if (out_size) *out_size = 0;
    std::vector<Evicted> pending;
    int32_t rc;
    {
      std::lock_guard<std::mutex> g(im->mu);
      auto it = im->index.find(key);
      if (it == im->index.end()) {
        ++im->misses;
        rc = YC_E_NOT_FOUND;
      } else if (im->is_expired(*it->second, platform::steady_ms())) {
        ++im->misses;
        ++im->expired;
        im->erase_it(it->second, YC_CACHE_EVICT_EXPIRED, &pending);
        rc = YC_E_NOT_FOUND;
      } else {
        ++im->hits;
        im->lru.splice(im->lru.begin(), im->lru, it->second);
        const std::string& v = it->second->value;
        rc = dup_out(v.data(), v.size(), out_data, out_size);
      }
    }
    im->notify(pending);
    return rc;
  });
}

YC_API int32_t YC_CALL yc_cache_contains(yc_cache* c, const char* key) {
  return guarded("yc_cache_contains", [&]() -> int32_t {
    Impl* im = get(c);
    if (!im || !key) return set_error(YC_E_INVALID_ARG, "yc_cache_contains: invalid argument");
    std::lock_guard<std::mutex> g(im->mu);
    auto it = im->index.find(key);
    return (it != im->index.end() && !im->is_expired(*it->second, platform::steady_ms())) ? 1 : 0;
  });
}

YC_API int32_t YC_CALL yc_cache_erase(yc_cache* c, const char* key) {
  return guarded("yc_cache_erase", [&]() -> int32_t {
    Impl* im = get(c);
    if (!im || !key) return set_error(YC_E_INVALID_ARG, "yc_cache_erase: invalid argument");
    std::vector<Evicted> pending;
    {
      std::lock_guard<std::mutex> g(im->mu);
      auto it = im->index.find(key);
      if (it == im->index.end()) return set_error(YC_E_NOT_FOUND, "yc_cache_erase: key not found");
      im->erase_it(it->second, YC_CACHE_EVICT_REMOVED, &pending);
    }
    im->notify(pending);
    return YC_OK;
  });
}

YC_API int32_t YC_CALL yc_cache_clear(yc_cache* c) {
  return guarded("yc_cache_clear", [&]() -> int32_t {
    Impl* im = get(c);
    if (!im) return set_error(YC_E_INVALID_ARG, "yc_cache_clear: cache is NULL");
    std::vector<Evicted> pending;
    {
      std::lock_guard<std::mutex> g(im->mu);
      while (!im->lru.empty()) im->erase_it(im->lru.begin(), YC_CACHE_EVICT_REMOVED, &pending);
    }
    im->notify(pending);
    return YC_OK;
  });
}

YC_API int32_t YC_CALL yc_cache_purge_expired(yc_cache* c, uint64_t* out_removed) {
  return guarded("yc_cache_purge_expired", [&]() -> int32_t {
    Impl* im = get(c);
    if (!im) return set_error(YC_E_INVALID_ARG, "yc_cache_purge_expired: cache is NULL");
    std::vector<Evicted> pending;
    uint64_t n = 0;
    {
      std::lock_guard<std::mutex> g(im->mu);
      const int64_t now = platform::steady_ms();
      for (auto it = im->lru.begin(); it != im->lru.end();) {
        auto next = std::next(it);
        if (im->is_expired(*it, now)) {
          ++im->expired;
          ++n;
          im->erase_it(it, YC_CACHE_EVICT_EXPIRED, &pending);
        }
        it = next;
      }
    }
    im->notify(pending);
    if (out_removed) *out_removed = n;
    return YC_OK;
  });
}

YC_API int32_t YC_CALL yc_cache_get_stats(yc_cache* c, yc_cache_stats* out) {
  return guarded("yc_cache_get_stats", [&]() -> int32_t {
    Impl* im = get(c);
    if (!im) return set_error(YC_E_INVALID_ARG, "yc_cache_get_stats: cache is NULL");
    yc_cache_stats st{};
    {
      std::lock_guard<std::mutex> g(im->mu);
      st.hits = im->hits;
      st.misses = im->misses;
      st.evicted = im->evicted;
      st.expired = im->expired;
      st.entries = im->lru.size();
      st.bytes = im->bytes;
    }
    return write_out(st, out, sizeof(yc_cache_stats), "yc_cache_get_stats");
  });
}

YC_API int32_t YC_CALL yc_cache_set_evict_callback(yc_cache* c, yc_cache_evict_fn fn, void* user) {
  Impl* im = get(c);
  if (!im) return set_error(YC_E_INVALID_ARG, "yc_cache_set_evict_callback: cache is NULL");
  std::lock_guard<std::mutex> g(im->mu);
  im->evict_fn = fn;
  im->evict_user = fn ? user : nullptr;
  return YC_OK;
}

YC_API int32_t YC_CALL yc_cache_save(yc_cache* c, const char* path) {
  return guarded("yc_cache_save", [&]() -> int32_t {
    Impl* im = get(c);
    if (!im || !path || !*path) return set_error(YC_E_INVALID_ARG, "yc_cache_save: invalid argument");
    std::string buf = "YCC1";
    {
      std::lock_guard<std::mutex> g(im->mu);
      const int64_t now_steady = platform::steady_ms();
      const int64_t now_wall = platform::wall_ms();
      std::string body;
      uint32_t count = 0;
      // 从最久未使用写到最近使用，读回时依次插入表头即可恢复 LRU 顺序
      for (auto it = im->lru.rbegin(); it != im->lru.rend(); ++it) {
        if (im->is_expired(*it, now_steady)) continue;
        const int64_t exp_wall = it->expire_steady ? now_wall + (it->expire_steady - now_steady) : 0;
        put_u32(body, static_cast<uint32_t>(it->key.size()));
        put_u64(body, it->value.size());
        put_u64(body, static_cast<uint64_t>(exp_wall));
        body += it->key;
        body += it->value;
        ++count;
      }
      put_u32(buf, count);
      buf += body;
    }
    put_u32(buf, crc32_of(buf));
    const std::string target(path);
    const std::string tmp = target + ".tmp";
    platform::make_dirs(platform::parent_dir(target));
    std::FILE* f = platform::fopen_utf8(tmp, "wb");
    if (!f) return set_error(YC_E_IO, "yc_cache_save: cannot open %s", tmp.c_str());
    const bool ok = std::fwrite(buf.data(), 1, buf.size(), f) == buf.size() && platform::fsync_file(f);
    std::fclose(f);
    if (!ok || !platform::replace_file(tmp, target)) {
      platform::remove_file(tmp);
      return set_error(YC_E_IO, "yc_cache_save: write %s failed", target.c_str());
    }
    return YC_OK;
  });
}

YC_API int32_t YC_CALL yc_cache_load(yc_cache* c, const char* path) {
  return guarded("yc_cache_load", [&]() -> int32_t {
    Impl* im = get(c);
    if (!im || !path || !*path) return set_error(YC_E_INVALID_ARG, "yc_cache_load: invalid argument");
    std::FILE* f = platform::fopen_utf8(path, "rb");
    if (!f) return set_error(YC_E_NOT_FOUND, "yc_cache_load: cannot open %s", path);
    std::string buf;
    char chunk[65536];
    size_t n;
    while ((n = std::fread(chunk, 1, sizeof(chunk), f)) > 0) buf.append(chunk, n);
    const bool read_err = std::ferror(f) != 0;
    std::fclose(f);
    if (read_err) return set_error(YC_E_IO, "yc_cache_load: read %s failed", path);
    if (buf.size() < 12 || buf.compare(0, 4, "YCC1") != 0) return set_error(YC_E_FORMAT, "yc_cache_load: bad header");
    size_t crc_off = buf.size() - 4;
    uint32_t stored_crc = 0;
    if (!get_u32(buf, crc_off, &stored_crc) || stored_crc != crc32_of(buf.substr(0, buf.size() - 4)))
      return set_error(YC_E_FORMAT, "yc_cache_load: checksum mismatch");
    const std::string body = buf.substr(0, buf.size() - 4);
    size_t off = 4;
    uint32_t count = 0;
    if (!get_u32(body, off, &count)) return set_error(YC_E_FORMAT, "yc_cache_load: truncated");
    struct Item {
      std::string k, v;
      int64_t exp_wall;
    };
    std::vector<Item> items;
    for (uint32_t i = 0; i < count; ++i) {
      uint32_t klen = 0;
      uint64_t vlen = 0, exp = 0;
      if (!get_u32(body, off, &klen) || !get_u64(body, off, &vlen) || !get_u64(body, off, &exp))
        return set_error(YC_E_FORMAT, "yc_cache_load: truncated entry %u", i);
      if (klen > body.size() - off || vlen > body.size() - off - klen)
        return set_error(YC_E_FORMAT, "yc_cache_load: entry %u exceeds file", i);
      items.push_back(Item{body.substr(off, klen), body.substr(off + klen, static_cast<size_t>(vlen)), static_cast<int64_t>(exp)});
      off += klen + static_cast<size_t>(vlen);
    }
    if (off != body.size()) return set_error(YC_E_FORMAT, "yc_cache_load: trailing bytes");
    std::vector<Evicted> pending;
    {
      std::lock_guard<std::mutex> g(im->mu);
      const int64_t now_wall = platform::wall_ms();
      const int64_t now_steady = platform::steady_ms();
      for (auto& it : items) {
        if (it.exp_wall != 0 && it.exp_wall <= now_wall) continue;
        const int64_t exp = it.exp_wall ? now_steady + (it.exp_wall - now_wall) : 0;
        im->put_locked(std::move(it.k), std::move(it.v), exp, &pending);
      }
    }
    im->notify(pending);
    return YC_OK;
  });
}

YC_API void YC_CALL yc_cache_destroy(yc_cache* c) { delete get(c); }

}  // extern "C"

// cache/byte_cache.cpp — common::ByteCache 实现
//
// 结构：双向链表（表头 = 最近使用）+ 哈希表 key → 链表迭代器。
// 淘汰回调收集到 pending 列表，在释放锁之后统一调用，回调内可重入缓存。
//
// 存盘格式（小端）：
//   magic "YCC1" | u32 count | 每条 [u32 klen][u64 vlen][i64 expire_unix_ms][key][value] | u32 crc32(之前全部字节)
//   expire_unix_ms = 0 表示永不过期。
#include "cache/byte_cache.h"

#include <cstdio>
#include <iterator>
#include <list>
#include <mutex>
#include <unordered_map>
#include <vector>

#include "base/platform.h"
#include "digest/digest.h"
#include "log/log_engine.h"

namespace common {

namespace {

struct Entry {
  std::string key;
  std::string value;
  int64_t expire_steady = 0;  // 0 = 永不过期
};

struct Evicted {
  std::string key;
  std::string value;
  ByteCache::EvictReason reason;
};

void PutU32(std::string& s, uint32_t v) {
  for (int i = 0; i < 4; ++i) s += static_cast<char>((v >> (8 * i)) & 0xFF);
}
void PutU64(std::string& s, uint64_t v) {
  for (int i = 0; i < 8; ++i) s += static_cast<char>((v >> (8 * i)) & 0xFF);
}
bool GetU32(const std::string& s, size_t& off, uint32_t* v) {
  if (off > s.size() || s.size() - off < 4) return false;
  *v = 0;
  for (int i = 0; i < 4; ++i) *v |= uint32_t(static_cast<unsigned char>(s[off + i])) << (8 * i);
  off += 4;
  return true;
}
bool GetU64(const std::string& s, size_t& off, uint64_t* v) {
  if (off > s.size() || s.size() - off < 8) return false;
  *v = 0;
  for (int i = 0; i < 8; ++i) *v |= uint64_t(static_cast<unsigned char>(s[off + i])) << (8 * i);
  off += 8;
  return true;
}
uint32_t Crc32Of(const char* p, size_t n) {
  digest::Hasher h(digest::Algorithm::kCrc32);
  h.Update(p, n);
  uint8_t d[4];
  h.Final(d);
  return (uint32_t(d[0]) << 24) | (uint32_t(d[1]) << 16) | (uint32_t(d[2]) << 8) | d[3];
}

}  // namespace

struct ByteCache::Impl {
  mutable std::mutex mu;
  Options opt;
  std::list<Entry> lru;
  std::unordered_map<std::string, std::list<Entry>::iterator> index;
  uint64_t bytes = 0;
  uint64_t hits = 0, misses = 0, evicted = 0, expired = 0;
  EvictCallback evict_fn;

  static uint64_t Cost(const Entry& e) { return e.key.size() + e.value.size(); }

  static bool IsExpired(const Entry& e, int64_t now) { return e.expire_steady != 0 && e.expire_steady <= now; }

  void EraseIt(std::list<Entry>::iterator it, EvictReason reason, std::vector<Evicted>* pending) {
    bytes -= Cost(*it);
    index.erase(it->key);
    if (pending && evict_fn) pending->push_back(Evicted{std::move(it->key), std::move(it->value), reason});
    lru.erase(it);
  }

  void EnforceCapacity(std::vector<Evicted>* pending) {
    while (!lru.empty() &&
           ((opt.max_entries > 0 && lru.size() > opt.max_entries) || (opt.max_bytes > 0 && bytes > opt.max_bytes))) {
      ++evicted;
      EraseIt(std::prev(lru.end()), EvictReason::kCapacity, pending);
    }
  }

  int64_t ResolveTtl(int64_t ttl_ms) const { return ttl_ms == kTtlDefault ? opt.default_ttl_ms : ttl_ms; }

  void PutLocked(std::string key, std::string value, int64_t expire_steady, std::vector<Evicted>* pending) {
    auto found = index.find(key);
    if (found != index.end()) EraseIt(found->second, EvictReason::kReplaced, pending);
    Entry e{std::move(key), std::move(value), expire_steady};
    bytes += Cost(e);
    lru.push_front(std::move(e));
    index.emplace(lru.front().key, lru.begin());
    EnforceCapacity(pending);
  }

  void Notify(const std::vector<Evicted>& pending) {
    if (pending.empty()) return;
    EvictCallback fn;
    {
      std::lock_guard<std::mutex> g(mu);
      fn = evict_fn;
    }
    if (!fn) return;
    for (const Evicted& e : pending) {
      clog::InvokeCallback("cache evict callback", [&] { fn(e.key, e.value, e.reason); });
    }
  }
};

ByteCache::ByteCache(std::unique_ptr<Impl> impl) : impl_(std::move(impl)) {}
ByteCache::~ByteCache() = default;

Status ByteCache::Create(const Options& options, std::unique_ptr<ByteCache>* out) {
  if (!out) return MakeError(Errc::kInvalidArg, "out is NULL");
  out->reset();
  if (options.default_ttl_ms < 0) return MakeError(Errc::kInvalidArg, "default_ttl_ms < 0");
  auto im = std::unique_ptr<Impl>(new Impl());
  im->opt = options;
  out->reset(new ByteCache(std::move(im)));
  return Status::Ok();
}

Status ByteCache::Put(std::string_view key, std::string_view value, int64_t ttl_ms) {
  if (ttl_ms < kTtlDefault) return MakeError(Errc::kInvalidArg, "invalid ttl %lld", static_cast<long long>(ttl_ms));
  Impl& im = *impl_;
  std::string k(key);
  std::vector<Evicted> pending;
  {
    std::lock_guard<std::mutex> g(im.mu);
    if (im.opt.max_bytes > 0 && k.size() + value.size() > im.opt.max_bytes)
      return MakeError(Errc::kInvalidArg, "entry larger than max_bytes");
    const int64_t ttl = im.ResolveTtl(ttl_ms);
    const int64_t exp = ttl > 0 ? platform::steady_ms() + ttl : 0;
    im.PutLocked(std::move(k), std::string(value), exp, &pending);
  }
  im.Notify(pending);
  return Status::Ok();
}

Status ByteCache::Get(std::string_view key, std::string* out) {
  if (!out) return MakeError(Errc::kInvalidArg, "out is NULL");
  Impl& im = *impl_;
  std::vector<Evicted> pending;
  Status st;
  {
    std::lock_guard<std::mutex> g(im.mu);
    auto it = im.index.find(std::string(key));
    if (it == im.index.end()) {
      ++im.misses;
      st = Status(Errc::kNotFound, std::string());
    } else if (Impl::IsExpired(*it->second, platform::steady_ms())) {
      ++im.misses;
      ++im.expired;
      im.EraseIt(it->second, EvictReason::kExpired, &pending);
      st = Status(Errc::kNotFound, std::string());
    } else {
      ++im.hits;
      im.lru.splice(im.lru.begin(), im.lru, it->second);
      *out = it->second->value;
    }
  }
  im.Notify(pending);
  return st;
}

bool ByteCache::Contains(std::string_view key) const {
  std::lock_guard<std::mutex> g(impl_->mu);
  auto it = impl_->index.find(std::string(key));
  return it != impl_->index.end() && !Impl::IsExpired(*it->second, platform::steady_ms());
}

Status ByteCache::Erase(std::string_view key) {
  Impl& im = *impl_;
  std::vector<Evicted> pending;
  {
    std::lock_guard<std::mutex> g(im.mu);
    auto it = im.index.find(std::string(key));
    if (it == im.index.end()) return MakeError(Errc::kNotFound, "key not found");
    im.EraseIt(it->second, EvictReason::kRemoved, &pending);
  }
  im.Notify(pending);
  return Status::Ok();
}

void ByteCache::Clear() {
  Impl& im = *impl_;
  std::vector<Evicted> pending;
  {
    std::lock_guard<std::mutex> g(im.mu);
    while (!im.lru.empty()) im.EraseIt(im.lru.begin(), EvictReason::kRemoved, &pending);
  }
  im.Notify(pending);
}

uint64_t ByteCache::PurgeExpired() {
  Impl& im = *impl_;
  std::vector<Evicted> pending;
  uint64_t n = 0;
  {
    std::lock_guard<std::mutex> g(im.mu);
    const int64_t now = platform::steady_ms();
    for (auto it = im.lru.begin(); it != im.lru.end();) {
      auto next = std::next(it);
      if (Impl::IsExpired(*it, now)) {
        ++im.expired;
        ++n;
        im.EraseIt(it, EvictReason::kExpired, &pending);
      }
      it = next;
    }
  }
  im.Notify(pending);
  return n;
}

ByteCache::Stats ByteCache::GetStats() const {
  std::lock_guard<std::mutex> g(impl_->mu);
  Stats st;
  st.hits = impl_->hits;
  st.misses = impl_->misses;
  st.evicted = impl_->evicted;
  st.expired = impl_->expired;
  st.entries = impl_->lru.size();
  st.bytes = impl_->bytes;
  return st;
}

void ByteCache::SetEvictCallback(EvictCallback fn) {
  std::lock_guard<std::mutex> g(impl_->mu);
  impl_->evict_fn = std::move(fn);
}

Status ByteCache::Save(const std::string& path) const {
  if (path.empty()) return MakeError(Errc::kInvalidArg, "invalid argument");
  std::string buf = "YCC1";
  {
    std::lock_guard<std::mutex> g(impl_->mu);
    const int64_t now_steady = platform::steady_ms();
    const int64_t now_wall = platform::wall_ms();
    std::string body;
    uint32_t count = 0;
    // 从最久未使用写到最近使用，读回时依次插入表头即可恢复 LRU 顺序
    for (auto it = impl_->lru.rbegin(); it != impl_->lru.rend(); ++it) {
      if (Impl::IsExpired(*it, now_steady)) continue;
      const int64_t exp_wall = it->expire_steady ? now_wall + (it->expire_steady - now_steady) : 0;
      PutU32(body, static_cast<uint32_t>(it->key.size()));
      PutU64(body, it->value.size());
      PutU64(body, static_cast<uint64_t>(exp_wall));
      body += it->key;
      body += it->value;
      ++count;
    }
    PutU32(buf, count);
    buf += body;
  }
  PutU32(buf, Crc32Of(buf.data(), buf.size()));
  const std::string tmp = path + ".tmp";
  platform::make_dirs(platform::parent_dir(path));
  std::FILE* f = platform::fopen_utf8(tmp, "wb");
  if (!f) return MakeError(Errc::kIo, "cannot open %s", tmp.c_str());
  const bool ok = std::fwrite(buf.data(), 1, buf.size(), f) == buf.size() && platform::fsync_file(f);
  std::fclose(f);
  if (!ok || !platform::replace_file(tmp, path)) {
    platform::remove_file(tmp);
    return MakeError(Errc::kIo, "write %s failed", path.c_str());
  }
  return Status::Ok();
}

Status ByteCache::Load(const std::string& path) {
  if (path.empty()) return MakeError(Errc::kInvalidArg, "invalid argument");
  std::FILE* f = platform::fopen_utf8(path, "rb");
  if (!f) return MakeError(Errc::kNotFound, "cannot open %s", path.c_str());
  std::string buf;
  char chunk[65536];
  size_t n;
  while ((n = std::fread(chunk, 1, sizeof(chunk), f)) > 0) buf.append(chunk, n);
  const bool read_err = std::ferror(f) != 0;
  std::fclose(f);
  if (read_err) return MakeError(Errc::kIo, "read %s failed", path.c_str());
  if (buf.size() < 12 || buf.compare(0, 4, "YCC1") != 0) return MakeError(Errc::kFormat, "bad header");
  size_t crc_off = buf.size() - 4;
  uint32_t stored_crc = 0;
  if (!GetU32(buf, crc_off, &stored_crc) || stored_crc != Crc32Of(buf.data(), buf.size() - 4))
    return MakeError(Errc::kFormat, "checksum mismatch");
  const std::string body = buf.substr(0, buf.size() - 4);
  size_t off = 4;
  uint32_t count = 0;
  if (!GetU32(body, off, &count)) return MakeError(Errc::kFormat, "truncated");
  struct Item {
    std::string k, v;
    int64_t exp_wall;
  };
  std::vector<Item> items;
  for (uint32_t i = 0; i < count; ++i) {
    uint32_t klen = 0;
    uint64_t vlen = 0, exp = 0;
    if (!GetU32(body, off, &klen) || !GetU64(body, off, &vlen) || !GetU64(body, off, &exp))
      return MakeError(Errc::kFormat, "truncated entry %u", i);
    if (klen > body.size() - off || vlen > body.size() - off - klen)
      return MakeError(Errc::kFormat, "entry %u exceeds file", i);
    items.push_back(Item{body.substr(off, klen), body.substr(off + klen, static_cast<size_t>(vlen)),
                         static_cast<int64_t>(exp)});
    off += klen + static_cast<size_t>(vlen);
  }
  if (off != body.size()) return MakeError(Errc::kFormat, "trailing bytes");
  Impl& im = *impl_;
  std::vector<Evicted> pending;
  {
    std::lock_guard<std::mutex> g(im.mu);
    const int64_t now_wall = platform::wall_ms();
    const int64_t now_steady = platform::steady_ms();
    for (auto& it : items) {
      if (it.exp_wall != 0 && it.exp_wall <= now_wall) continue;
      const int64_t exp = it.exp_wall ? now_steady + (it.exp_wall - now_wall) : 0;
      im.PutLocked(std::move(it.k), std::move(it.v), exp, &pending);
    }
  }
  im.Notify(pending);
  return Status::Ok();
}

}  // namespace common

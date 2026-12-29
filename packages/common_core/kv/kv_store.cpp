// kv/kv_store.cpp — common::KvStore 实现
//
// 文件 <dir>/yc_kv.log，格式（小端）：
//   文件头：magic "YCKV" | u32 version(=1)
//   记录  ：u32 crc32(op..value) | u8 op | u32 klen | u32 vlen | key | value
//           op: 1 = PUT，2 = DELETE（vlen 恒为 0）
//
// 打开时顺序重放；遇到截断或校验失败的记录即停止，截断文件到最后一条有效记录
// 并记 WARN（崩溃时最后一笔未写完属于正常情况）。
// 整理过程：写临时文件 → fsync → 原子替换。
#include "kv/kv_store.h"

#include <cstdio>
#include <cstring>
#include <map>
#include <mutex>
#include <set>
#include <utility>
#include <vector>

#include "base/platform.h"
#include "digest/digest.h"
#include "log/log_engine.h"

namespace common {

namespace {

constexpr uint8_t kOpPut = 1;
constexpr uint8_t kOpDel = 2;
constexpr size_t kHeader = 8;              // magic + version
constexpr size_t kRecHead = 4 + 1 + 4 + 4;  // crc + op + klen + vlen
constexpr char kFile[] = "yc_kv.log";
constexpr uint64_t kCompactMinGarbage = 1ull << 20;

std::mutex g_open_mu;
std::set<std::string> g_open_dirs;

void PutU32(uint8_t* p, uint32_t v) {
  for (int i = 0; i < 4; ++i) p[i] = static_cast<uint8_t>(v >> (8 * i));
}
uint32_t GetU32(const uint8_t* p) {
  return uint32_t(p[0]) | (uint32_t(p[1]) << 8) | (uint32_t(p[2]) << 16) | (uint32_t(p[3]) << 24);
}

uint32_t Crc32(const uint8_t* p, size_t n) {
  digest::Hasher h(digest::Algorithm::kCrc32);
  h.Update(p, n);
  uint8_t d[4];
  h.Final(d);
  return (uint32_t(d[0]) << 24) | (uint32_t(d[1]) << 16) | (uint32_t(d[2]) << 8) | d[3];
}

std::vector<uint8_t> Encode(uint8_t op, const std::string& key, const std::string& value) {
  const size_t vlen = op == kOpPut ? value.size() : 0;
  std::vector<uint8_t> buf(kRecHead + key.size() + vlen);
  buf[4] = op;
  PutU32(&buf[5], static_cast<uint32_t>(key.size()));
  PutU32(&buf[9], static_cast<uint32_t>(vlen));
  if (!key.empty()) std::memcpy(&buf[kRecHead], key.data(), key.size());
  if (vlen) std::memcpy(&buf[kRecHead + key.size()], value.data(), vlen);
  PutU32(&buf[0], Crc32(&buf[4], buf.size() - 4));
  return buf;
}

bool WriteHeader(std::FILE* f) {
  uint8_t h[kHeader] = {'Y', 'C', 'K', 'V', 0, 0, 0, 0};
  PutU32(&h[4], 1);
  return std::fwrite(h, 1, kHeader, f) == kHeader;
}

Status CheckKey(std::string_view key) {
  if (key.empty() || key.size() > KvStore::kMaxKeySize)
    return MakeError(Errc::kInvalidArg, "key length %zu out of range", key.size());
  return Status::Ok();
}

}  // namespace

struct KvStore::Impl {
  mutable std::mutex mu;
  std::string dir;
  std::string norm_dir;
  std::string path;
  std::FILE* file = nullptr;
  std::map<std::string, std::string, std::less<>> data;  // 有序：ForEach 按字节序
  uint64_t file_bytes = 0;
  uint64_t garbage = 0;
  bool closed = false;

  static uint64_t RecSize(const std::string& k, const std::string& v) { return kRecHead + k.size() + v.size(); }

  Status Append(uint8_t op, const std::string& k, const std::string& v) {
    if (!file) return MakeError(Errc::kIo, "%s is not open (previous reopen failed)", path.c_str());
    const auto buf = Encode(op, k, v);
    if (std::fwrite(buf.data(), 1, buf.size(), file) != buf.size() || std::fflush(file) != 0)
      return MakeError(Errc::kIo, "write %s failed", path.c_str());
    file_bytes += buf.size();
    return Status::Ok();
  }

  // 重放文件，返回有效数据的结束偏移
  Status Replay(uint64_t* valid_end, bool* truncated) {
    *valid_end = 0;
    *truncated = false;
    std::FILE* f = platform::fopen_utf8(path, "rb");
    if (!f) return Status::Ok();  // 新库
    std::vector<uint8_t> buf;
    uint8_t chunk[65536];
    size_t n;
    while ((n = std::fread(chunk, 1, sizeof(chunk), f)) > 0) buf.insert(buf.end(), chunk, chunk + n);
    const bool err = std::ferror(f) != 0;
    std::fclose(f);
    if (err) return MakeError(Errc::kIo, "read %s failed", path.c_str());
    if (buf.empty()) return Status::Ok();
    if (buf.size() < kHeader || std::memcmp(buf.data(), "YCKV", 4) != 0)
      return MakeError(Errc::kFormat, "%s is not a yc_kv file", path.c_str());
    if (GetU32(&buf[4]) != 1) return MakeError(Errc::kFormat, "unsupported version %u", GetU32(&buf[4]));
    size_t off = kHeader;
    while (buf.size() - off >= kRecHead) {
      const uint32_t crc = GetU32(&buf[off]);
      const uint8_t op = buf[off + 4];
      const uint32_t klen = GetU32(&buf[off + 5]);
      const uint32_t vlen = GetU32(&buf[off + 9]);
      if ((op != kOpPut && op != kOpDel) || klen == 0 || klen > kMaxKeySize || vlen > kMaxValueSize) break;
      if (buf.size() - off - kRecHead < static_cast<uint64_t>(klen) + vlen) break;
      const size_t total = kRecHead + klen + vlen;
      if (Crc32(&buf[off + 4], total - 4) != crc) break;
      std::string key(reinterpret_cast<const char*>(&buf[off + kRecHead]), klen);
      auto it = data.find(key);
      if (it != data.end()) garbage += RecSize(it->first, it->second);
      if (op == kOpPut) {
        std::string val(reinterpret_cast<const char*>(&buf[off + kRecHead + klen]), vlen);
        data[std::move(key)] = std::move(val);
      } else {
        if (it != data.end()) data.erase(it);
        garbage += total;
      }
      off += total;
    }
    *valid_end = off;
    *truncated = off != buf.size();
    return Status::Ok();
  }

  Status CompactLocked() {
    const std::string tmp = path + ".tmp";
    std::FILE* f = platform::fopen_utf8(tmp, "wb");
    if (!f) return MakeError(Errc::kIo, "cannot create %s", tmp.c_str());
    bool ok = WriteHeader(f);
    uint64_t bytes = kHeader;
    for (auto it = data.begin(); ok && it != data.end(); ++it) {
      const auto rec = Encode(kOpPut, it->first, it->second);
      ok = std::fwrite(rec.data(), 1, rec.size(), f) == rec.size();
      bytes += rec.size();
    }
    ok = ok && platform::fsync_file(f);
    std::fclose(f);
    if (!ok) {
      platform::remove_file(tmp);
      return MakeError(Errc::kIo, "write %s failed", tmp.c_str());
    }
    // Windows 上必须先关闭当前文件才能替换
    if (file) std::fclose(file);
    file = nullptr;
    const bool replaced = platform::replace_file(tmp, path);
    file = platform::fopen_utf8(path, "ab");
    if (!replaced) {
      platform::remove_file(tmp);
      return MakeError(Errc::kIo, "replace %s failed", path.c_str());
    }
    if (!file) return MakeError(Errc::kIo, "reopen %s failed", path.c_str());
    file_bytes = bytes;
    garbage = 0;
    return Status::Ok();
  }

  void MaybeCompactLocked() {
    if (garbage > kCompactMinGarbage && garbage * 2 > file_bytes) {
      const Status st = CompactLocked();
      if (!st.ok())
        clog::LogEngine::Instance().Writef(clog::LogLevel::Warn, "yc.kv", nullptr, 0, "auto compact failed: yc_kv_compact: %s",
                                           st.message().c_str());
    }
  }

  void ReleaseDir() {
    std::lock_guard<std::mutex> g(g_open_mu);
    g_open_dirs.erase(norm_dir);
  }
};

KvStore::KvStore(std::unique_ptr<Impl> impl) : impl_(std::move(impl)) {}

KvStore::~KvStore() { (void)Close(); }

Status KvStore::Open(const std::string& dir, std::unique_ptr<KvStore>* out) {
  if (!out || dir.empty()) return MakeError(Errc::kInvalidArg, "invalid argument");
  out->reset();
  if (!platform::make_dirs(dir)) return MakeError(Errc::kIo, "cannot create directory %s", dir.c_str());
  auto im = std::unique_ptr<Impl>(new Impl());
  im->dir = dir;
  im->norm_dir = platform::normalize_path(dir);
  im->path = im->dir + "/" + kFile;
  {
    std::lock_guard<std::mutex> g(g_open_mu);
    if (g_open_dirs.count(im->norm_dir)) return MakeError(Errc::kState, "%s is already open", dir.c_str());
    g_open_dirs.insert(im->norm_dir);
  }
  uint64_t valid_end = 0;
  bool truncated = false;
  Status st;
  try {
    st = im->Replay(&valid_end, &truncated);
  } catch (...) {
    im->ReleaseDir();
    throw;
  }
  if (!st.ok()) {
    im->ReleaseDir();
    return st;
  }
  if (valid_end == 0) {
    // 新文件：写文件头
    std::FILE* f = platform::fopen_utf8(im->path, "wb");
    if (!f || !WriteHeader(f) || std::fflush(f) != 0) {
      if (f) std::fclose(f);
      im->ReleaseDir();
      return MakeError(Errc::kIo, "cannot create %s", im->path.c_str());
    }
    std::fclose(f);
    valid_end = kHeader;
  } else if (truncated) {
    clog::LogEngine::Instance().Writef(clog::LogLevel::Warn, "yc.kv", nullptr, 0,
                                       "%s: discarding damaged tail after offset %llu", im->path.c_str(),
                                       static_cast<unsigned long long>(valid_end));
    if (!platform::truncate_file(im->path, valid_end)) {
      im->ReleaseDir();
      return MakeError(Errc::kIo, "cannot truncate %s", im->path.c_str());
    }
  }
  im->file_bytes = valid_end;
  im->file = platform::fopen_utf8(im->path, "ab");
  if (!im->file) {
    im->ReleaseDir();
    return MakeError(Errc::kIo, "cannot open %s", im->path.c_str());
  }
  im->MaybeCompactLocked();
  out->reset(new KvStore(std::move(im)));
  return Status::Ok();
}

Status KvStore::Put(std::string_view key, std::string_view value) {
  Status st = CheckKey(key);
  if (!st.ok()) return st;
  if (value.size() > kMaxValueSize) return MakeError(Errc::kInvalidArg, "value too large (%zu)", value.size());
  std::string k(key);
  std::string v(value);
  Impl& im = *impl_;
  std::lock_guard<std::mutex> g(im.mu);
  st = im.Append(kOpPut, k, v);
  if (!st.ok()) return st;
  auto it = im.data.find(k);
  if (it != im.data.end()) {
    im.garbage += Impl::RecSize(it->first, it->second);
    it->second.swap(v);
  } else {
    im.data.emplace(std::move(k), std::move(v));
  }
  im.MaybeCompactLocked();
  return Status::Ok();
}

Status KvStore::Get(std::string_view key, std::string* out) const {
  if (!out) return MakeError(Errc::kInvalidArg, "out is null");
  std::lock_guard<std::mutex> g(impl_->mu);
  auto it = impl_->data.find(key);
  if (it == impl_->data.end()) return MakeError(Errc::kNotFound, "key not found");
  *out = it->second;
  return Status::Ok();
}

Status KvStore::Remove(std::string_view key) {
  Status st = CheckKey(key);
  if (!st.ok()) return st;
  Impl& im = *impl_;
  std::lock_guard<std::mutex> g(im.mu);
  auto it = im.data.find(key);
  if (it == im.data.end()) return MakeError(Errc::kNotFound, "key not found");
  st = im.Append(kOpDel, it->first, std::string());
  if (!st.ok()) return st;
  im.garbage += Impl::RecSize(it->first, it->second) + kRecHead + it->first.size();
  im.data.erase(it);
  im.MaybeCompactLocked();
  return Status::Ok();
}

bool KvStore::Contains(std::string_view key) const {
  std::lock_guard<std::mutex> g(impl_->mu);
  return impl_->data.find(key) != impl_->data.end();
}

int64_t KvStore::Count() const {
  std::lock_guard<std::mutex> g(impl_->mu);
  return static_cast<int64_t>(impl_->data.size());
}

void KvStore::ForEach(std::string_view prefix, const Visitor& fn) const {
  if (!fn) return;
  std::vector<std::pair<std::string, std::string>> snap;
  {
    std::lock_guard<std::mutex> g(impl_->mu);
    for (auto it = impl_->data.lower_bound(prefix); it != impl_->data.end(); ++it) {
      if (it->first.compare(0, prefix.size(), prefix) != 0) break;
      snap.emplace_back(it->first, it->second);
    }
  }
  for (const auto& e : snap) {
    bool keep_going = true;
    clog::InvokeCallback("kv foreach callback", [&] { keep_going = fn(e.first, e.second); });
    if (!keep_going) break;
  }
}

Status KvStore::Compact() {
  std::lock_guard<std::mutex> g(impl_->mu);
  return impl_->CompactLocked();
}

Status KvStore::Sync() {
  std::lock_guard<std::mutex> g(impl_->mu);
  if (!impl_->file || !platform::fsync_file(impl_->file)) return MakeError(Errc::kIo, "fsync failed");
  return Status::Ok();
}

Status KvStore::Close() {
  if (!impl_) return Status::Ok();
  Status st;
  {
    std::lock_guard<std::mutex> g(impl_->mu);
    if (impl_->closed) return Status::Ok();
    impl_->closed = true;
    if (impl_->file) {
      if (!platform::fsync_file(impl_->file)) st = MakeError(Errc::kIo, "fsync failed");
      std::fclose(impl_->file);
      impl_->file = nullptr;
    }
  }
  impl_->ReleaseDir();
  return st;
}

}  // namespace common

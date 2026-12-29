// kv.cpp —— 持久化键值存储（追加日志 + 内存索引）
//
// 文件 <dir>/yc_kv.log，格式（小端）：
//   文件头：magic "YCKV" | u32 version(=1)
//   记录  ：u32 crc32(op..value) | u8 op | u32 klen | u32 vlen | key | value
//           op: 1 = PUT，2 = DELETE（vlen 恒为 0）
//
// 打开时顺序重放；遇到截断或校验失败的记录即停止，截断文件到最后一条有效记录
// 并记 WARN（崩溃时最后一笔未写完属于正常情况）。
// 垃圾字节 > 1MB 且超过文件一半时自动整理。整理过程：写临时文件 → fsync → 原子替换。
#include <yc/yc_base.h>
#include <yc/yc_hash.h>
#include <yc/yc_kv.h>
#include <yc/yc_log.h>

#include <map>
#include <mutex>
#include <set>
#include <string>
#include <vector>

#include "../internal/platform.h"
#include "../internal/yc_internal.h"

namespace {

using namespace yc;

constexpr uint32_t kMaxKey = 1024;
constexpr uint64_t kMaxValue = 64ull << 20;
constexpr uint8_t kOpPut = 1;
constexpr uint8_t kOpDel = 2;
constexpr size_t kHeader = 8;              // magic + version
constexpr size_t kRecHead = 4 + 1 + 4 + 4;  // crc + op + klen + vlen
constexpr char kFile[] = "yc_kv.log";
constexpr uint64_t kCompactMinGarbage = 1ull << 20;

std::mutex g_open_mu;
std::set<std::string> g_open_dirs;

void put_u32(uint8_t* p, uint32_t v) {
  for (int i = 0; i < 4; ++i) p[i] = static_cast<uint8_t>(v >> (8 * i));
}
uint32_t get_u32(const uint8_t* p) {
  return uint32_t(p[0]) | (uint32_t(p[1]) << 8) | (uint32_t(p[2]) << 16) | (uint32_t(p[3]) << 24);
}

uint32_t crc32(const uint8_t* p, size_t n) {
  uint8_t d[4];
  size_t len = 0;
  yc_hash(YC_HASH_CRC32, p, n, d, sizeof(d), &len);
  return (uint32_t(d[0]) << 24) | (uint32_t(d[1]) << 16) | (uint32_t(d[2]) << 8) | d[3];
}

std::vector<uint8_t> encode(uint8_t op, const std::string& key, const std::string& value) {
  const size_t vlen = op == kOpPut ? value.size() : 0;
  std::vector<uint8_t> buf(kRecHead + key.size() + vlen);
  buf[4] = op;
  put_u32(&buf[5], static_cast<uint32_t>(key.size()));
  put_u32(&buf[9], static_cast<uint32_t>(vlen));
  if (!key.empty()) std::memcpy(&buf[kRecHead], key.data(), key.size());
  if (vlen) std::memcpy(&buf[kRecHead + key.size()], value.data(), vlen);
  put_u32(&buf[0], crc32(&buf[4], buf.size() - 4));
  return buf;
}

bool write_header(std::FILE* f) {
  uint8_t h[kHeader] = {'Y', 'C', 'K', 'V', 0, 0, 0, 0};
  put_u32(&h[4], 1);
  return std::fwrite(h, 1, kHeader, f) == kHeader;
}

struct Impl {
  std::mutex mu;
  std::string dir;
  std::string norm_dir;
  std::string path;
  std::FILE* file = nullptr;
  std::map<std::string, std::string> data;  // 有序：foreach 按字节序
  uint64_t file_bytes = 0;
  uint64_t garbage = 0;

  static uint64_t rec_size(const std::string& k, const std::string& v) { return kRecHead + k.size() + v.size(); }

  int32_t append(uint8_t op, const std::string& k, const std::string& v) {
    if (!file) return set_error(YC_E_IO, "yc_kv: %s is not open (previous reopen failed)", path.c_str());
    const auto buf = encode(op, k, v);
    if (std::fwrite(buf.data(), 1, buf.size(), file) != buf.size() || std::fflush(file) != 0)
      return set_error(YC_E_IO, "yc_kv: write %s failed", path.c_str());
    file_bytes += buf.size();
    return YC_OK;
  }

  // 重放文件，返回有效数据的结束偏移
  int32_t replay(uint64_t* valid_end, bool* truncated) {
    *valid_end = 0;
    *truncated = false;
    std::FILE* f = platform::fopen_utf8(path, "rb");
    if (!f) return YC_OK;  // 新库
    std::vector<uint8_t> buf;
    uint8_t chunk[65536];
    size_t n;
    while ((n = std::fread(chunk, 1, sizeof(chunk), f)) > 0) buf.insert(buf.end(), chunk, chunk + n);
    const bool err = std::ferror(f) != 0;
    std::fclose(f);
    if (err) return set_error(YC_E_IO, "yc_kv_open: read %s failed", path.c_str());
    if (buf.empty()) return YC_OK;
    if (buf.size() < kHeader || std::memcmp(buf.data(), "YCKV", 4) != 0)
      return set_error(YC_E_FORMAT, "yc_kv_open: %s is not a yc_kv file", path.c_str());
    if (get_u32(&buf[4]) != 1) return set_error(YC_E_FORMAT, "yc_kv_open: unsupported version %u", get_u32(&buf[4]));
    size_t off = kHeader;
    while (buf.size() - off >= kRecHead) {
      const uint32_t crc = get_u32(&buf[off]);
      const uint8_t op = buf[off + 4];
      const uint32_t klen = get_u32(&buf[off + 5]);
      const uint32_t vlen = get_u32(&buf[off + 9]);
      if ((op != kOpPut && op != kOpDel) || klen == 0 || klen > kMaxKey || vlen > kMaxValue) break;
      if (buf.size() - off - kRecHead < static_cast<uint64_t>(klen) + vlen) break;
      const size_t total = kRecHead + klen + vlen;
      if (crc32(&buf[off + 4], total - 4) != crc) break;
      std::string key(reinterpret_cast<const char*>(&buf[off + kRecHead]), klen);
      auto it = data.find(key);
      if (it != data.end()) {
        garbage += rec_size(it->first, it->second);
      }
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
    return YC_OK;
  }

  int32_t compact_locked() {
    const std::string tmp = path + ".tmp";
    std::FILE* f = platform::fopen_utf8(tmp, "wb");
    if (!f) return set_error(YC_E_IO, "yc_kv_compact: cannot create %s", tmp.c_str());
    bool ok = write_header(f);
    uint64_t bytes = kHeader;
    for (auto it = data.begin(); ok && it != data.end(); ++it) {
      const auto rec = encode(kOpPut, it->first, it->second);
      ok = std::fwrite(rec.data(), 1, rec.size(), f) == rec.size();
      bytes += rec.size();
    }
    ok = ok && platform::fsync_file(f);
    std::fclose(f);
    if (!ok) {
      platform::remove_file(tmp);
      return set_error(YC_E_IO, "yc_kv_compact: write %s failed", tmp.c_str());
    }
    // Windows 上必须先关闭当前文件才能替换
    if (file) std::fclose(file);
    file = nullptr;
    const bool replaced = platform::replace_file(tmp, path);
    file = platform::fopen_utf8(path, "ab");
    if (!replaced) {
      platform::remove_file(tmp);
      return set_error(YC_E_IO, "yc_kv_compact: replace %s failed", path.c_str());
    }
    if (!file) return set_error(YC_E_IO, "yc_kv_compact: reopen %s failed", path.c_str());
    file_bytes = bytes;
    garbage = 0;
    return YC_OK;
  }

  void maybe_compact_locked() {
    if (garbage > kCompactMinGarbage && garbage * 2 > file_bytes) {
      const int32_t rc = compact_locked();
      if (rc != YC_OK) yc_log_writef(YC_LOG_WARN, "yc.kv", nullptr, 0, "auto compact failed: %s", yc_last_error_message());
    }
  }
};

Impl* get(yc_kv* kv) { return reinterpret_cast<Impl*>(kv); }

int32_t check_key(const char* key, const char* where) {
  if (!key) return set_error(YC_E_INVALID_ARG, "%s: key is NULL", where);
  const size_t n = std::strlen(key);
  if (n == 0 || n > kMaxKey) return set_error(YC_E_INVALID_ARG, "%s: key length %zu out of range", where, n);
  return YC_OK;
}

}  // namespace

extern "C" {

YC_API int32_t YC_CALL yc_kv_open(const char* dir, yc_kv** out) {
  return guarded("yc_kv_open", [&]() -> int32_t {
    if (!out || !dir || !*dir) return set_error(YC_E_INVALID_ARG, "yc_kv_open: invalid argument");
    *out = nullptr;
    if (!platform::make_dirs(dir)) return set_error(YC_E_IO, "yc_kv_open: cannot create directory %s", dir);
    auto im = std::unique_ptr<Impl>(new Impl());
    im->dir = dir;
    im->norm_dir = platform::normalize_path(dir);
    im->path = im->dir + "/" + kFile;
    {
      std::lock_guard<std::mutex> g(g_open_mu);
      if (g_open_dirs.count(im->norm_dir)) return set_error(YC_E_STATE, "yc_kv_open: %s is already open", dir);
      g_open_dirs.insert(im->norm_dir);
    }
    auto release_dir = [&] {
      std::lock_guard<std::mutex> g(g_open_mu);
      g_open_dirs.erase(im->norm_dir);
    };
    uint64_t valid_end = 0;
    bool truncated = false;
    int32_t rc = im->replay(&valid_end, &truncated);
    if (rc != YC_OK) {
      release_dir();
      return rc;
    }
    if (valid_end == 0) {
      // 新文件：写文件头
      std::FILE* f = platform::fopen_utf8(im->path, "wb");
      if (!f || !write_header(f) || std::fflush(f) != 0) {
        if (f) std::fclose(f);
        release_dir();
        return set_error(YC_E_IO, "yc_kv_open: cannot create %s", im->path.c_str());
      }
      std::fclose(f);
      valid_end = kHeader;
    } else if (truncated) {
      yc_log_writef(YC_LOG_WARN, "yc.kv", nullptr, 0, "%s: discarding damaged tail after offset %llu",
                    im->path.c_str(), static_cast<unsigned long long>(valid_end));
      if (!platform::truncate_file(im->path, valid_end)) {
        release_dir();
        return set_error(YC_E_IO, "yc_kv_open: cannot truncate %s", im->path.c_str());
      }
    }
    im->file_bytes = valid_end;
    im->file = platform::fopen_utf8(im->path, "ab");
    if (!im->file) {
      release_dir();
      return set_error(YC_E_IO, "yc_kv_open: cannot open %s", im->path.c_str());
    }
    im->maybe_compact_locked();
    *out = reinterpret_cast<yc_kv*>(im.release());
    return YC_OK;
  });
}

YC_API int32_t YC_CALL yc_kv_put(yc_kv* kv, const char* key, const void* data, size_t size) {
  return guarded("yc_kv_put", [&]() -> int32_t {
    Impl* im = get(kv);
    if (!im) return set_error(YC_E_INVALID_ARG, "yc_kv_put: kv is NULL");
    int32_t rc = check_key(key, "yc_kv_put");
    if (rc != YC_OK) return rc;
    if (!data && size) return set_error(YC_E_INVALID_ARG, "yc_kv_put: data is NULL");
    if (size > kMaxValue) return set_error(YC_E_INVALID_ARG, "yc_kv_put: value too large (%zu)", size);
    std::string k(key);
    std::string v(static_cast<const char*>(data), size);
    std::lock_guard<std::mutex> g(im->mu);
    rc = im->append(kOpPut, k, v);
    if (rc != YC_OK) return rc;
    auto it = im->data.find(k);
    if (it != im->data.end()) {
      im->garbage += Impl::rec_size(it->first, it->second);
      it->second.swap(v);
    } else {
      im->data.emplace(std::move(k), std::move(v));
    }
    im->maybe_compact_locked();
    return YC_OK;
  });
}

YC_API int32_t YC_CALL yc_kv_get(yc_kv* kv, const char* key, void** out_data, size_t* out_size) {
  return guarded("yc_kv_get", [&]() -> int32_t {
    Impl* im = get(kv);
    if (!im || !out_data) return set_error(YC_E_INVALID_ARG, "yc_kv_get: invalid argument");
    *out_data = nullptr;
    if (out_size) *out_size = 0;
    if (!key) return set_error(YC_E_INVALID_ARG, "yc_kv_get: key is NULL");
    std::lock_guard<std::mutex> g(im->mu);
    auto it = im->data.find(key);
    if (it == im->data.end()) return set_error(YC_E_NOT_FOUND, "yc_kv_get: key not found");
    return dup_out(it->second.data(), it->second.size(), out_data, out_size);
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
    Impl* im = get(kv);
    if (!im) return set_error(YC_E_INVALID_ARG, "yc_kv_remove: kv is NULL");
    int32_t rc = check_key(key, "yc_kv_remove");
    if (rc != YC_OK) return rc;
    std::lock_guard<std::mutex> g(im->mu);
    auto it = im->data.find(key);
    if (it == im->data.end()) return set_error(YC_E_NOT_FOUND, "yc_kv_remove: key not found");
    rc = im->append(kOpDel, it->first, std::string());
    if (rc != YC_OK) return rc;
    im->garbage += Impl::rec_size(it->first, it->second) + kRecHead + it->first.size();
    im->data.erase(it);
    im->maybe_compact_locked();
    return YC_OK;
  });
}

YC_API int32_t YC_CALL yc_kv_contains(yc_kv* kv, const char* key) {
  Impl* im = get(kv);
  if (!im || !key) return set_error(YC_E_INVALID_ARG, "yc_kv_contains: invalid argument");
  return guarded("yc_kv_contains", [&]() -> int32_t {
    std::lock_guard<std::mutex> g(im->mu);
    return im->data.count(key) ? 1 : 0;
  });
}

YC_API int64_t YC_CALL yc_kv_count(yc_kv* kv) {
  Impl* im = get(kv);
  if (!im) return set_error(YC_E_INVALID_ARG, "yc_kv_count: kv is NULL");
  std::lock_guard<std::mutex> g(im->mu);
  return static_cast<int64_t>(im->data.size());
}

YC_API int32_t YC_CALL yc_kv_foreach(yc_kv* kv, const char* prefix, yc_kv_visit_fn fn, void* user) {
  return guarded("yc_kv_foreach", [&]() -> int32_t {
    Impl* im = get(kv);
    if (!im || !fn) return set_error(YC_E_INVALID_ARG, "yc_kv_foreach: invalid argument");
    const std::string pre = prefix ? prefix : "";
    std::vector<std::pair<std::string, std::string>> snap;
    {
      std::lock_guard<std::mutex> g(im->mu);
      for (auto it = im->data.lower_bound(pre); it != im->data.end(); ++it) {
        if (it->first.compare(0, pre.size(), pre) != 0) break;
        snap.emplace_back(it->first, it->second);
      }
    }
    for (const auto& e : snap) {
      int32_t stop = 0;
      call_host("kv foreach callback", [&] { stop = fn(e.first.c_str(), e.second.data(), e.second.size(), user); });
      if (stop != 0) break;
    }
    return YC_OK;
  });
}

YC_API int32_t YC_CALL yc_kv_compact(yc_kv* kv) {
  return guarded("yc_kv_compact", [&]() -> int32_t {
    Impl* im = get(kv);
    if (!im) return set_error(YC_E_INVALID_ARG, "yc_kv_compact: kv is NULL");
    std::lock_guard<std::mutex> g(im->mu);
    return im->compact_locked();
  });
}

YC_API int32_t YC_CALL yc_kv_sync(yc_kv* kv) {
  Impl* im = get(kv);
  if (!im) return set_error(YC_E_INVALID_ARG, "yc_kv_sync: kv is NULL");
  std::lock_guard<std::mutex> g(im->mu);
  if (!im->file || !platform::fsync_file(im->file)) return set_error(YC_E_IO, "yc_kv_sync: fsync failed");
  return YC_OK;
}

YC_API int32_t YC_CALL yc_kv_close(yc_kv* kv) {
  Impl* im = get(kv);
  if (!im) return set_error(YC_E_INVALID_ARG, "yc_kv_close: kv is NULL");
  int32_t rc = YC_OK;
  {
    std::lock_guard<std::mutex> g(im->mu);
    if (im->file) {
      if (!platform::fsync_file(im->file)) rc = set_error(YC_E_IO, "yc_kv_close: fsync failed");
      std::fclose(im->file);
      im->file = nullptr;
    }
  }
  {
    std::lock_guard<std::mutex> g(g_open_mu);
    g_open_dirs.erase(im->norm_dir);
  }
  delete im;
  return rc;
}

}  // extern "C"

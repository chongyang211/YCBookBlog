// ============================================================================
// cache/byte_cache.h — common::ByteCache 字节值内存缓存（LRU 淘汰 + TTL 过期）
//
// 功能：键为字符串、值为任意字节；容量按条目数与字节数（键长 + 值长）双重限制，
//       任一超限即淘汰最久未使用的条目；过期条目在访问时或 PurgeExpired 时清除；
//       可存盘/读盘（写临时文件后原子替换，过期时间按绝对时间保存）
// 使用场景：封面缩略图、接口响应、解析结果等需要跨模块/跨语言共享的缓存
// 关系：与 cache/lru_cache.h 的 cache::LruTtlCache<K,V>（模板、JSON 落盘）相互独立；
//       本类不依赖 json，存盘格式为带 CRC32 的二进制
// 线程：所有方法线程安全；淘汰回调在锁外调用，回调内可以再操作缓存
// ============================================================================
#ifndef COMMON_CACHE_BYTE_CACHE_H_
#define COMMON_CACHE_BYTE_CACHE_H_

#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <string_view>

#include "base/status.h"

namespace common {

class ByteCache {
 public:
  // TTL 取值
  static constexpr int64_t kTtlDefault = -1;  // 使用 default_ttl_ms
  static constexpr int64_t kTtlNever = 0;     // 永不过期

  // 淘汰原因：数值与 C ABI 的 YC_CACHE_EVICT_* 一致
  enum class EvictReason : int32_t {
    kCapacity = 1,  // 超出容量
    kExpired = 2,   // 过期
    kRemoved = 3,   // Erase / Clear
    kReplaced = 4,  // 被同键 Put 覆盖
  };

  struct Options {
    uint32_t max_entries = 1000;  // 条目上限；0 不限
    uint64_t max_bytes = 0;       // 字节上限；0 不限
    int64_t default_ttl_ms = 0;   // 默认 TTL；0 永不过期
  };

  struct Stats {
    uint64_t hits = 0;
    uint64_t misses = 0;
    uint64_t evicted = 0;  // 因容量淘汰
    uint64_t expired = 0;  // 因过期清除
    uint64_t entries = 0;  // 当前条目数
    uint64_t bytes = 0;    // 当前字节数
  };

  using EvictCallback = std::function<void(const std::string& key, const std::string& value, EvictReason reason)>;

  // default_ttl_ms < 0 返回 kInvalidArg
  static Status Create(const Options& options, std::unique_ptr<ByteCache>* out);
  ~ByteCache();

  ByteCache(const ByteCache&) = delete;
  ByteCache& operator=(const ByteCache&) = delete;

  // 写入。ttl_ms 取 kTtlDefault / kTtlNever / 正数毫秒；其余负数或单条超过 max_bytes 返回 kInvalidArg
  Status Put(std::string_view key, std::string_view value, int64_t ttl_ms = kTtlDefault);

  // 读取（拷贝），命中会刷新 LRU 位置。未命中或已过期返回 kNotFound（message 为空）
  Status Get(std::string_view key, std::string* out);

  // 是否存在且未过期；不刷新 LRU 位置
  bool Contains(std::string_view key) const;

  // 不存在返回 kNotFound
  Status Erase(std::string_view key);
  void Clear();

  // 清除全部过期条目，返回清除条数
  uint64_t PurgeExpired();

  Stats GetStats() const;

  // 设置淘汰回调（空表示取消）
  void SetEvictCallback(EvictCallback fn);

  // 存盘：写临时文件后原子替换。path 为空返回 kInvalidArg，写失败返回 kIo
  Status Save(const std::string& path) const;

  // 读盘并合并到当前缓存（同键覆盖），已过期条目丢弃。
  // 文件不存在返回 kNotFound；文件损坏返回 kFormat 且不改动当前内容
  Status Load(const std::string& path);

  struct Impl;

 private:
  explicit ByteCache(std::unique_ptr<Impl> impl);
  std::unique_ptr<Impl> impl_;
};

}  // namespace common

#endif  // COMMON_CACHE_BYTE_CACHE_H_

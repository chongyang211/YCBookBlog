// ============================================================================
// kv/kv_store.h — common::KvStore 持久化键值存储
//
// 功能：目录下一个追加日志文件 yc_kv.log，每条记录带 CRC32 校验，全部数据常驻
//       内存索引（std::map，按键字节序有序）
// 使用场景：配置、播放记录、曲库索引这类中小规模数据（建议总量在百 MB 以内）
// 可靠性：每次写入后 fflush；需要确保落盘时调用 Sync。打开时如发现尾部有半写
//       或损坏的记录，丢弃该部分并截断文件，同时记 WARN 日志（tag "yc.kv"）。
//       垃圾数据（被覆盖或删除的记录）> 1MB 且超过文件一半时自动整理。
// 并发：所有方法线程安全；同一进程内同一目录只能打开一次（重复打开返回 kState）；
//       不保证多个进程同时打开同一目录的安全
// 限制：键长 1–1024 字节，值长不超过 64MB
// ============================================================================
#ifndef COMMON_KV_KV_STORE_H_
#define COMMON_KV_KV_STORE_H_

#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <string_view>

#include "base/status.h"

namespace common {

class KvStore {
 public:
  static constexpr size_t kMaxKeySize = 1024;
  static constexpr uint64_t kMaxValueSize = 64ull << 20;

  // 遍历回调：返回 false 提前停止
  using Visitor = std::function<bool(const std::string& key, const std::string& value)>;

  // 打开目录（不存在则创建）。dir 为空返回 kInvalidArg；已被本进程打开返回 kState；
  // 文件不是 yc_kv 格式返回 kFormat；读写失败返回 kIo
  static Status Open(const std::string& dir, std::unique_ptr<KvStore>* out);

  // 析构 = Close()（忽略其返回值）
  ~KvStore();

  KvStore(const KvStore&) = delete;
  KvStore& operator=(const KvStore&) = delete;

  Status Put(std::string_view key, std::string_view value);
  // 不存在返回 kNotFound
  Status Get(std::string_view key, std::string* out) const;
  // 不存在返回 kNotFound
  Status Remove(std::string_view key);
  bool Contains(std::string_view key) const;
  int64_t Count() const;

  // 按键的字节序遍历 prefix 开头的条目（空串表示全部）。遍历的是调用时刻的快照，
  // 回调里可以读写本库；回调抛出的异常被吞掉并记日志
  void ForEach(std::string_view prefix, const Visitor& fn) const;

  // 立即整理文件，只保留有效数据
  Status Compact();
  // 强制落盘（fsync）
  Status Sync();
  // fsync 并关闭文件、释放目录占用（幂等）。之后除析构外不应再调用其他方法
  Status Close();

  struct Impl;

 private:
  explicit KvStore(std::unique_ptr<Impl> impl);
  std::unique_ptr<Impl> impl_;
};

}  // namespace common

#endif  // COMMON_KV_KV_STORE_H_

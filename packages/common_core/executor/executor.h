// ============================================================================
// executor/executor.h — common::Executor 任务执行器（串行 / 线程池 / 宿主驱动）
//
// 功能：
//   kSerial：一个后台线程，任务严格按投递顺序执行（适合“免锁的单线程模型”）；
//   kPool  ：多个后台线程并发执行；
//   kManual：没有线程，由宿主在自己的主循环里调用 RunPending 驱动
//            （适合 UI 主线程、无线程的 wasm 环境）。
//   支持延时任务、取消、排队上限。无线程构建（COMMON_HAS_THREADS=0）只支持 kManual。
// 使用场景：需要“把活丢到某个线程上做”的地方；JobScheduler / TopicBus 的投递目标
// 关系：与 thread/ 下的 facility::Thread / ThreadPool 相互独立
//
// 任务所有权：Post 成功后，对每个任务恰好执行以下二者之一：调用 fn，
//   或（任务被取消/执行器关停而未执行时）调用 cleanup。cleanup 可为空。
//   Post 失败时两者都不会被调用。
// 异常：任务抛出的异常被捕获并写一条 ERROR 日志（clog::LogEngine，tag "yc.executor"），
//   不影响执行器；cleanup 抛出的异常同样被吞掉并记日志。
//   资源耗尽时 Create / Post 可能抛出 std::bad_alloc 或 std::system_error。
// ============================================================================
#ifndef COMMON_EXECUTOR_EXECUTOR_H_
#define COMMON_EXECUTOR_EXECUTOR_H_

#include <cstdint>
#include <functional>
#include <memory>
#include <string>

#include "base/status.h"

namespace common {

class Executor {
 public:
  // 数值与 C ABI 的 YC_EXECUTOR_* 一致
  enum class Kind : int32_t { kSerial = 0, kPool = 1, kManual = 2 };

  struct Options {
    Kind kind = Kind::kSerial;
    int threads = 0;          // kPool 线程数，<=0 取 CPU 核数，上限 64；其他类型忽略
    std::string name = "yc";  // 线程名前缀（调试器中可见），空串按 "yc"
    int max_queue = 0;        // 排队任务上限，<=0 不限；满时 Post 返回 kBusy
  };

  using Task = std::function<void()>;

  // kind 非法返回 kInvalidArg；无线程构建下非 kManual 返回 kUnsupported
  static Status Create(const Options& options, std::unique_ptr<Executor>* out);

  // 析构 = Shutdown(true)（若尚未关停）
  ~Executor();

  Executor(const Executor&) = delete;
  Executor& operator=(const Executor&) = delete;

  // 投递任务，尽快执行。fn 为空返回 kInvalidArg；已关停返回 kState；队满返回 kBusy
  Status Post(Task fn, Task cleanup = nullptr);

  // 延时投递。delay_ms <= 0 等同立即；out_task_id 可为 nullptr，用于 Cancel
  Status PostDelayed(int64_t delay_ms, Task fn, Task cleanup = nullptr, uint64_t* out_task_id = nullptr);

  // 取消尚未开始的任务（会调用其 cleanup）。
  // 已开始执行返回 kState；已完成或不存在返回 kNotFound
  Status Cancel(uint64_t task_id);

  // 当前线程是否正在执行本执行器的任务
  bool IsCurrent() const;

  // 仅 kManual：执行已到期的任务，直到没有到期任务或耗时达到 budget_ms
  // （<=0 不限时）。out_count（可为 nullptr）给出本次执行的任务数。
  // 非 kManual 返回 kState
  Status RunPending(int budget_ms, int* out_count = nullptr);

  // 距离下一个任务到期还有多少毫秒：0 表示已有到期任务，-1 表示队列为空
  int64_t NextDueMs() const;

  // 当前排队（未开始）的任务数
  int64_t PendingCount() const;

  // 关停（幂等，仅首次生效）。
  //   drain=true ：先执行完已到期的任务；未到期的延时任务直接丢弃（调用 cleanup）。
  //   drain=false：丢弃全部排队任务（调用 cleanup），正在执行的任务会等其结束。
  // 在本执行器自己的任务里调用也是安全的：立即返回，当前任务结束后线程自行退出。
  // 关停后 Post 返回 kState
  void Shutdown(bool drain);

  struct Impl;

 private:
  explicit Executor(std::shared_ptr<Impl> impl);
  std::shared_ptr<Impl> impl_;
};

}  // namespace common

#endif  // COMMON_EXECUTOR_EXECUTOR_H_

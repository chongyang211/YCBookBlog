// ============================================================================
// scheduler/job_scheduler.h — common::JobScheduler 周期 / 一次性定时任务
//
// 功能：一个计时线程按 (下次时间, 优先级, 序号) 排期，到期后把任务投递到指定
//       common::Executor（未指定时用调度器内部的线程池，最多 4 线程）。
//       支持暂停/恢复、改周期、立即触发、跳过重入、执行统计
// 节拍：按固定频率排期（下次时间 = 上次计划时间 + interval）；已经落后超过
//       一个周期时从当前时间重新排期，不补跑积压的次数
// 资源：任务被移除或调度器销毁后，在该任务不再执行时调用一次 cleanup，
//       调用线程不确定；Add 失败时不会调用 cleanup
// 关系：与 scheduler/periodic_task_scheduler.h 的 sched::PeriodicTaskScheduler
//       （基准 tick + 倍频的单例调度器）相互独立；本类可创建多个实例
// 线程：需要线程支持；无线程构建下 Create 返回 kUnsupported
// ============================================================================
#ifndef COMMON_SCHEDULER_JOB_SCHEDULER_H_
#define COMMON_SCHEDULER_JOB_SCHEDULER_H_

#include <cstdint>
#include <functional>
#include <memory>
#include <string>

#include "base/status.h"

namespace common {

class Executor;

class JobScheduler {
 public:
  struct JobSpec {
    std::string name;             // 任务名，用于日志；空则自动取 "job-<id>"
    int64_t interval_ms = 0;      // 周期；0 表示一次性任务（执行一次后自动移除）
    int64_t delay_ms = -1;        // 首次执行延迟；<0 表示等于 interval_ms
    int priority = 2;             // 同一时刻到期时数值小者先投递
    bool skip_if_running = true;  // 上一次尚未结束时跳过本次
    std::function<void()> fn;     // 必填
    std::function<void()> cleanup;
    Executor* executor = nullptr;  // 执行任务的执行器，nullptr 用内部线程池；需活过调度器
  };

  struct JobStats {
    uint64_t runs = 0;           // 已完成次数
    uint64_t skipped = 0;        // 因上一次未结束而跳过的次数
    uint64_t failures = 0;       // 抛异常或投递失败的次数
    int64_t last_ms = 0;         // 最近一次耗时
    int64_t max_ms = 0;          // 最长耗时
    int64_t total_ms = 0;        // 累计耗时
    int64_t next_due_in_ms = 0;  // 距下次执行的毫秒数，已暂停为 -1
    bool enabled = true;
    int running = 0;             // 当前正在执行的次数
  };

  static Status Create(std::unique_ptr<JobScheduler>* out);

  // 析构：停止计时线程，移除全部任务。内部线程池上正在执行的任务会等其结束；
  // 外部执行器上正在执行的那一次可能在析构返回后才结束（不再访问调度器）
  ~JobScheduler();

  JobScheduler(const JobScheduler&) = delete;
  JobScheduler& operator=(const JobScheduler&) = delete;

  // fn 为空、interval_ms<0、一次性任务 delay_ms<0 返回 kInvalidArg；正在销毁返回 kState
  Status Add(JobSpec spec, uint64_t* out_job_id = nullptr);
  // 返回后该任务不会再开始新的执行；正在进行的那一次会自然结束。不存在返回 kNotFound
  Status Remove(uint64_t job_id);
  // 暂停 / 恢复。恢复后从当前时间起算一个周期再执行
  Status SetEnabled(uint64_t job_id, bool enabled);
  // 修改周期（>0），从当前时间起算
  Status SetInterval(uint64_t job_id, int64_t interval_ms);
  // 立即执行一次（遵守 skip_if_running，正在执行时返回 kBusy），不影响原有排期
  Status Trigger(uint64_t job_id);
  Status GetStats(uint64_t job_id, JobStats* out) const;
  int64_t JobCount() const;

  struct Impl;

 private:
  explicit JobScheduler(std::shared_ptr<Impl> impl);
  std::shared_ptr<Impl> impl_;
};

}  // namespace common

#endif  // COMMON_SCHEDULER_JOB_SCHEDULER_H_

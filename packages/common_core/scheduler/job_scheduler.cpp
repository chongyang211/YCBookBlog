// scheduler/job_scheduler.cpp — common::JobScheduler 实现
//
// 结构：一个计时线程维护按 (下次时间, 优先级, 序号) 排序的队列；到期后把一次
// 执行包装成执行器任务投递出去。每个 Job 用 shared_ptr 管理，投递出去的任务
// 持有 Job 与 Impl 的引用，因此任务移除或调度器销毁时不会出现悬垂指针。
//
// cleanup 时机：Job 被移除后，等“在途执行数”降为 0 时调用一次（由最后一个
// 结束的执行或 Remove 本身调用）。
#include "scheduler/job_scheduler.h"

#include "base/build_config.h"

#if COMMON_HAS_THREADS

#include <algorithm>
#include <condition_variable>
#include <map>
#include <mutex>
#include <thread>
#include <tuple>
#include <vector>

#include "base/platform.h"
#include "executor/executor.h"
#include "log/log_engine.h"

namespace common {

namespace {

struct Job {
  uint64_t id = 0;
  std::string name;
  int64_t interval = 0;
  int priority = 2;
  bool skip_if_running = true;
  std::function<void()> fn;
  std::function<void()> cleanup;
  Executor* executor = nullptr;

  // 以下受调度器锁保护
  bool enabled = true;
  bool removed = false;
  bool cleaned = false;
  int64_t next_due = 0;
  uint64_t seq = 0;
  int inflight = 0;  // 已投递未结束（含排队中）的次数
  int running = 0;   // 正在执行的次数
  uint64_t runs = 0, skipped = 0, failures = 0;
  int64_t last_ms = 0, max_ms = 0, total_ms = 0;
};

using Key = std::tuple<int64_t, int, uint64_t>;  // due, priority, seq

}  // namespace

struct JobScheduler::Impl {
  mutable std::mutex mu;
  std::condition_variable cv;
  std::map<uint64_t, std::shared_ptr<Job>> jobs;
  std::map<Key, std::shared_ptr<Job>> queue;
  uint64_t next_id = 1;
  uint64_t next_seq = 1;
  bool stopping = false;
  std::thread timer;
  std::unique_ptr<Executor> pool;
};

namespace {

using Impl = JobScheduler::Impl;

void ScheduleLocked(Impl& im, const std::shared_ptr<Job>& j) {
  j->seq = im.next_seq++;
  im.queue.emplace(Key(j->next_due, j->priority, j->seq), j);
}

void UnscheduleLocked(Impl& im, const std::shared_ptr<Job>& j) { im.queue.erase(Key(j->next_due, j->priority, j->seq)); }

// 若 job 已移除且没有在途执行，返回 true 表示需要调用 cleanup（调用方锁外调用）
bool TakeCleanupLocked(Job& j) {
  if (j.removed && j.inflight == 0 && !j.cleaned) {
    j.cleaned = true;
    return static_cast<bool>(j.cleanup);
  }
  return false;
}

void DoCleanup(const std::shared_ptr<Job>& j) {
  clog::InvokeCallback("scheduler job cleanup", [&] { j->cleanup(); });
}

void RunOnce(Impl& im, const std::shared_ptr<Job>& j) {
  {
    std::lock_guard<std::mutex> g(im.mu);
    ++j->running;
  }
  const int64_t start = platform::steady_ms();
  bool failed = false;
  try {
    j->fn();
  } catch (const std::exception& e) {
    failed = true;
    clog::LogEngine::Instance().Writef(clog::LogLevel::Error, "yc.scheduler", nullptr, 0, "job '%s' threw: %s",
                                       j->name.c_str(), e.what());
  } catch (...) {
    failed = true;
    clog::LogEngine::Instance().Writef(clog::LogLevel::Error, "yc.scheduler", nullptr, 0,
                                       "job '%s' threw unknown exception", j->name.c_str());
  }
  const int64_t cost = platform::steady_ms() - start;
  bool need_cleanup = false;
  {
    std::lock_guard<std::mutex> g(im.mu);
    --j->running;
    --j->inflight;
    ++j->runs;
    if (failed) ++j->failures;
    j->last_ms = cost;
    j->total_ms += cost;
    if (cost > j->max_ms) j->max_ms = cost;
    need_cleanup = TakeCleanupLocked(*j);
  }
  if (need_cleanup) DoCleanup(j);
}

// 执行器关停或取消导致本次未执行
void DropOnce(Impl& im, const std::shared_ptr<Job>& j) {
  bool need_cleanup = false;
  {
    std::lock_guard<std::mutex> g(im.mu);
    --j->inflight;
    need_cleanup = TakeCleanupLocked(*j);
  }
  if (need_cleanup) DoCleanup(j);
}

// 投递一次执行（调用方持锁）。返回是否投递成功。
bool DispatchLocked(const std::shared_ptr<Impl>& self, const std::shared_ptr<Job>& j) {
  Impl& im = *self;
  if (j->skip_if_running && j->inflight > 0) {
    ++j->skipped;
    return false;
  }
  Executor* ex = j->executor ? j->executor : im.pool.get();
  if (!ex) {
    ++j->failures;
    return false;
  }
  ++j->inflight;
  // 投递不会回调到本调度器，持锁调用是安全的
  bool posted = false;
  try {
    posted = ex->Post([self, j] { RunOnce(*self, j); }, [self, j] { DropOnce(*self, j); }).ok();
  } catch (...) {
    posted = false;
  }
  if (!posted) {
    --j->inflight;
    ++j->failures;
    return false;
  }
  return true;
}

void TimerLoop(std::shared_ptr<Impl> self) {
  Impl* im = self.get();
  platform::set_current_thread_name("yc-sched");
  std::unique_lock<std::mutex> lk(im->mu);
  while (!im->stopping) {
    if (im->queue.empty()) {
      im->cv.wait(lk);
      continue;
    }
    const int64_t now = platform::steady_ms();
    auto it = im->queue.begin();
    const int64_t due = std::get<0>(it->first);
    if (due > now) {
      im->cv.wait_for(lk, std::chrono::milliseconds(due - now));
      continue;
    }
    std::shared_ptr<Job> j = it->second;
    im->queue.erase(it);
    DispatchLocked(self, j);
    if (j->interval > 0) {
      j->next_due += j->interval;
      if (j->next_due <= now) j->next_due = now + j->interval;  // 落后太多：不补跑
      ScheduleLocked(*im, j);
    } else {
      // 一次性任务：执行后移除
      j->removed = true;
      im->jobs.erase(j->id);
      if (TakeCleanupLocked(*j)) {
        lk.unlock();
        DoCleanup(j);
        lk.lock();
      }
    }
  }
}

std::shared_ptr<Job> FindLocked(const Impl& im, uint64_t id) {
  auto it = im.jobs.find(id);
  return it == im.jobs.end() ? nullptr : it->second;
}

}  // namespace

JobScheduler::JobScheduler(std::shared_ptr<Impl> impl) : impl_(std::move(impl)) {}

Status JobScheduler::Create(std::unique_ptr<JobScheduler>* out) {
  if (!out) return MakeError(Errc::kInvalidArg, "out is null");
  out->reset();
  auto im = std::make_shared<Impl>();
  Executor::Options opt;
  opt.kind = Executor::Kind::kPool;
  opt.threads = std::min(4, platform::cpu_count());
  opt.name = "yc-job";
  Status st = Executor::Create(opt, &im->pool);
  if (!st.ok()) return st;
  im->timer = std::thread(TimerLoop, im);
  out->reset(new JobScheduler(std::move(im)));
  return Status::Ok();
}

JobScheduler::~JobScheduler() {
  const std::shared_ptr<Impl> im = std::move(impl_);
  std::vector<std::shared_ptr<Job>> to_clean;
  std::thread timer;
  std::unique_ptr<Executor> pool;
  {
    std::lock_guard<std::mutex> g(im->mu);
    im->stopping = true;
    im->queue.clear();
    for (auto& kv : im->jobs) {
      kv.second->removed = true;
      if (TakeCleanupLocked(*kv.second)) to_clean.push_back(kv.second);
    }
    im->jobs.clear();
    im->cv.notify_all();
    timer = std::move(im->timer);
    pool = std::move(im->pool);
  }
  if (timer.joinable()) timer.join();
  for (auto& j : to_clean) DoCleanup(j);
  // 内部池：丢弃排队中的执行（DropOnce 归还计数并按需 cleanup），等待正在执行的结束。
  // 外部执行器上的执行持有 Impl 引用，结束时自行归还计数并 cleanup。
  if (pool) pool->Shutdown(false);
}

Status JobScheduler::Add(JobSpec spec, uint64_t* out_job_id) {
  if (!spec.fn) return MakeError(Errc::kInvalidArg, "fn is NULL");
  if (spec.interval_ms < 0) return MakeError(Errc::kInvalidArg, "interval_ms < 0");
  if (spec.interval_ms == 0 && spec.delay_ms < 0) return MakeError(Errc::kInvalidArg, "one-shot job needs delay_ms >= 0");
  auto j = std::make_shared<Job>();
  j->name = std::move(spec.name);
  j->interval = spec.interval_ms;
  j->priority = spec.priority;
  j->skip_if_running = spec.skip_if_running;
  j->executor = spec.executor;
  const int64_t delay = spec.delay_ms >= 0 ? spec.delay_ms : spec.interval_ms;
  Impl& im = *impl_;
  std::lock_guard<std::mutex> g(im.mu);
  if (im.stopping) return MakeError(Errc::kState, "scheduler is stopping");
  // 走到这里一定成功：此时才接管回调，失败路径不会触发 cleanup
  j->fn = std::move(spec.fn);
  j->cleanup = std::move(spec.cleanup);
  j->id = im.next_id++;
  if (j->name.empty()) j->name = "job-" + std::to_string(j->id);
  j->next_due = platform::steady_ms() + delay;
  im.jobs.emplace(j->id, j);
  ScheduleLocked(im, j);
  im.cv.notify_all();
  if (out_job_id) *out_job_id = j->id;
  return Status::Ok();
}

Status JobScheduler::Remove(uint64_t job_id) {
  Impl& im = *impl_;
  std::shared_ptr<Job> j;
  bool need_cleanup = false;
  {
    std::lock_guard<std::mutex> g(im.mu);
    j = FindLocked(im, job_id);
    if (!j) return MakeError(Errc::kNotFound, "job %llu not found", static_cast<unsigned long long>(job_id));
    UnscheduleLocked(im, j);
    im.jobs.erase(job_id);
    j->removed = true;
    need_cleanup = TakeCleanupLocked(*j);
  }
  if (need_cleanup) DoCleanup(j);
  return Status::Ok();
}

Status JobScheduler::SetEnabled(uint64_t job_id, bool enabled) {
  Impl& im = *impl_;
  std::lock_guard<std::mutex> g(im.mu);
  auto j = FindLocked(im, job_id);
  if (!j) return MakeError(Errc::kNotFound, "job not found");
  if (enabled == j->enabled) return Status::Ok();
  j->enabled = enabled;
  if (enabled) {
    j->next_due = platform::steady_ms() + (j->interval > 0 ? j->interval : 0);
    ScheduleLocked(im, j);
    im.cv.notify_all();
  } else {
    UnscheduleLocked(im, j);
  }
  return Status::Ok();
}

Status JobScheduler::SetInterval(uint64_t job_id, int64_t interval_ms) {
  if (interval_ms <= 0) return MakeError(Errc::kInvalidArg, "invalid argument");
  Impl& im = *impl_;
  std::lock_guard<std::mutex> g(im.mu);
  auto j = FindLocked(im, job_id);
  if (!j) return MakeError(Errc::kNotFound, "job not found");
  j->interval = interval_ms;
  if (j->enabled) {
    UnscheduleLocked(im, j);
    j->next_due = platform::steady_ms() + interval_ms;
    ScheduleLocked(im, j);
    im.cv.notify_all();
  }
  return Status::Ok();
}

Status JobScheduler::Trigger(uint64_t job_id) {
  Impl& im = *impl_;
  std::lock_guard<std::mutex> g(im.mu);
  auto j = FindLocked(im, job_id);
  if (!j) return MakeError(Errc::kNotFound, "job not found");
  if (!DispatchLocked(impl_, j) && j->skip_if_running && j->inflight > 0)
    return MakeError(Errc::kBusy, "job is running");
  return Status::Ok();
}

Status JobScheduler::GetStats(uint64_t job_id, JobStats* out) const {
  if (!out) return MakeError(Errc::kInvalidArg, "out is NULL");
  const Impl& im = *impl_;
  std::lock_guard<std::mutex> g(im.mu);
  auto j = FindLocked(im, job_id);
  if (!j) return MakeError(Errc::kNotFound, "job not found");
  JobStats st;
  st.runs = j->runs;
  st.skipped = j->skipped;
  st.failures = j->failures;
  st.last_ms = j->last_ms;
  st.max_ms = j->max_ms;
  st.total_ms = j->total_ms;
  st.enabled = j->enabled;
  st.running = j->running;
  if (j->enabled) {
    const int64_t d = j->next_due - platform::steady_ms();
    st.next_due_in_ms = d > 0 ? d : 0;
  } else {
    st.next_due_in_ms = -1;
  }
  *out = st;
  return Status::Ok();
}

int64_t JobScheduler::JobCount() const {
  std::lock_guard<std::mutex> g(impl_->mu);
  return static_cast<int64_t>(impl_->jobs.size());
}

}  // namespace common

#else  // !COMMON_HAS_THREADS

namespace common {

struct JobScheduler::Impl {};

JobScheduler::JobScheduler(std::shared_ptr<Impl> impl) : impl_(std::move(impl)) {}
JobScheduler::~JobScheduler() = default;

Status JobScheduler::Create(std::unique_ptr<JobScheduler>* out) {
  if (out) out->reset();
  return MakeError(Errc::kUnsupported, "threads are disabled in this build");
}
Status JobScheduler::Add(JobSpec, uint64_t*) { return MakeError(Errc::kUnsupported, "threads are disabled in this build"); }
Status JobScheduler::Remove(uint64_t) { return MakeError(Errc::kUnsupported, "threads are disabled in this build"); }
Status JobScheduler::SetEnabled(uint64_t, bool) { return MakeError(Errc::kUnsupported, "threads are disabled in this build"); }
Status JobScheduler::SetInterval(uint64_t, int64_t) {
  return MakeError(Errc::kUnsupported, "threads are disabled in this build");
}
Status JobScheduler::Trigger(uint64_t) { return MakeError(Errc::kUnsupported, "threads are disabled in this build"); }
Status JobScheduler::GetStats(uint64_t, JobStats*) const {
  return MakeError(Errc::kUnsupported, "threads are disabled in this build");
}
int64_t JobScheduler::JobCount() const { return static_cast<int64_t>(Errc::kUnsupported); }

}  // namespace common

#endif  // COMMON_HAS_THREADS

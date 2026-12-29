// scheduler.cpp —— 周期 / 一次性定时任务
//
// 结构：一个计时线程维护按 (下次时间, 优先级, 序号) 排序的队列；到期后把一次
// 执行包装成执行器任务投递出去。每个 Job 用 shared_ptr 管理，投递出去的任务
// 持有一份引用，因此任务移除或调度器销毁时不会出现悬垂指针。
//
// cleanup 时机：Job 被移除后，等“在途执行数”降为 0 时调用一次（由最后一个
// 结束的执行或 remove 本身调用）。
#include <yc/yc_scheduler.h>
#include <yc/yc_log.h>

#include <atomic>
#include <condition_variable>
#include <map>
#include <memory>
#include <mutex>
#include <set>
#include <string>
#include <tuple>

#if YC_HAS_THREADS
#include <thread>
#endif

#include "../internal/platform.h"
#include "../internal/yc_internal.h"

#if YC_HAS_THREADS

namespace {

using namespace yc;

struct Job {
  uint64_t id = 0;
  std::string name;
  int64_t interval = 0;
  int32_t priority = 2;
  bool skip_if_running = true;
  yc_task_fn fn = nullptr;
  void* user = nullptr;
  yc_task_fn cleanup = nullptr;
  yc_executor* executor = nullptr;

  // 以下受调度器锁保护
  bool enabled = true;
  bool removed = false;
  bool cleaned = false;
  int64_t next_due = 0;
  uint64_t seq = 0;
  int32_t inflight = 0;  // 已投递未结束（含排队中）的次数
  int32_t running = 0;   // 正在执行的次数
  uint64_t runs = 0, skipped = 0, failures = 0;
  int64_t last_ms = 0, max_ms = 0, total_ms = 0;
};

using Key = std::tuple<int64_t, int32_t, uint64_t>;  // due, priority, seq

struct Impl {
  ~Impl() {
    if (pool) yc_executor_destroy(pool, 0);
  }
  std::mutex mu;
  std::condition_variable cv;
  std::map<uint64_t, std::shared_ptr<Job>> jobs;
  std::map<Key, std::shared_ptr<Job>> queue;
  uint64_t next_id = 1;
  uint64_t next_seq = 1;
  bool stopping = false;
  std::thread timer;
  yc_executor* pool = nullptr;
};

// 一次执行的上下文。持有 Impl 的引用：任务在外部执行器上晚于 destroy 结束也不会悬垂
struct RunCtx {
  std::shared_ptr<Impl> im;
  std::shared_ptr<Job> job;
};

void schedule_locked(Impl& im, const std::shared_ptr<Job>& j) {
  j->seq = im.next_seq++;
  im.queue.emplace(Key(j->next_due, j->priority, j->seq), j);
}

void unschedule_locked(Impl& im, const std::shared_ptr<Job>& j) {
  im.queue.erase(Key(j->next_due, j->priority, j->seq));
}

// 若 job 已移除且没有在途执行，返回 true 表示需要调用 cleanup（调用方锁外调用）
bool take_cleanup_locked(Job& j) {
  if (j.removed && j.inflight == 0 && !j.cleaned) {
    j.cleaned = true;
    return j.cleanup != nullptr;
  }
  return false;
}

void do_cleanup(const std::shared_ptr<Job>& j) {
  call_host("scheduler job cleanup", [&] { j->cleanup(j->user); });
}

void YC_CALL run_once(void* p) {
  RunCtx* ctx = static_cast<RunCtx*>(p);
  Impl& im = *ctx->im;
  const std::shared_ptr<Job> j = ctx->job;
  {
    std::lock_guard<std::mutex> g(im.mu);
    ++j->running;
  }
  const int64_t start = platform::steady_ms();
  bool failed = false;
  try {
    j->fn(j->user);
  } catch (const std::exception& e) {
    failed = true;
    yc_log_writef(YC_LOG_ERROR, "yc.scheduler", nullptr, 0, "job '%s' threw: %s", j->name.c_str(), e.what());
  } catch (...) {
    failed = true;
    yc_log_writef(YC_LOG_ERROR, "yc.scheduler", nullptr, 0, "job '%s' threw unknown exception", j->name.c_str());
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
    need_cleanup = take_cleanup_locked(*j);
  }
  if (need_cleanup) do_cleanup(j);
}

void YC_CALL drop_once(void* p) {
  // 执行器销毁或取消导致本次未执行
  RunCtx* ctx = static_cast<RunCtx*>(p);
  Impl& im = *ctx->im;
  bool need_cleanup = false;
  {
    std::lock_guard<std::mutex> g(im.mu);
    --ctx->job->inflight;
    need_cleanup = take_cleanup_locked(*ctx->job);
  }
  if (need_cleanup) do_cleanup(ctx->job);
  delete ctx;
}

void YC_CALL run_and_free(void* p) {
  run_once(p);
  delete static_cast<RunCtx*>(p);
}

// 投递一次执行（调用方持锁）。返回是否投递成功。
bool dispatch_locked(const std::shared_ptr<Impl>& self, const std::shared_ptr<Job>& j) {
  Impl& im = *self;
  if (j->skip_if_running && j->inflight > 0) {
    ++j->skipped;
    return false;
  }
  auto* ctx = new RunCtx{self, j};
  ++j->inflight;
  yc_executor* ex = j->executor ? j->executor : im.pool;
  // 投递不会回调到本调度器，持锁调用是安全的
  if (yc_executor_post(ex, run_and_free, ctx, drop_once) != YC_OK) {
    --j->inflight;
    ++j->failures;
    delete ctx;
    return false;
  }
  return true;
}

void timer_loop(std::shared_ptr<Impl> self) {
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
    dispatch_locked(self, j);
    if (j->interval > 0) {
      j->next_due += j->interval;
      if (j->next_due <= now) j->next_due = now + j->interval;  // 落后太多：不补跑
      schedule_locked(*im, j);
    } else {
      // 一次性任务：执行后移除
      j->removed = true;
      im->jobs.erase(j->id);
      if (take_cleanup_locked(*j)) {
        lk.unlock();
        do_cleanup(j);
        lk.lock();
      }
    }
  }
}

struct Handle {
  std::shared_ptr<Impl> impl;
};

Impl* get(yc_scheduler* s) { return s ? reinterpret_cast<Handle*>(s)->impl.get() : nullptr; }
const std::shared_ptr<Impl>& get_shared(yc_scheduler* s) { return reinterpret_cast<Handle*>(s)->impl; }

std::shared_ptr<Job> find_locked(Impl& im, uint64_t id) {
  auto it = im.jobs.find(id);
  return it == im.jobs.end() ? nullptr : it->second;
}

}  // namespace

#endif  // YC_HAS_THREADS

extern "C" {

YC_API void YC_CALL yc_job_spec_init(yc_job_spec* spec) {
  if (!spec) return;
  std::memset(spec, 0, sizeof(*spec));
  spec->struct_size = sizeof(*spec);
  spec->delay_ms = -1;
  spec->priority = 2;
  spec->skip_if_running = 1;
}

#if YC_HAS_THREADS

YC_API int32_t YC_CALL yc_scheduler_create(yc_scheduler** out) {
  return guarded("yc_scheduler_create", [&]() -> int32_t {
    if (!out) return set_error(YC_E_INVALID_ARG, "yc_scheduler_create: out is NULL");
    *out = nullptr;
    auto im = std::make_shared<Impl>();
    yc_executor_config cfg;
    yc_executor_config_init(&cfg);
    cfg.kind = YC_EXECUTOR_POOL;
    cfg.threads = std::min(4, platform::cpu_count());
    cfg.name = "yc-job";
    const int32_t rc = yc_executor_create(&cfg, &im->pool);
    if (rc != YC_OK) return rc;
    im->timer = std::thread(timer_loop, im);
    *out = reinterpret_cast<yc_scheduler*>(new Handle{im});
    return YC_OK;
  });
}

YC_API int32_t YC_CALL yc_scheduler_add(yc_scheduler* s, const yc_job_spec* in, uint64_t* out_job_id) {
  return guarded("yc_scheduler_add", [&]() -> int32_t {
    Impl* im = get(s);
    if (!im || !in) return set_error(YC_E_INVALID_ARG, "yc_scheduler_add: invalid argument");
    yc_job_spec spec;
    yc_job_spec_init(&spec);
    const int32_t rc = read_config(in, &spec, sizeof(yc_job_spec), "yc_scheduler_add");
    if (rc != YC_OK) return rc;
    if (!spec.fn) return set_error(YC_E_INVALID_ARG, "yc_scheduler_add: fn is NULL");
    if (spec.interval_ms < 0) return set_error(YC_E_INVALID_ARG, "yc_scheduler_add: interval_ms < 0");
    if (spec.interval_ms == 0 && spec.delay_ms < 0)
      return set_error(YC_E_INVALID_ARG, "yc_scheduler_add: one-shot job needs delay_ms >= 0");
    auto j = std::make_shared<Job>();
    j->name = spec.name ? spec.name : "";
    j->interval = spec.interval_ms;
    j->priority = spec.priority;
    j->skip_if_running = spec.skip_if_running != 0;
    j->fn = spec.fn;
    j->user = spec.user;
    j->cleanup = spec.cleanup;
    j->executor = spec.executor;
    const int64_t delay = spec.delay_ms >= 0 ? spec.delay_ms : spec.interval_ms;
    std::lock_guard<std::mutex> g(im->mu);
    if (im->stopping) return set_error(YC_E_STATE, "yc_scheduler_add: scheduler is stopping");
    j->id = im->next_id++;
    if (j->name.empty()) j->name = "job-" + std::to_string(j->id);
    j->next_due = platform::steady_ms() + delay;
    im->jobs.emplace(j->id, j);
    schedule_locked(*im, j);
    im->cv.notify_all();
    if (out_job_id) *out_job_id = j->id;
    return YC_OK;
  });
}

YC_API int32_t YC_CALL yc_scheduler_remove(yc_scheduler* s, uint64_t job_id) {
  return guarded("yc_scheduler_remove", [&]() -> int32_t {
    Impl* im = get(s);
    if (!im) return set_error(YC_E_INVALID_ARG, "yc_scheduler_remove: scheduler is NULL");
    std::shared_ptr<Job> j;
    bool need_cleanup = false;
    {
      std::lock_guard<std::mutex> g(im->mu);
      j = find_locked(*im, job_id);
      if (!j) return set_error(YC_E_NOT_FOUND, "yc_scheduler_remove: job %llu not found", static_cast<unsigned long long>(job_id));
      unschedule_locked(*im, j);
      im->jobs.erase(job_id);
      j->removed = true;
      need_cleanup = take_cleanup_locked(*j);
    }
    if (need_cleanup) do_cleanup(j);
    return YC_OK;
  });
}

YC_API int32_t YC_CALL yc_scheduler_set_enabled(yc_scheduler* s, uint64_t job_id, int32_t enabled) {
  return guarded("yc_scheduler_set_enabled", [&]() -> int32_t {
    Impl* im = get(s);
    if (!im) return set_error(YC_E_INVALID_ARG, "yc_scheduler_set_enabled: scheduler is NULL");
    std::lock_guard<std::mutex> g(im->mu);
    auto j = find_locked(*im, job_id);
    if (!j) return set_error(YC_E_NOT_FOUND, "yc_scheduler_set_enabled: job not found");
    const bool want = enabled != 0;
    if (want == j->enabled) return YC_OK;
    j->enabled = want;
    if (want) {
      j->next_due = platform::steady_ms() + (j->interval > 0 ? j->interval : 0);
      schedule_locked(*im, j);
      im->cv.notify_all();
    } else {
      unschedule_locked(*im, j);
    }
    return YC_OK;
  });
}

YC_API int32_t YC_CALL yc_scheduler_set_interval(yc_scheduler* s, uint64_t job_id, int64_t interval_ms) {
  return guarded("yc_scheduler_set_interval", [&]() -> int32_t {
    Impl* im = get(s);
    if (!im || interval_ms <= 0) return set_error(YC_E_INVALID_ARG, "yc_scheduler_set_interval: invalid argument");
    std::lock_guard<std::mutex> g(im->mu);
    auto j = find_locked(*im, job_id);
    if (!j) return set_error(YC_E_NOT_FOUND, "yc_scheduler_set_interval: job not found");
    j->interval = interval_ms;
    if (j->enabled) {
      unschedule_locked(*im, j);
      j->next_due = platform::steady_ms() + interval_ms;
      schedule_locked(*im, j);
      im->cv.notify_all();
    }
    return YC_OK;
  });
}

YC_API int32_t YC_CALL yc_scheduler_trigger(yc_scheduler* s, uint64_t job_id) {
  return guarded("yc_scheduler_trigger", [&]() -> int32_t {
    Impl* im = get(s);
    if (!im) return set_error(YC_E_INVALID_ARG, "yc_scheduler_trigger: scheduler is NULL");
    std::lock_guard<std::mutex> g(im->mu);
    auto j = find_locked(*im, job_id);
    if (!j) return set_error(YC_E_NOT_FOUND, "yc_scheduler_trigger: job not found");
    if (!dispatch_locked(get_shared(s), j) && j->skip_if_running && j->inflight > 0)
      return set_error(YC_E_BUSY, "yc_scheduler_trigger: job is running");
    return YC_OK;
  });
}

YC_API int32_t YC_CALL yc_scheduler_get_stats(yc_scheduler* s, uint64_t job_id, yc_job_stats* out) {
  return guarded("yc_scheduler_get_stats", [&]() -> int32_t {
    Impl* im = get(s);
    if (!im) return set_error(YC_E_INVALID_ARG, "yc_scheduler_get_stats: scheduler is NULL");
    yc_job_stats st{};
    {
      std::lock_guard<std::mutex> g(im->mu);
      auto j = find_locked(*im, job_id);
      if (!j) return set_error(YC_E_NOT_FOUND, "yc_scheduler_get_stats: job not found");
      st.runs = j->runs;
      st.skipped = j->skipped;
      st.failures = j->failures;
      st.last_ms = j->last_ms;
      st.max_ms = j->max_ms;
      st.total_ms = j->total_ms;
      st.enabled = j->enabled ? 1 : 0;
      st.running = j->running;
      if (j->enabled) {
        const int64_t d = j->next_due - platform::steady_ms();
        st.next_due_in_ms = d > 0 ? d : 0;
      } else {
        st.next_due_in_ms = -1;
      }
    }
    return write_out(st, out, offsetof(yc_job_stats, enabled), "yc_scheduler_get_stats");
  });
}

YC_API int64_t YC_CALL yc_scheduler_job_count(yc_scheduler* s) {
  Impl* im = get(s);
  if (!im) return set_error(YC_E_INVALID_ARG, "yc_scheduler_job_count: scheduler is NULL");
  std::lock_guard<std::mutex> g(im->mu);
  return static_cast<int64_t>(im->jobs.size());
}

YC_API void YC_CALL yc_scheduler_destroy(yc_scheduler* s) {
  if (!s) return;
  guarded_void("yc_scheduler_destroy", [&] {
    auto* h = reinterpret_cast<Handle*>(s);
    std::shared_ptr<Impl> im = std::move(h->impl);
    delete h;
    std::vector<std::shared_ptr<Job>> to_clean;
    std::thread timer;
    yc_executor* pool = nullptr;
    {
      std::lock_guard<std::mutex> g(im->mu);
      im->stopping = true;
      im->queue.clear();
      for (auto& kv : im->jobs) {
        kv.second->removed = true;
        if (take_cleanup_locked(*kv.second)) to_clean.push_back(kv.second);
      }
      im->jobs.clear();
      im->cv.notify_all();
      timer = std::move(im->timer);
      pool = im->pool;
      im->pool = nullptr;
    }
    if (timer.joinable()) timer.join();
    for (auto& j : to_clean) do_cleanup(j);
    // 内部池：丢弃排队中的执行（drop_once 归还计数并按需 cleanup），等待正在执行的结束。
    // 外部执行器上的执行持有 Impl 引用，结束时自行归还计数并 cleanup。
    yc_executor_destroy(pool, 0);
  });
}

#else  // !YC_HAS_THREADS

YC_API int32_t YC_CALL yc_scheduler_create(yc_scheduler** out) {
  if (out) *out = nullptr;
  return yc::set_error(YC_E_UNSUPPORTED, "yc_scheduler_create: threads are disabled in this build");
}
YC_API int32_t YC_CALL yc_scheduler_add(yc_scheduler*, const yc_job_spec*, uint64_t*) { return YC_E_UNSUPPORTED; }
YC_API int32_t YC_CALL yc_scheduler_remove(yc_scheduler*, uint64_t) { return YC_E_UNSUPPORTED; }
YC_API int32_t YC_CALL yc_scheduler_set_enabled(yc_scheduler*, uint64_t, int32_t) { return YC_E_UNSUPPORTED; }
YC_API int32_t YC_CALL yc_scheduler_set_interval(yc_scheduler*, uint64_t, int64_t) { return YC_E_UNSUPPORTED; }
YC_API int32_t YC_CALL yc_scheduler_trigger(yc_scheduler*, uint64_t) { return YC_E_UNSUPPORTED; }
YC_API int32_t YC_CALL yc_scheduler_get_stats(yc_scheduler*, uint64_t, yc_job_stats*) { return YC_E_UNSUPPORTED; }
YC_API int64_t YC_CALL yc_scheduler_job_count(yc_scheduler*) { return YC_E_UNSUPPORTED; }
YC_API void YC_CALL yc_scheduler_destroy(yc_scheduler*) {}

#endif

}  // extern "C"

// executor.cpp —— 串行 / 线程池 / 宿主驱动 三种执行器
//
// 数据结构：
//   tasks  : id → Task（全部排队任务）
//   order  : (due, seq, id) 有序集合，队首即下一个应执行的任务
//   running: 正在执行的任务 id（用于 cancel 返回 YC_E_STATE）
//
// 生命周期：句柄 yc_executor 只持有 shared_ptr<Impl>；每个工作线程也持有一份。
// destroy 在本执行器线程内调用时无法 join 自己，于是把线程 detach，
// 工作线程处理完当前任务后自行退出，Impl 随最后一个引用释放。
#include <yc/yc_executor.h>
#include <yc/yc_log.h>

#include <algorithm>
#include <condition_variable>
#include <memory>
#include <mutex>
#include <set>
#include <string>
#include <tuple>
#include <unordered_map>
#include <unordered_set>
#include <vector>

#if YC_HAS_THREADS
#include <thread>
#endif

#include "../internal/platform.h"
#include "../internal/yc_internal.h"

namespace {

using namespace yc;

struct Task {
  uint64_t id = 0;
  int64_t due = 0;
  uint64_t seq = 0;
  yc_task_fn fn = nullptr;
  void* user = nullptr;
  yc_task_fn cleanup = nullptr;
};

using OrderKey = std::tuple<int64_t, uint64_t, uint64_t>;  // due, seq, id

struct Impl : std::enable_shared_from_this<Impl> {
  int32_t kind = YC_EXECUTOR_SERIAL;
  std::string name;
  int32_t max_queue = 0;

  std::mutex mu;
  std::condition_variable cv;
  std::unordered_map<uint64_t, Task> tasks;
  std::set<OrderKey> order;
  std::unordered_set<uint64_t> running;
  uint64_t next_id = 1;
  uint64_t next_seq = 1;
  bool stopping = false;
#if YC_HAS_THREADS
  std::vector<std::thread> threads;
#endif
};

thread_local const Impl* t_current = nullptr;

void run_task(const Task& t) {
  try {
    t.fn(t.user);
  } catch (const std::exception& e) {
    yc_log_writef(YC_LOG_ERROR, "yc.executor", nullptr, 0, "task threw exception: %s", e.what());
  } catch (...) {
    yc_log_write(YC_LOG_ERROR, "yc.executor", nullptr, 0, "task threw unknown exception");
  }
}

void run_cleanup(const Task& t) {
  if (!t.cleanup) return;
  call_host("executor task cleanup", [&] { t.cleanup(t.user); });
}

// 取出一个已到期任务（调用方持锁）。没有返回 false。
bool pop_due_locked(Impl& im, int64_t now, Task* out) {
  if (im.order.empty()) return false;
  const OrderKey& k = *im.order.begin();
  if (std::get<0>(k) > now) return false;
  const uint64_t id = std::get<2>(k);
  im.order.erase(im.order.begin());
  auto it = im.tasks.find(id);
  *out = it->second;
  im.tasks.erase(it);
  im.running.insert(id);
  return true;
}

#if YC_HAS_THREADS
void worker_loop(std::shared_ptr<Impl> self, int index) {
  Impl& im = *self;
  platform::set_current_thread_name(im.kind == YC_EXECUTOR_POOL ? im.name + "-" + std::to_string(index) : im.name);
  t_current = &im;
  std::unique_lock<std::mutex> lk(im.mu);
  for (;;) {
    const int64_t now = platform::steady_ms();
    Task t;
    if (pop_due_locked(im, now, &t)) {
      lk.unlock();
      run_task(t);
      lk.lock();
      im.running.erase(t.id);
      continue;
    }
    if (im.stopping) break;  // destroy 时已把不该执行的任务移走，剩下的全部执行完才退出
    if (im.order.empty()) {
      im.cv.wait(lk);
    } else {
      const int64_t wait = std::get<0>(*im.order.begin()) - now;
      im.cv.wait_for(lk, std::chrono::milliseconds(wait > 0 ? wait : 0));
    }
  }
  t_current = nullptr;
}
#endif

struct Handle {
  std::shared_ptr<Impl> impl;
};

Impl* get(yc_executor* ex) { return ex ? reinterpret_cast<Handle*>(ex)->impl.get() : nullptr; }

int32_t post_impl(yc_executor* ex, int64_t delay_ms, yc_task_fn fn, void* user, yc_task_fn cleanup,
                  uint64_t* out_id, const char* where) {
  Impl* im = get(ex);
  if (!im || !fn) return set_error(YC_E_INVALID_ARG, "%s: invalid argument", where);
  std::lock_guard<std::mutex> g(im->mu);
  if (im->stopping) return set_error(YC_E_STATE, "%s: executor is being destroyed", where);
  if (im->max_queue > 0 && static_cast<int64_t>(im->tasks.size()) >= im->max_queue)
    return set_error(YC_E_BUSY, "%s: queue full (%d)", where, im->max_queue);
  Task t;
  t.id = im->next_id++;
  t.seq = im->next_seq++;
  t.due = platform::steady_ms() + (delay_ms > 0 ? delay_ms : 0);
  t.fn = fn;
  t.user = user;
  t.cleanup = cleanup;
  im->order.insert(OrderKey(t.due, t.seq, t.id));
  im->tasks.emplace(t.id, t);
  if (out_id) *out_id = t.id;
  im->cv.notify_one();
  return YC_OK;
}

}  // namespace

extern "C" {

YC_API void YC_CALL yc_executor_config_init(yc_executor_config* cfg) {
  if (!cfg) return;
  std::memset(cfg, 0, sizeof(*cfg));
  cfg->struct_size = sizeof(*cfg);
  cfg->kind = YC_EXECUTOR_SERIAL;
  cfg->threads = 0;
  cfg->name = nullptr;
  cfg->max_queue = 0;
}

YC_API int32_t YC_CALL yc_executor_create(const yc_executor_config* in, yc_executor** out) {
  return guarded("yc_executor_create", [&]() -> int32_t {
    if (!out) return set_error(YC_E_INVALID_ARG, "yc_executor_create: out is NULL");
    *out = nullptr;
    yc_executor_config cfg;
    yc_executor_config_init(&cfg);
    const int32_t rc = read_config(in, &cfg, sizeof(yc_executor_config), "yc_executor_create");
    if (rc != YC_OK) return rc;
    if (cfg.kind != YC_EXECUTOR_SERIAL && cfg.kind != YC_EXECUTOR_POOL && cfg.kind != YC_EXECUTOR_MANUAL)
      return set_error(YC_E_INVALID_ARG, "yc_executor_create: unknown kind %d", cfg.kind);
#if !YC_HAS_THREADS
    if (cfg.kind != YC_EXECUTOR_MANUAL)
      return set_error(YC_E_UNSUPPORTED, "yc_executor_create: threads are disabled in this build");
#endif
    auto im = std::make_shared<Impl>();
    im->kind = cfg.kind;
    im->name = cfg.name && *cfg.name ? cfg.name : "yc";
    im->max_queue = cfg.max_queue > 0 ? cfg.max_queue : 0;
    auto* h = new Handle{im};
#if YC_HAS_THREADS
    int n = 0;
    if (cfg.kind == YC_EXECUTOR_SERIAL) n = 1;
    if (cfg.kind == YC_EXECUTOR_POOL) n = std::min(64, cfg.threads > 0 ? cfg.threads : platform::cpu_count());
    try {
      for (int i = 0; i < n; ++i) im->threads.emplace_back(worker_loop, im, i);
    } catch (...) {
      yc_executor_destroy(reinterpret_cast<yc_executor*>(h), 0);
      throw;
    }
#endif
    *out = reinterpret_cast<yc_executor*>(h);
    return YC_OK;
  });
}

YC_API int32_t YC_CALL yc_executor_post(yc_executor* ex, yc_task_fn fn, void* user, yc_task_fn cleanup) {
  return guarded("yc_executor_post", [&] { return post_impl(ex, 0, fn, user, cleanup, nullptr, "yc_executor_post"); });
}

YC_API int32_t YC_CALL yc_executor_post_delayed(yc_executor* ex, int64_t delay_ms, yc_task_fn fn, void* user,
                                                yc_task_fn cleanup, uint64_t* out_task_id) {
  return guarded("yc_executor_post_delayed", [&] {
    return post_impl(ex, delay_ms, fn, user, cleanup, out_task_id, "yc_executor_post_delayed");
  });
}

YC_API int32_t YC_CALL yc_executor_cancel(yc_executor* ex, uint64_t task_id) {
  return guarded("yc_executor_cancel", [&]() -> int32_t {
    Impl* im = get(ex);
    if (!im) return set_error(YC_E_INVALID_ARG, "yc_executor_cancel: executor is NULL");
    Task t;
    {
      std::lock_guard<std::mutex> g(im->mu);
      auto it = im->tasks.find(task_id);
      if (it == im->tasks.end()) {
        if (im->running.count(task_id)) return set_error(YC_E_STATE, "yc_executor_cancel: task is running");
        return set_error(YC_E_NOT_FOUND, "yc_executor_cancel: task %llu not found", static_cast<unsigned long long>(task_id));
      }
      t = it->second;
      im->order.erase(OrderKey(t.due, t.seq, t.id));
      im->tasks.erase(it);
    }
    run_cleanup(t);
    return YC_OK;
  });
}

YC_API int32_t YC_CALL yc_executor_is_current(yc_executor* ex) {
  Impl* im = get(ex);
  if (!im) return set_error(YC_E_INVALID_ARG, "yc_executor_is_current: executor is NULL");
  return t_current == im ? 1 : 0;
}

YC_API int32_t YC_CALL yc_executor_run_pending(yc_executor* ex, int32_t budget_ms) {
  return guarded("yc_executor_run_pending", [&]() -> int32_t {
    Impl* im = get(ex);
    if (!im) return set_error(YC_E_INVALID_ARG, "yc_executor_run_pending: executor is NULL");
    if (im->kind != YC_EXECUTOR_MANUAL)
      return set_error(YC_E_STATE, "yc_executor_run_pending: only MANUAL executors can be driven");
    const int64_t start = platform::steady_ms();
    int32_t count = 0;
    const Impl* prev = t_current;
    t_current = im;
    for (;;) {
      Task t;
      {
        std::lock_guard<std::mutex> g(im->mu);
        if (!pop_due_locked(*im, platform::steady_ms(), &t)) break;
      }
      run_task(t);
      {
        std::lock_guard<std::mutex> g(im->mu);
        im->running.erase(t.id);
      }
      ++count;
      if (budget_ms > 0 && platform::steady_ms() - start >= budget_ms) break;
    }
    t_current = prev;
    return count;
  });
}

YC_API int64_t YC_CALL yc_executor_next_due_ms(yc_executor* ex) {
  Impl* im = get(ex);
  if (!im) return set_error(YC_E_INVALID_ARG, "yc_executor_next_due_ms: executor is NULL");
  std::lock_guard<std::mutex> g(im->mu);
  if (im->order.empty()) return -1;
  const int64_t d = std::get<0>(*im->order.begin()) - platform::steady_ms();
  return d > 0 ? d : 0;
}

YC_API int64_t YC_CALL yc_executor_pending_count(yc_executor* ex) {
  Impl* im = get(ex);
  if (!im) return set_error(YC_E_INVALID_ARG, "yc_executor_pending_count: executor is NULL");
  std::lock_guard<std::mutex> g(im->mu);
  return static_cast<int64_t>(im->tasks.size());
}

YC_API void YC_CALL yc_executor_destroy(yc_executor* ex, int32_t drain) {
  if (!ex) return;
  guarded_void("yc_executor_destroy", [&] {
    auto* h = reinterpret_cast<Handle*>(ex);
    std::shared_ptr<Impl> im = std::move(h->impl);
    delete h;

    std::vector<Task> dropped;
    {
      std::lock_guard<std::mutex> g(im->mu);
      im->stopping = true;
      const int64_t now = platform::steady_ms();
      for (auto it = im->order.begin(); it != im->order.end();) {
        if (!drain || std::get<0>(*it) > now) {
          const uint64_t id = std::get<2>(*it);
          auto t = im->tasks.find(id);
          dropped.push_back(t->second);
          im->tasks.erase(t);
          it = im->order.erase(it);
        } else {
          ++it;
        }
      }
      im->cv.notify_all();
    }
    for (const Task& t : dropped) run_cleanup(t);

    if (im->kind == YC_EXECUTOR_MANUAL) {
      // 宿主驱动：在调用线程执行完剩余的到期任务
      if (drain) {
        const Impl* prev = t_current;
        t_current = im.get();
        for (;;) {
          Task t;
          {
            std::lock_guard<std::mutex> g(im->mu);
            if (!pop_due_locked(*im, INT64_MAX, &t)) break;
          }
          run_task(t);
          std::lock_guard<std::mutex> g(im->mu);
          im->running.erase(t.id);
        }
        t_current = prev;
      }
      return;
    }
#if YC_HAS_THREADS
    std::vector<std::thread> threads;
    {
      std::lock_guard<std::mutex> g(im->mu);
      threads.swap(im->threads);
    }
    for (auto& th : threads) {
      if (th.get_id() == std::this_thread::get_id()) {
        th.detach();  // 在本执行器任务里销毁：不能 join 自己，当前任务结束后线程自行退出
      } else if (th.joinable()) {
        th.join();
      }
    }
#endif
  });
}

}  // extern "C"

// executor/executor.cpp — common::Executor 实现
//
// 数据结构：
//   tasks  : id → Task（全部排队任务）
//   order  : (due, seq, id) 有序集合，队首即下一个应执行的任务
//   running: 正在执行的任务 id（用于 Cancel 返回 kState）
//
// 生命周期：Executor 壳只持有 shared_ptr<Impl>；每个工作线程也持有一份。
// Shutdown 在本执行器线程内调用时无法 join 自己，于是把线程 detach，
// 工作线程处理完当前任务后自行退出，Impl 随最后一个引用释放。
#include "executor/executor.h"

#include <algorithm>
#include <climits>
#include <condition_variable>
#include <mutex>
#include <set>
#include <tuple>
#include <unordered_map>
#include <unordered_set>
#include <vector>

#include "base/build_config.h"
#include "base/platform.h"
#include "log/log_engine.h"

#if COMMON_HAS_THREADS
#include <thread>
#endif

namespace common {

namespace {

struct TaskItem {
  uint64_t id = 0;
  int64_t due = 0;
  uint64_t seq = 0;
  Executor::Task fn;
  Executor::Task cleanup;
};

using OrderKey = std::tuple<int64_t, uint64_t, uint64_t>;  // due, seq, id

}  // namespace

struct Executor::Impl {
  Kind kind = Kind::kSerial;
  std::string name;
  int max_queue = 0;

  mutable std::mutex mu;
  std::condition_variable cv;
  std::unordered_map<uint64_t, TaskItem> tasks;
  std::set<OrderKey> order;
  std::unordered_set<uint64_t> running;
  uint64_t next_id = 1;
  uint64_t next_seq = 1;
  bool stopping = false;
#if COMMON_HAS_THREADS
  std::vector<std::thread> threads;
#endif
};

namespace {

thread_local const Executor::Impl* t_current = nullptr;

void RunTask(const TaskItem& t) {
  try {
    t.fn();
  } catch (const std::exception& e) {
    clog::LogEngine::Instance().Writef(clog::LogLevel::Error, "yc.executor", nullptr, 0, "task threw exception: %s",
                                       e.what());
  } catch (...) {
    clog::LogEngine::Instance().Write(clog::LogLevel::Error, "yc.executor", nullptr, 0, "task threw unknown exception");
  }
}

void RunCleanup(const TaskItem& t) {
  if (!t.cleanup) return;
  clog::InvokeCallback("executor task cleanup", [&] { t.cleanup(); });
}

// 取出一个已到期任务（调用方持锁）。没有返回 false。
bool PopDueLocked(Executor::Impl& im, int64_t now, TaskItem* out) {
  if (im.order.empty()) return false;
  const OrderKey& k = *im.order.begin();
  if (std::get<0>(k) > now) return false;
  const uint64_t id = std::get<2>(k);
  im.order.erase(im.order.begin());
  auto it = im.tasks.find(id);
  *out = std::move(it->second);
  im.tasks.erase(it);
  im.running.insert(id);
  return true;
}

#if COMMON_HAS_THREADS
void WorkerLoop(std::shared_ptr<Executor::Impl> self, int index) {
  Executor::Impl& im = *self;
  platform::set_current_thread_name(im.kind == Executor::Kind::kPool ? im.name + "-" + std::to_string(index) : im.name);
  t_current = &im;
  std::unique_lock<std::mutex> lk(im.mu);
  for (;;) {
    const int64_t now = platform::steady_ms();
    TaskItem t;
    if (PopDueLocked(im, now, &t)) {
      lk.unlock();
      RunTask(t);
      const uint64_t id = t.id;
      t = TaskItem();  // 在锁外释放任务捕获的资源
      lk.lock();
      im.running.erase(id);
      continue;
    }
    if (im.stopping) break;  // 关停时已把不该执行的任务移走，剩下的全部执行完才退出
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

}  // namespace

Executor::Executor(std::shared_ptr<Impl> impl) : impl_(std::move(impl)) {}

Executor::~Executor() { Shutdown(true); }

Status Executor::Create(const Options& options, std::unique_ptr<Executor>* out) {
  if (!out) return MakeError(Errc::kInvalidArg, "out is null");
  out->reset();
  if (options.kind != Kind::kSerial && options.kind != Kind::kPool && options.kind != Kind::kManual)
    return MakeError(Errc::kInvalidArg, "unknown kind %d", static_cast<int>(options.kind));
#if !COMMON_HAS_THREADS
  if (options.kind != Kind::kManual) return MakeError(Errc::kUnsupported, "threads are disabled in this build");
#endif
  auto im = std::make_shared<Impl>();
  im->kind = options.kind;
  im->name = options.name.empty() ? "yc" : options.name;
  im->max_queue = options.max_queue > 0 ? options.max_queue : 0;
  std::unique_ptr<Executor> ex(new Executor(im));
#if COMMON_HAS_THREADS
  int n = 0;
  if (options.kind == Kind::kSerial) n = 1;
  if (options.kind == Kind::kPool) n = std::min(64, options.threads > 0 ? options.threads : platform::cpu_count());
  try {
    for (int i = 0; i < n; ++i) im->threads.emplace_back(WorkerLoop, im, i);
  } catch (...) {
    ex->Shutdown(false);
    throw;
  }
#endif
  *out = std::move(ex);
  return Status::Ok();
}

Status Executor::Post(Task fn, Task cleanup) { return PostDelayed(0, std::move(fn), std::move(cleanup), nullptr); }

Status Executor::PostDelayed(int64_t delay_ms, Task fn, Task cleanup, uint64_t* out_task_id) {
  if (!fn) return MakeError(Errc::kInvalidArg, "invalid argument");
  Impl& im = *impl_;
  std::lock_guard<std::mutex> g(im.mu);
  if (im.stopping) return MakeError(Errc::kState, "executor is being destroyed");
  if (im.max_queue > 0 && static_cast<int64_t>(im.tasks.size()) >= im.max_queue)
    return MakeError(Errc::kBusy, "queue full (%d)", im.max_queue);
  TaskItem t;
  t.id = im.next_id++;
  t.seq = im.next_seq++;
  t.due = platform::steady_ms() + (delay_ms > 0 ? delay_ms : 0);
  t.fn = std::move(fn);
  t.cleanup = std::move(cleanup);
  const uint64_t id = t.id;
  im.order.insert(OrderKey(t.due, t.seq, t.id));
  im.tasks.emplace(id, std::move(t));
  if (out_task_id) *out_task_id = id;
  im.cv.notify_one();
  return Status::Ok();
}

Status Executor::Cancel(uint64_t task_id) {
  Impl& im = *impl_;
  TaskItem t;
  {
    std::lock_guard<std::mutex> g(im.mu);
    auto it = im.tasks.find(task_id);
    if (it == im.tasks.end()) {
      if (im.running.count(task_id)) return MakeError(Errc::kState, "task is running");
      return MakeError(Errc::kNotFound, "task %llu not found", static_cast<unsigned long long>(task_id));
    }
    t = std::move(it->second);
    im.order.erase(OrderKey(t.due, t.seq, t.id));
    im.tasks.erase(it);
  }
  RunCleanup(t);
  return Status::Ok();
}

bool Executor::IsCurrent() const { return t_current == impl_.get(); }

Status Executor::RunPending(int budget_ms, int* out_count) {
  if (out_count) *out_count = 0;
  Impl& im = *impl_;
  if (im.kind != Kind::kManual) return MakeError(Errc::kState, "only MANUAL executors can be driven");
  // 任务里可能销毁本执行器：持有一份引用，保证 Impl 活到本函数结束
  const std::shared_ptr<Impl> keep = impl_;
  const int64_t start = platform::steady_ms();
  int count = 0;
  const Impl* prev = t_current;
  t_current = &im;
  for (;;) {
    TaskItem t;
    {
      std::lock_guard<std::mutex> g(im.mu);
      if (!PopDueLocked(im, platform::steady_ms(), &t)) break;
    }
    RunTask(t);
    const uint64_t id = t.id;
    t = TaskItem();
    {
      std::lock_guard<std::mutex> g(im.mu);
      im.running.erase(id);
    }
    ++count;
    if (budget_ms > 0 && platform::steady_ms() - start >= budget_ms) break;
  }
  t_current = prev;
  if (out_count) *out_count = count;
  return Status::Ok();
}

int64_t Executor::NextDueMs() const {
  std::lock_guard<std::mutex> g(impl_->mu);
  if (impl_->order.empty()) return -1;
  const int64_t d = std::get<0>(*impl_->order.begin()) - platform::steady_ms();
  return d > 0 ? d : 0;
}

int64_t Executor::PendingCount() const {
  std::lock_guard<std::mutex> g(impl_->mu);
  return static_cast<int64_t>(impl_->tasks.size());
}

void Executor::Shutdown(bool drain) {
  const std::shared_ptr<Impl> im = impl_;
  std::vector<TaskItem> dropped;
  {
    std::lock_guard<std::mutex> g(im->mu);
    if (im->stopping) return;  // 幂等
    im->stopping = true;
    const int64_t now = platform::steady_ms();
    for (auto it = im->order.begin(); it != im->order.end();) {
      if (!drain || std::get<0>(*it) > now) {
        const uint64_t id = std::get<2>(*it);
        auto t = im->tasks.find(id);
        dropped.push_back(std::move(t->second));
        im->tasks.erase(t);
        it = im->order.erase(it);
      } else {
        ++it;
      }
    }
    im->cv.notify_all();
  }
  for (const TaskItem& t : dropped) RunCleanup(t);
  dropped.clear();

  if (im->kind == Kind::kManual) {
    // 宿主驱动：在调用线程执行完剩余的到期任务
    if (drain) {
      const Impl* prev = t_current;
      t_current = im.get();
      for (;;) {
        TaskItem t;
        {
          std::lock_guard<std::mutex> g(im->mu);
          if (!PopDueLocked(*im, INT64_MAX, &t)) break;
        }
        RunTask(t);
        const uint64_t id = t.id;
        t = TaskItem();
        std::lock_guard<std::mutex> g(im->mu);
        im->running.erase(id);
      }
      t_current = prev;
    }
    return;
  }
#if COMMON_HAS_THREADS
  std::vector<std::thread> threads;
  {
    std::lock_guard<std::mutex> g(im->mu);
    threads.swap(im->threads);
  }
  for (auto& th : threads) {
    if (th.get_id() == std::this_thread::get_id()) {
      th.detach();  // 在本执行器任务里关停：不能 join 自己，当前任务结束后线程自行退出
    } else if (th.joinable()) {
      th.join();
    }
  }
#endif
}

}  // namespace common

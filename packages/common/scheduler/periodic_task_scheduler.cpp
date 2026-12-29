// 通用周期任务调度器 —— 实现
// 设计思路与线程模型见 periodic_task_scheduler.h 文件头。
// 本文件按声明顺序实现：单例与配置、任务增删改、线程启停、
// 心跳循环与工作循环、取模调度派发、执行记账与统计查询。

#include "scheduler/periodic_task_scheduler.h"

#include <algorithm>

namespace sched {

// 单例入口：C++11 起局部静态变量的初始化是线程安全的（magic statics），
// 多线程首次并发调用也只会构造一次。
PeriodicTaskScheduler& PeriodicTaskScheduler::Instance() {
  // 首次调用时构造，之后所有调用返回同一实例
  static PeriodicTaskScheduler inst;
  return inst;
}

// 析构：兜底调用 Stop()，保证单例销毁时所有线程已回收
PeriodicTaskScheduler::~PeriodicTaskScheduler() { Stop(); }

// 设置基准 tick 间隔。参数 interval 为一拍时长；运行中修改会在心跳线程
// 下一次 wait_for 生效，建议 Start() 前设置。
void PeriodicTaskScheduler::SetTickInterval(std::chrono::milliseconds interval) {
  tick_interval_ = interval;
}

// 设置异步工作线程数。参数 n 为线程个数；线程在 Start() 时创建，
// 因此必须在 Start() 前调用。
void PeriodicTaskScheduler::SetWorkerCount(int n) { worker_count_ = n; }

// 注入时间同步守卫。参数 guard 返回 true 表示时间已同步；不设置时视为
// 始终同步。供 requires_time_synced 的任务在执行前检查。
void PeriodicTaskScheduler::SetTimeSyncGuard(std::function<bool()> guard) {
  // move 避免拷贝 std::function
  time_sync_guard_ = std::move(guard);
}

// ---------- 任务管理 ----------

// 注册（或覆盖）一个周期任务。参数含义见头文件注释；同名任务整体替换，
// 旧任务的统计计数随旧 Task 对象一起丢弃。任意线程可调用，锁内写任务表。
void PeriodicTaskScheduler::RegisterTask(const std::string& name,
                                         uint32_t frequency_multiplier,
                                         std::function<void()> func,
                                         TaskPriority priority,
                                         TaskExecutionMode mode,
                                         uint32_t initial_offset,
                                         bool requires_time_synced) {
  // 新建任务对象并用 shared_ptr 承载：派发出去的副本不依赖任务表存活
  auto task = std::make_shared<Task>();
  // 依次填写配置：名称、倍频、函数体、优先级、模式、错峰 offset、时间同步要求
  task->name = name;
  task->frequency_multiplier = frequency_multiplier;
  task->func = std::move(func);
  task->priority = priority;
  task->mode = mode;
  task->initial_offset = initial_offset;
  task->requires_time_synced = requires_time_synced;

  // 加锁写任务表：注册可能与心跳线程的 ScheduleTasks 遍历并发
  std::lock_guard<std::mutex> lock(tasks_mutex_);
  tasks_[name] = std::move(task);  // 同名覆盖（等价于重新注册）
}

// 注销任务。参数 name 为任务标识；不存在时静默返回。
// 锁内移除后，已派发到队列的任务因 shared_ptr 仍被持有，会安全跑完。
void PeriodicTaskScheduler::UnregisterTask(const std::string& name) {
  // 加锁保护任务表
  std::lock_guard<std::mutex> lock(tasks_mutex_);
  // 按 key 移除（map::erase 对不存在的 key 无副作用）
  tasks_.erase(name);
}

// 启用/禁用任务。参数 enabled：true 启用、false 禁用；禁用只是跳过触发，
// 配置与统计保留。任意线程可调用，锁内修改。
void PeriodicTaskScheduler::SetTaskEnabled(const std::string& name, bool enabled) {
  // 加锁修改任务字段
  std::lock_guard<std::mutex> lock(tasks_mutex_);
  auto it = tasks_.find(name);
  // 任务不存在时静默忽略
  if (it != tasks_.end()) it->second->enabled = enabled;
}

// 动态修改倍频。参数 frequency_multiplier 为新的每 N 拍一次；
// 不影响启用状态，也不清零 tick_counter，下一拍即按新周期取模。
void PeriodicTaskScheduler::SetTaskMultiplier(const std::string& name,
                                              uint32_t frequency_multiplier) {
  // 加锁修改任务字段
  std::lock_guard<std::mutex> lock(tasks_mutex_);
  auto it = tasks_.find(name);
  // 任务不存在时静默忽略
  if (it != tasks_.end()) it->second->frequency_multiplier = frequency_multiplier;
}

// ---------- 生命周期 ----------

void PeriodicTaskScheduler::Start() {
  if (running_.exchange(true)) return;  // 已启动则忽略

  // 异步工作线程：消费 async_queue_
  for (int i = 0; i < worker_count_; i++) {
    worker_threads_.emplace_back(&PeriodicTaskScheduler::WorkerLoop, this);
  }
  // 心跳线程：按 tick_interval_ 周期触发 ScheduleTasks()
  scheduler_thread_ = std::thread(&PeriodicTaskScheduler::SchedulerLoop, this);
}

// 停止调度器（幂等）：把 running_ 置 false 并唤醒两类线程，join 完
// 心跳与全部工作线程后才返回。工作线程会先排空队列，已派发的任务不丢。
// 任意线程可调用。
void PeriodicTaskScheduler::Stop() {
  if (!running_.exchange(false)) return;  // 未启动则忽略

  loop_cv_.notify_all();     // 唤醒心跳线程
  queue_cv_.notify_all();    // 唤醒工作线程（队列消费完后退出）

  // 等心跳线程退出（wait_for 谓词含 !running_，会立即醒来）
  if (scheduler_thread_.joinable()) scheduler_thread_.join();
  // 逐个等待工作线程退出：它们会消费完队列剩余任务再 break
  for (auto& t : worker_threads_) {
    if (t.joinable()) t.join();
  }
  // 清空线程对象，保证下次 Start() 可重新创建
  worker_threads_.clear();
}

// ---------- 线程主循环 ----------

// 心跳线程主循环（仅此一个线程执行）：每 tick_interval_ 一拍，
// 拍内 tick 计数 +1 并调度到期任务；running_ 变 false 时退出。
void PeriodicTaskScheduler::SchedulerLoop() {
  while (running_) {
    {
      std::unique_lock<std::mutex> lock(loop_mutex_);
      // wait_for 而非 sleep_for：Stop() 能立刻唤醒，不必等满一个周期
      loop_cv_.wait_for(lock, tick_interval_, [this] { return !running_; });
    }
    // 再次检查：可能被 Stop() 提前唤醒
    if (!running_) break;
    // 拍计数 +1（原子量，供 tick_count() 观测）
    tick_count_++;
    // 本拍调度：取模判定并派发到期任务
    ScheduleTasks();
  }
}

// 工作线程主循环（worker_count_ 个线程并发执行）：
// 从 async_queue_ 取 kAsync 任务执行；互斥锁保证同一任务只被一个工人取走。
// 退出条件：Stop() 且队列已排空，不丢已派发任务。
void PeriodicTaskScheduler::WorkerLoop() {
  while (true) {
    // 本次要执行的任务
    std::function<void()> job;
    {
      // 加锁取队头，避免多个工人抢同一个任务
      std::unique_lock<std::mutex> lock(queue_mutex_);
      // 队列空且未停止时在此休眠；有新任务或 Stop() 时被唤醒
      queue_cv_.wait(lock, [this] { return !running_ || !async_queue_.empty(); });
      // 醒来后队列仍空：说明是 Stop() 引起的唤醒
      if (async_queue_.empty()) {
        if (!running_) break;   // 停止且队列已排空 → 退出
        continue;
      }
      // 取走队头任务（move 避免拷贝）并弹出
      job = std::move(async_queue_.front());
      async_queue_.pop_front();
    }
    // 锁外执行：慢任务不会阻塞其它工人取任务
    job();
  }
}

// ---------- 调度 ----------

// 一拍的调度逻辑（只在心跳线程执行）：遍历任务表做取模判定，收集到期
// 任务，按优先级排序后逐个派发。遍历期间持有 tasks_mutex_，与注册/注销互斥。
void PeriodicTaskScheduler::ScheduleTasks() {
  // 本拍到期的任务快照（存 shared_ptr，锁外派发也安全）
  std::vector<std::shared_ptr<Task>> ready;
  {
    std::lock_guard<std::mutex> lock(tasks_mutex_);
    // map 按 key 有序，遍历顺序稳定
    for (auto& [name, task] : tasks_) {
      // 禁用的任务跳过：tick_counter 不增长，重新启用后从原计数继续
      if (!task->enabled) continue;
      // 推进本任务自己的 tick 计数
      task->tick_counter++;
      // ① 跳过错峰期：tick_counter 必须大于 initial_offset
      // ② 倍频判定：错峰之后的计数对 frequency_multiplier 取模，为 0 才执行
      if (task->tick_counter > task->initial_offset &&
          (task->tick_counter - task->initial_offset) % task->frequency_multiplier == 0) {
        ready.push_back(task);  // 持有 shared_ptr，注销也不会悬垂
      }
    }
  }

  // 同一 tick 内按优先级升序执行（kCritical 最先）
  std::sort(ready.begin(), ready.end(),
            [](const std::shared_ptr<Task>& a, const std::shared_ptr<Task>& b) {
              return static_cast<int>(a->priority) < static_cast<int>(b->priority);
            });

  // 逐个派发本拍到期的任务
  for (auto& task : ready) Dispatch(task);
}

// 派发单个到期任务（心跳线程调用）。参数 task 为到期任务的 shared_ptr：
// kSync 就地在心跳线程执行，kAsync 打包入队并唤醒一个工人。
void PeriodicTaskScheduler::Dispatch(const std::shared_ptr<Task>& task) {
  if (task->mode == TaskExecutionMode::kSync) {
    Execute(task);  // 短任务：直接在心跳线程内跑（超过 10ms 会阻塞后续 tick）
    return;
  }
  {
    // 加锁入队：lambda 按值捕获 task 的 shared_ptr，即使任务被注销也能安全执行
    std::lock_guard<std::mutex> lock(queue_mutex_);
    async_queue_.push_back([this, task] { Execute(task); });
  }
  // 唤醒一个等待中的工作线程
  queue_cv_.notify_one();
}

// 真正执行任务并记账。在心跳线程（kSync）或工作线程（kAsync）中执行。
// 时间守卫不通过则跳过；任务抛异常只记失败、不向外抛，
// 保证单个坏任务不会拖垮调度器。
void PeriodicTaskScheduler::Execute(const std::shared_ptr<Task>& task) {
  // 时间敏感任务：守卫判定为 false 时跳过本次执行（不计数）
  if (task->requires_time_synced && time_sync_guard_ && !time_sync_guard_()) {
    return;
  }

  // 计时起点：steady_clock 单调递增，不受系统时间回拨影响
  auto start = std::chrono::steady_clock::now();
  // ok 标记本次是否执行成功
  bool ok = true;
  try {
    task->func();
  } catch (...) {
    // 任何异常都吞掉，只把结果记为失败
    ok = false;
  }
  // 本次耗时（毫秒）
  long cost = static_cast<long>(
      std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - start)
          .count());

  // 统计字段由 tasks_mutex_ 保护，锁内更新
  std::lock_guard<std::mutex> lock(tasks_mutex_);
  // 成功/失败分别累计
  if (ok) {
    task->executions++;
  } else {
    task->failures++;
  }
  // 累计总耗时，并维护最大/最小耗时（min_ms 为 -1 表示从未执行过）
  task->total_ms += cost;
  task->max_ms = std::max(task->max_ms, cost);
  task->min_ms = (task->min_ms < 0) ? cost : std::min(task->min_ms, cost);
}

// ---------- 观测 ----------

// 查询单任务统计。参数 name 为任务标识；任务不存在时返回全 0 的默认值。
// 任意线程可调用；tasks_mutex_ 是 mutable，const 方法也能加锁读取。
// 内部 min_ms 为 -1（未执行过）时按 0 返回，对外口径统一。
PeriodicTaskScheduler::TaskStats PeriodicTaskScheduler::GetStats(const std::string& name) const {
  TaskStats s;
  // 加锁读取统计，防止与 Execute 的写入并发冲突
  std::lock_guard<std::mutex> lock(tasks_mutex_);
  auto it = tasks_.find(name);
  // 任务不存在：返回默认值（全 0）
  if (it == tasks_.end()) return s;
  const Task& t = *it->second;
  // 把内部统计拷贝到对外结构
  s.executions = t.executions;
  s.failures = t.failures;
  s.total_ms = t.total_ms;
  s.max_ms = std::max(t.max_ms, 0L);
  s.min_ms = t.min_ms < 0 ? 0 : t.min_ms;
  return s;
}

// 返回当前全部已注册任务的名称（map 有序遍历，名称按字典序）。
// 任意线程可调用，锁内读取。
std::vector<std::string> PeriodicTaskScheduler::TaskNames() const {
  std::vector<std::string> names;
  // 加锁遍历任务表
  std::lock_guard<std::mutex> lock(tasks_mutex_);
  for (const auto& [name, task] : tasks_) names.push_back(name);
  return names;
}

// 返回累计 tick 数（原子读，任意线程可调用），用于验证倍频与错峰是否正确
uint64_t PeriodicTaskScheduler::tick_count() const { return tick_count_; }

}  // namespace sched

# 01 — 基础设施：base / thread / executor / scheduler / job_scheduler

本篇覆盖五组"让代码跑起来"的设施：平台差异收敛（base）、两条互相独立的线程设施（thread 与 executor）、两种周期调度（scheduler 与 job_scheduler）。

- [01 — 基础设施](#01--基础设施basedfthreaddfexecutordfschedulerdfjob_scheduler)
- [1.base：Status 错误码与平台差异](#1basestatus-错误码与平台差异)
- [2.thread：命名常驻线程（facility）](#2thread命名常驻线程facility)
- [3.executor：串行 / 线程池 / 宿主驱动执行器](#3executor串行--线程池--宿主驱动执行器)
- [4.scheduler：基准 tick 周期调度器](#4scheduler基准-tick-周期调度器)
- [5.job_scheduler：投递到 Executor 的定时任务](#5job_scheduler投递到-executor-的定时任务)

## 1.base：Status 错误码与平台差异

代码：`base/status.h` / `base/platform.h`（+ 对应 .cpp）

### 1.1 背景

新增的九个基础模块（codec / digest / log_engine / executor / kv / job_scheduler / topic_bus / byte_cache / net）需要统一表达"错误码 + 可读详情"，且这些错误码要原样穿过 C ABI 给宿主；同时文件、时钟、线程命名在 Windows / POSIX / Android 上差异很大，需要一处收敛。

### 1.2 设计要点

- `common::Status`：默认构造即成功；失败用 `MakeError(Errc, printf 风格...)` 构造；`ok() / code() / message() / ToString()`。**业务失败不抛异常**。
- `common::Errc`：0 成功，负数失败；数值与 common_abi 的 `YC_E_*` 一一对应，只追加不改值。
- `common::platform`：UTF-8 路径一组（`to_path / fopen_utf8 / make_dirs / remove_file / replace_file / fsync_file`…，Windows 内部转宽字符走 W 版 API）、时钟一组（`wall_ms / steady_ms / format_local_time`）、线程一组（`current_thread_id / set_current_thread_name / cpu_count`）。

### 1.3 调用示意

```cpp
common::Status s = common::MakeError(common::Errc::kNotFound, "file %s missing", "a.txt");
// s.ok() == false, s.code() == Errc::kNotFound, s.ToString() == "kNotFound: file a.txt missing"
```

### 1.4 典型案例

`examples/base_example.cpp`（运行 `build/<preset>/examples/common_example_base`）：覆盖 Status 成功值、MakeError、错误码数值对齐断言、UTF-8 文件创建与删除、本地时间格式化。

## 2.thread：命名常驻线程（facility）

代码：`thread/`（`ThreadManager` / `Thread` / `ThreadPool` / `ExtensibleThread`），对外门面 `thread_manager.h`

### 2.1 背景

播放器业务有一批**固定的常驻线程角色**（network / heartbeat / iot / ota_install），业务侧想要"把活丢到那条线程上"而不是自己管 `std::thread`；另需要并行池跑零散任务。

### 2.2 设计要点

- **队列即串行**：每个 `Thread` 内部一个任务队列，投递到同一线程的任务严格 FIFO、免锁；不同线程天然并行。
- `ThreadManager::XxxThread()->Post(...)` 取命名线程；`Pool()->Post(...)` 走线程池；`CreateThread / CreateExtensibleThread` 动态创建（调用方持有，析构自动 Stop+join）。
- `ExtensibleThread`：每执行完一个任务回调一次 plugin handler，适合插件轮询 / 事件循环。
- 结果回传没有内建支持，惯用法是 `packaged_task + future`（见 thread_example 的 `PostAndWait`）。

### 2.3 与 executor 的关系

与 `common::Executor` **相互独立**：facility 线程是全局单例角色线程，面向 C++ 业务；executor 是可多实例、可无线程（kManual）、被 job_scheduler / topic_bus / net 当投递目标的执行器。新代码按需选择，不要求互相迁移。

### 2.4 典型案例

`examples/thread_example.cpp`：命名线程并行 + 同线程串行、`this_thread::Post` 自排队、线程池并行消费、动态线程、插件回调。

## 3.executor：串行 / 线程池 / 宿主驱动执行器

代码：`executor/executor.h` / `.cpp`

### 3.1 背景

job_scheduler 要把到期任务投递到"某个执行上下文"，topic_bus 的异步事件要一条串行投递线程，net 的超时/重试需要定时器线程——它们都不该各自开线程。另外无线程构建（wasm / 裁剪环境）也要能用同一套任务模型。

### 3.2 设计要点

- 三种 Kind：`kSerial`（一条后台线程严格 FIFO）、`kPool`（多工人并发）、`kManual`（无线程，宿主在自己的主循环里调 `RunPending(budget_ms)` 驱动）。
- **任务所有权恰好一次**：Post 成功后，`fn` 与 `cleanup` 二者恰执行其一（被取消 / 关停丢弃时执行 cleanup）；Post 失败两者都不执行。
- 延时任务 `PostDelayed` + `Cancel`（取消未开始的任务）；`max_queue` 限队满返回 `kBusy`；`Shutdown(drain)` 幂等，关停后 Post 返回 `kState`。
- 无线程构建（`COMMON_HAS_THREADS=0`）只支持 `kManual`，`Create` 其他 Kind 返回 `kUnsupported`。
- 任务抛异常被捕获并写 ERROR 日志（tag `yc.executor`），不影响执行器。

### 3.3 调用示意

```cpp
std::unique_ptr<common::Executor> ex;
common::Executor::Options opt; opt.kind = common::Executor::Kind::kSerial;
common::Executor::Create(opt, &ex);
ex->Post([] { /* 串行任务 */ });
uint64_t id = 0;
ex->PostDelayed(100, [] { /* 100ms 后 */ }, nullptr, &id);
ex->Cancel(id);                       // 未开始的延时任务：调用其 cleanup
```

### 3.4 典型案例

`examples/executor_example.cpp`：kSerial 顺序断言、延时与取消、kManual 的 `NextDueMs / RunPending` 时序、`kInvalidArg / kBusy / kNotFound / kState` 边界。

## 4.scheduler：基准 tick 周期调度器

代码：`scheduler/periodic_task_scheduler.h` / `.cpp`（`sched::PeriodicTaskScheduler`）

### 4.1 背景

心跳上报、日志上传、配置拉取、证书刷新……一批按不同周期执行的杂务。朴素做法"每任务一线程 + sleep"线程数线性增长且容易同时惊群。

### 4.2 设计要点

- **一个基准 tick 驱动所有任务**：单例调度器用一个心跳线程（默认 1s）打拍，每个任务登记 `frequency_multiplier`，tick 计数取模决定是否执行；再叠加 `initial_offset` 错峰。
- 线程数恒定（1 心跳 + N 工人），与任务数无关；所有任务共享同一时基，天然便于错峰。
- 适合"整数秒、长期跑"的后台批务。

### 4.3 与 job_scheduler 的关系

单例、tick 整数倍、错峰导向 → 本模块；多实例、亚秒周期、一次性任务、逐任务统计与控制 → `JobScheduler`（见下节）。选型依据见 `doc/00-legacy-vs-new-facilities.md`。

### 4.4 典型案例

`examples/scheduler_example.cpp`。

## 5.job_scheduler：投递到 Executor 的定时任务

代码：`scheduler/job_scheduler.h` / `.cpp`（`common::JobScheduler`）

### 5.1 背景

新增模块需要一种**可多实例、可精确控制**的定时任务：周期可以小于 1 秒，支持一次性延迟任务；到期任务应投递到指定 `Executor`（而不是自己养线程）；每个任务要有独立的统计与开关。

### 5.2 设计要点

- 一个计时线程按 `(下次时间, 优先级, 序号)` 排期，到期把 `JobSpec.fn` 投递到 `spec.executor`（缺省用内部线程池，最多 4 线程）。
- **固定频率排期**：下次时间 = 上次计划时间 + interval；落后超过一个周期就从当前时间重新排期，不补跑积压。
- 任务控制：`SetEnabled` 暂停/恢复、`SetInterval` 改周期（从当前起算）、`Trigger` 立即执行一次（遵守 `skip_if_running`，执行中返回 `kBusy`）、`Remove`。
- `GetStats` 给逐任务统计：runs / skipped / failures / last_ms / max_ms / total_ms / next_due_in_ms（暂停为 -1）。
- 一次性任务（`interval_ms=0`）必须显式给非负 `delay_ms`，执行一次后自动移除。
- 无线程构建下 `Create` 返回 `kUnsupported`。

### 5.3 调用示意

```cpp
std::unique_ptr<common::JobScheduler> sched;
common::JobScheduler::Create(&sched);
common::JobScheduler::JobSpec spec;
spec.name = "tick"; spec.interval_ms = 40;         // 40ms 周期
spec.fn = [] { /* ... */ };
uint64_t id = 0;
sched->Add(spec, &id);
sched->Trigger(id);                                 // 立即一次，不影响排期
common::JobScheduler::JobStats st;
sched->GetStats(id, &st);                           // runs / next_due_in_ms / ...
```

### 5.4 典型案例

`examples/job_scheduler_example.cpp`：一次性任务到期自动移除、周期任务与 GetStats、Trigger、暂停后 runs 稳定、Remove 与 kNotFound 边界。

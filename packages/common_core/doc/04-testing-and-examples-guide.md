# 04 — 日志设施与示例运行指南：log / log_engine + 17 个 example 索引

本篇先讲两套日志设施（`clog::Logger` 与 `clog::LogEngine`），再给出全部 17 个可运行示例的索引：每个示例覆盖什么、怎么编译、怎么运行。

- [04 — 日志设施与示例运行指南](#04--日志设施与示例运行指南log--log_engine--17-个-example-索引)
- [1.log：分级日志库（clog::Logger）](#1log分级日志库cloglogger)
- [2.log_engine：进程级结构化日志引擎（clog::LogEngine）](#2log_engine进程级结构化日志引擎cloglogengine)
- [3.构建与运行](#3构建与运行)
- [4.17 个 example 索引](#417-个-example-索引)

## 1.log：分级日志库（clog::Logger）

代码：`log/log.h` / `log.cpp`，宏与接口在命名空间 `clog`

### 1.1 背景

替代各处自制的 `std::cout` Logger：需要分级、双输出、滚动清理，且业务线程不做磁盘 IO。

### 1.2 设计要点

- 分级：`Trace / Debug / Info / Warn / Error / Off`（作设定级别时表示一条不输出）。
- 控制台与文件双输出；文件按大小滚动清理；后台线程异步落盘。
- `Init(LogConfig)` 一次性配置；重复 Init 只刷新级别（行为保持不变）。
- 输出格式 `"[I] [file:line]"`，面向 C++ 业务代码的日常打点。

### 1.3 典型案例

`examples/log_example.cpp`（需要线程的 preset）。

## 2.log_engine：进程级结构化日志引擎（clog::LogEngine）

代码：`log/log_engine.h` / `log_engine.cpp`，链接目标 `common::log_engine`

### 2.1 背景

日志需要**出进程**时（转发给宿主 UI / 上报通道 / FFI 绑定），或需要运行期可重配置、可关停时，`Logger` 的宏打点形态不够用。C ABI 层的 `yc_log_*` 就是 LogEngine 的薄封装。新增模块（executor / scheduler / bus / kv）的内部告警也统一写到这里。

### 2.2 设计要点

- **结构化记录**：`LogRecord{level, time_ms, thread_id, tag, file, line, message}`；经 `AddSink` 注册的回调逐条收到，可注册多个；`RemoveSink(id)` 注销（不存在 `kNotFound`）。
- **落盘两种模式**：同步（sink 在调用线程执行，时序确定）；异步（后台线程串行执行，队满丢弃新记录并在恢复后提示丢弃条数）。退出前请 `Flush` 或 `Shutdown`。
- **文件滚动**：`file_path` 父目录自动创建；超过 `max_file_bytes` 滚动为 `path.1 … path.N`（`max_files` 控制，0 不滚动）；文件打不开返回 `kIo`（其余配置仍生效）。
- **防护**：sink 内再写日志只写控制台与文件（防无限递归）；sink 内 `Configure` 返回 `kState`、`Shutdown` 被忽略。实例永不析构（规避静态析构顺序问题），`Shutdown` 恢复到未配置状态。
- 与 `clog::Logger` 互相独立、可同时使用。

### 2.3 调用示意

```cpp
auto& engine = clog::LogEngine::Instance();
clog::LogEngineConfig cfg;
cfg.level = clog::LogLevel::Debug;
cfg.console = true;
cfg.file_path = "/var/log/app/run.log";   // 空串 = 不写文件
cfg.max_file_bytes = 10 << 20;            // 10MB 滚动
cfg.async = true;
engine.Configure(cfg);
engine.AddSink([](const clog::LogRecord& r) { /* 转发给宿主 */ });
engine.Writef(clog::LogLevel::Info, "app", __FILE__, __LINE__, "ready in %d ms", 42);
engine.Flush(1000);
```

### 2.4 典型案例

`examples/log_engine_example.cpp`：sink 收集、级别过滤、注销 sink、文件滚动、`kInvalidArg / kIo` 边界。

## 3.构建与运行

统一入口是 CMakePresets（三选一，产物在 `build/<preset>/`）：

```bash
cd packages/common_core
cmake --preset full          # 全量：threads+json+network+media，17 个示例
cmake --preset min           # 无 json/network：14 个示例
cmake --preset min-nt        # 无线程/无第三方：不编示例（EXAMPLES=OFF）
cmake --build --preset full  # 或 --preset min
```

示例二进制统一输出到 `build/<preset>/examples/`，逐个运行：

```bash
for f in build/full/examples/common_example_*; do "$f" || echo "FAILED: $f"; done
```

每个示例内部自带 `CHECK` 断言（失败打印 `[FAIL] ... (line N)` 并累加计数），结尾统一输出 `########## common::<模块> 示例 ALL PASS / FAILED ##########`，并以退出码 0/1 表达结果——可直接接脚本或 CI。

注意可用性差异：

- `common_example_cache / common_example_eventbus` 依赖 json（`min` preset 没有）；
- `common_example_network` 依赖 network + json（仅 `full`）；
- 其余 14 个在 `min` 与 `full` 都有；`min-nt` 不编任何示例。

## 4.17 个 example 索引

| 示例 | 模块 | 覆盖内容 | 详细文档 |
|---|---|---|---|
| `base_example.cpp` | base | Status / MakeError / ErrcName、UTF-8 文件操作、时钟线程 | doc/01 第 1 节 |
| `thread_example.cpp` | thread | 命名线程并行与串行、this_thread、线程池、动态线程、插件回调 | doc/01 第 2 节 |
| `executor_example.cpp` | executor | kSerial FIFO、延时与取消、kManual 驱动、队满/关停边界 | doc/01 第 3 节 |
| `scheduler_example.cpp` | scheduler | 基准 tick 周期调度、倍频错峰 | doc/01 第 4 节 |
| `job_scheduler_example.cpp` | job_scheduler | 一次性任务、周期统计、Trigger、暂停、Remove | doc/01 第 5 节 |
| `kv_example.cpp` | kv | 读写覆盖、前缀遍历、键长上限、重复打开 kState | doc/02 第 1 节 |
| `cache_example.cpp` | cache (LruTtlCache) | LRU 顺序、TTL、淘汰回调、JSON 落盘 | doc/02 第 2 节 |
| `byte_cache_example.cpp` | cache (ByteCache) | 双限淘汰、TTL 三态、Save/Load 往返、损坏 kFormat | doc/02 第 2 节 |
| `network_example.cpp` | network | 链式请求、拦截器、Response（仅 full preset） | doc/02 第 3 节 |
| `net_example.cpp` | net | MockTransport、base_url 拼接、重试、Cancel、边界 | doc/02 第 4 节 |
| `eventbus_example.cpp` | eventbus (EventBus) | 前缀通配订阅、同步/异步派发 | doc/02 第 5 节 |
| `topic_bus_example.cpp` | eventbus (TopicBus) | `*`/`#` 通配矩阵、异步 Post、非法模式边界 | doc/02 第 5 节 |
| `media_example.cpp` | media | 格式嗅探、标签与时长、LRC 解析 | doc/03 第 1 节 |
| `codec_example.cpp` | codec | base64/hex/percent 往返、UTF-8 校验、kFormat 边界 | doc/03 第 2 节 |
| `digest_example.cpp` | digest | 已知答案校验、流式与一次性一致性 | doc/03 第 3 节 |
| `log_example.cpp` | log | 分级、双输出、滚动、异步落盘 | 本篇第 1 节 |
| `log_engine_example.cpp` | log_engine | sink 收集、级别过滤、文件滚动、kIo/kInvalidArg | 本篇第 2 节 |

写作约定（给后续新增示例的维护者）：全局 `int failed` + `CHECK` 宏 + `=== N. 标题 ===` 分节 + 结尾 `ALL PASS` 行；每个示例覆盖"正常路径 + 边界/错误路径"；断言只依赖确定性行为（定时类断言留容忍余量，异步结果用轮询/`future` 等待）。

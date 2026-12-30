# 00 — 新旧设施对照：五组并存能力怎么选

common_core 里同时存在两组来源的设施：一组是早期随播放器业务沉淀的"legacy 设施"（thread / network / scheduler / log / cache / eventbus），一组是 2026 年按"裁剪构建 + C ABI 导出"目标新增的基础模块（base / codec / digest / log_engine / executor / kv / job_scheduler / topic_bus / byte_cache / net / media）。两组**都会继续维护**，本文只解决一个问题：新代码该选哪个。

选择的总原则：

1. **新代码默认选新增模块**。它们无第三方依赖（可裁掉 json / network / 线程独立构建）、错误经 `common::Status` 返回（不抛异常表达业务失败）、可直接编成 OBJECT 库并入 `yc_common` 供 C ABI 导出。
2. **legacy 设施不要求迁移**。现有调用方保持现状；只有当新需求撞上 legacy 设施的能力边界（比如没有线程的环境、不想引 json）时，才自然切换到新增模块。
3. **两者可混用**。例如 `net::HttpClient` 的回调可以投递到 `facility::ThreadManager` 的命名线程上。

## 五组对照

| 组 | legacy 设施 | 新增模块 | 定位差异 | 典型场景 | 新代码建议 |
|---|---|---|---|---|---|
| HTTP | `network/`（`common::HttpClient`，JSON+cpr） | `net/`（`common::net::HttpClient`） | legacy 是**联网**客户端：cpr/curl 真做网络 I/O，链式构造 + 拦截器链 + `Response<T>`；新增是**编排**客户端：库内零网络 I/O，宿主注入传输层（curl / 平台栈 / mock 都行），只管 base_url 拼接、默认头、重试退避、超时、取消 | 需要拦截器链与 `Response<T>` 直出、且允许引入 cpr → legacy；传输层由宿主控制（如 Electron/Qt 宿主已有网络栈）或要跨语言经 C ABI 导出 → `net/` | 看传输层归属：宿主管 I/O 选 `net/`，库内管 I/O 选 `network/` |
| 事件总线 | `eventbus/event_bus`（`event::EventBus`） | `eventbus/topic_bus`（`common::TopicBus`） | legacy 载荷是 `nlohmann::json`，通配只支持"前缀.*"；新增载荷是不透明字节（约定 UTF-8 文本），通配支持 `*`（恰好一段）与 `#`（零段或多段）两级，且不依赖 json | 进程内模块解耦、载荷天然是 JSON 结构 → legacy；字节载荷（二进制协议、跨语言回调）、需要多级通配 → `topic_bus` | 新事件通道优先 `topic_bus`（依赖更少、匹配更精确） |
| 缓存 | `cache/lru_cache`（`cache::LruTtlCache<K,V>`） | `cache/byte_cache`（`common::ByteCache`） | legacy 是 header-only 模板，值可以是任意类型，JSON 落盘；新增键字符串、值字节串，条目数+字节数**双限**淘汰，落盘是带 CRC32 的二进制并原子替换 | 强类型缓存（缓存解析后的结构体）→ legacy；字节缓存（封面缩略图、接口响应原文）、存盘要求防损坏、跨语言共享 → `byte_cache` | 值是字节串或要过 C ABI → `byte_cache`；值是结构体 → `LruTtlCache` |
| 周期任务 | `scheduler/periodic_task_scheduler`（`sched::PeriodicTaskScheduler`） | `scheduler/job_scheduler`（`common::JobScheduler`） | legacy 是单例调度器：一个基准 tick（默认 1s）+ 频率倍数取模触发，任务频率只能是 tick 整数倍，天然错峰；新增是多实例：按绝对时间排期（下次时间 = 上次计划 + interval），任务投递到指定 `Executor`，支持一次性任务、暂停/恢复、改周期、立即触发、逐任务统计 | 一批固定频率的后台杂务（心跳/上报/拉取），要统一错峰 → legacy；需要秒以下的周期、一次性延迟任务、精确到单任务的统计与控制 → `job_scheduler` | 周期 ≤1s、要一次性任务或逐任务控制 → `job_scheduler`；整数秒错峰批务 → legacy |
| 日志 | `log/log`（`clog::Logger`） | `log/log_engine`（`clog::LogEngine`） | legacy 面向 C++ 业务代码：`CLOG_INFO` 宏 + `"[I] [file:line]"` 格式输出到 stdout/文件；新增是进程级结构化引擎：每条记录带 level/时间/线程号/tag，可注册多个 sink 回调转发给宿主（UI、上报、FFI 绑定），同步/异步两种落盘，C ABI 的 `yc_log_*` 是它的薄封装 | C++ 代码内直接打日志 → legacy 宏；要把日志交给宿主展示/上报、或需要可重配置可关停 → `LogEngine` | 两者可同时用；新增模块（executor / scheduler / bus / kv）的内部告警已统一写到 `LogEngine` |

## 一句话版本

- **联网自己管**：`net/`（宿主注入传输层）优先于 `network/`（cpr 联网）。
- **事件走总线**：字节载荷选 `topic_bus`，JSON 载荷且只用一层通配可用 `event_bus`。
- **缓存**：结构体用 `LruTtlCache`，字节串用 `ByteCache`。
- **定时**：亚秒周期 / 一次性任务 / 逐任务统计用 `JobScheduler`，秒级错峰批务用 `PeriodicTaskScheduler`。
- **日志**：C++ 内打日志用 `CLOG_*`，日志要出进程（UI / 上报 / C ABI）用 `LogEngine`。

## 新增模块的公共约定

五组对照之外，所有新增基础模块共享一套约定，写新代码前值得先知道：

- **错误处理**：`common::Status`（`base/status.h`）承载 `Errc + 可读详情`，业务失败不抛异常；`Errc` 数值与 common_abi 的 `YC_E_*` 一一对应。
- **裁剪构建**：`COMMON_WITH_THREADS/JSON/NETWORK/MEDIA` 四个开关控制依赖；新增模块本身零第三方依赖，无线程构建下 executor 只支持 `kManual`、`JobScheduler` 创建返回 `kUnsupported`。
- **线程安全**：所有新增模块的公开方法都是线程安全的；任务/回调的所有权与"恰好一次"语义见各头文件顶部注释。
- **构建入口**：`cmake --preset full|min|min-nt`，示例见 `doc/04-testing-and-examples-guide.md`。

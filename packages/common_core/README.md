# common — 基础设施库

从 `code/Cpp/Demo` 迁移并持续扩充的通用 C++17 基础库。现含两类设施：早期随播放器业务沉淀的六个模块（thread / network / scheduler / log / cache / eventbus），以及零第三方依赖、可裁剪构建并供 C ABI 层（`packages/common_abi`）导出的新增基础模块（base / codec / digest / log_engine / executor / kv / job_scheduler / topic_bus / byte_cache / net / media）。新旧设施对照与选型建议见 `doc/00-legacy-vs-new-facilities.md`。

## 模块一览

| 目标 | 目录 | 功能 | 外部依赖 |
|------|------|------|----------|
| `common::thread` | `thread/` | 命名线程（`Thread`/`ThreadManager`）、线程池、可扩展线程（任务后回调） | 仅标准库 + pthread |
| `common::network` | `network/` | `HttpClient`（链式 + 拦截器链）、`ApiClient`（`Response<T>`）、`MiniTestServer`（内置测试服务器） | cpr（libcurl 封装）、nlohmann/json |
| `common::scheduler` | `scheduler/` | 周期任务调度器：基准 tick + 倍频触发 + 错峰 + 优先级 + 同步/异步 + 统计 | 仅标准库 |
| `common::log` | `log/` | 分级日志（Trace~Error）+ 控制台/文件双输出 + 按大小滚动清理 + 后台线程异步落盘 | 仅标准库 |
| `common::cache` | `cache/` | `LruTtlCache`：LRU 淘汰 + TTL 过期 + 淘汰回调 + 命中统计 + JSON 落盘恢复（header-only 模板） | nlohmann/json |
| `common::eventbus` | `eventbus/` | 事件总线：发布/订阅 + 通配主题（`sensor.*`）+ 同步/异步派发 + 订阅者异常隔离 | nlohmann/json |

各模块详细 API 文档见对应目录（`network/README.md`、`scheduler/README.md`），全部源码带逐行中文注释（文件头讲功能与使用场景、每个函数讲用途、核心技术点讲原理）。

## 构建与运行示例（独立使用）

统一入口是 CMakePresets（`cmake --preset full|min|min-nt`，产物在 `build/<preset>/`）：

```bash
cd packages/common_core
cmake --preset full && cmake --build --preset full
./build/full/examples/common_example_thread        # 线程库示例
./build/full/examples/common_example_network       # 网络库示例（内置 mini 服务器，无需外网）
./build/full/examples/common_example_scheduler     # 调度器示例
./build/full/examples/common_example_log           # 日志库示例（含滚动落盘验证）
./build/full/examples/common_example_cache         # 缓存示例（LRU/TTL/落盘恢复）
./build/full/examples/common_example_eventbus      # 事件总线示例（同步/异步/通配/退订）
./build/full/examples/common_example_media         # 媒体解析示例（嗅探/标签/LRC）
./build/full/examples/common_example_base          # Status 错误码 + 平台差异
./build/full/examples/common_example_codec         # base64/hex/percent + UTF-8 校验
./build/full/examples/common_example_digest        # CRC32/MD5/SHA 已知答案 + 流式
./build/full/examples/common_example_log_engine    # 结构化日志引擎（sink/滚动）
./build/full/examples/common_example_executor      # 串行/池/宿主驱动执行器
./build/full/examples/common_example_kv            # 持久化键值存储
./build/full/examples/common_example_job_scheduler # 定时任务（一次性/周期/统计）
./build/full/examples/common_example_topic_bus     # 字节载荷事件总线（*/# 通配）
./build/full/examples/common_example_byte_cache    # LRU+TTL 字节缓存（二进制存盘）
./build/full/examples/common_example_net           # HTTP 编排（宿主注入传输层，无真实网络）
```

`min` preset（无 json/network）可编除 network/cache/eventbus 外的 14 个示例；`min-nt` 不编示例（`COMMON_BUILD_EXAMPLES=OFF`）。每个示例都是一个独立可执行程序，覆盖该模块的正常路径与边界路径并自带断言（结尾 `ALL PASS` 即全部通过，退出码 0/1），可直接当作使用教材阅读，见 `examples/` 目录；17 个示例的覆盖索引见 `doc/04-testing-and-examples-guide.md`。

## 单元测试（ctest）

独立构建时默认开启（`COMMON_BUILD_TESTS`，被 common_abi 嵌入时自动关闭）。自建 `yc_test.h` 框架（与 `packages/common_abi/tests` 同构），单一可执行按套件注册 ctest，套件名 `yc.<module>`：

```bash
ctest --test-dir build/full          # 17 套件；min 14（无 json/network 相关）；min-nt 10（仅基础模块）
ctest --test-dir build/full -R yc.kv # 只跑一个套件（或直接 ./build/full/common_core_tests "kv."）
```

首次 configure 会通过 FetchContent 拉取 cpr 1.10.5 与 nlohmann/json v3.12.0（与 `core/third_party` vendored 版本一致）。

## 被 core 使用（历史集成方式，已废弃）

> 以下 `BOX_USE_COMMON` 开关是 core（`packages/project/core`）历史时期的集成方式，现已废弃，保留此处仅为可追溯。当前消费方式见「新增基础模块」一节的 `packages/common_abi`（`add_subdirectory(../common_core ...)` + `COMMON_OBJECT_LIBS=ON`）。

```bash
# 历史：在 core 构建时引入 common 六个库
cmake -S packages/project/core -B packages/project/core/build -DBOX_USE_COMMON=ON
```

开启后 core 内可直接链接（`COMMON_BUILD_EXAMPLES` 会被自动关闭，只编库）：

```cmake
target_link_libraries(我的目标 PRIVATE common::thread)
target_link_libraries(我的目标 PRIVATE common::network)   # 会级联带 cpr/json
target_link_libraries(我的目标 PRIVATE common::scheduler)
target_link_libraries(我的目标 PRIVATE common::log)
target_link_libraries(我的目标 PRIVATE common::cache)     # header-only，带 nlohmann/json
target_link_libraries(我的目标 PRIVATE common::eventbus)
```

其他工程按同样方式消费：`add_subdirectory(<common 路径> common_build)` 后链接对应目标。include 根是 `common/` 本身，源码内 include 形如 `"thread/thread_manager.h"`、`"log/log.h"`、`"cache/lru_cache.h"`。

## 使用要点（来自示例验证过的经验）

- `Thread::Post` 到同一线程的任务严格 FIFO 串行，天然免锁；需要返回值时用 `packaged_task` + `future`（见 thread 示例的 `PostAndWait`）。
- `ExtensibleThread` 析构函数是 protected，需以 `Thread*` 基类指针托管（虚析构）。
- 调度器任务 lambda 捕获的对象必须活到注销之后：用 `shared_ptr` 持有，勿捕局部变量引用。
- 网络库重试对最外层拦截器透明（与 OkHttp 一致）：`RetryPolicy` 挂在配置里，真实请求次数只对更靠近网络层的拦截器可见。
- 日志宏 `CLOG_INFO("x=" << x)` 流式拼接，会先查级别避免白拼字符串；进程退出前或读日志文件断言前调 `Flush()` 等落盘完成。
- 缓存回调里不要再调用缓存自身的公开方法（锁不可重入会死锁）；`Load` 已在内部处理了这个问题。
- 事件总线派发在锁外执行，订阅者回调里可以安全地再订阅/发布；某个订阅者抛异常不会影响其他订阅者。

## 新增基础模块（零第三方依赖，C ABI 层 `packages/common_abi` 直接调用）

以上六个模块保持原样；以下模块为追加，统一用 `common::Status`（`base/status.h`）返回“错误码 + 详情”：

| 目标 | 头文件 | 功能 |
|------|--------|------|
| `common::base` | `base/status.h` `base/platform.h` | `Status` / `Errc` 错误码；UTF-8 路径、时钟、线程名等平台差异 |
| `common::codec` | `codec/codec.h` | base64（含 url-safe）/ hex / percent 编解码，严格 UTF-8 校验 |
| `common::digest` | `digest/digest.h` | CRC32 / MD5 / SHA-1 / SHA-256，一次性与流式 |
| `common::log_engine` | `log/log_engine.h` | `clog::LogEngine`：sink 回调、同步/异步、文件滚动、带超时 Flush（与 `clog::Logger` 并存，互不影响） |
| `common::executor` | `executor/executor.h` | 串行 / 线程池 / 宿主驱动执行器，延时、取消、排队上限 |
| `common::job_scheduler` | `scheduler/job_scheduler.h` | 多实例定时任务，投递到 `Executor` |
| `common::topic_bus` | `eventbus/topic_bus.h` | `*` / `#` 通配的字节载荷事件总线 |
| `common::byte_cache` | `cache/byte_cache.h` | LRU + TTL 字节缓存，带 CRC32 的二进制存盘 |
| `common::kv` | `kv/kv_store.h` | 持久化键值存储（追加日志 + CRC32） |
| `common::net` | `net/http_client.h` | HTTP 请求编排（base_url、默认头、Bearer、幂等重试、超时、取消）；传输层由宿主注入，本库不含任何网络 I/O |
| `common::media` | `media/media.h` | 媒体格式嗅探、标签 / 封面 / 时长读取（MP3 / FLAC / MP4 / Ogg / Opus / WAV / AAC 等，手写解析）、LRC 解析与定位（`COMMON_WITH_MEDIA`，默认 ON） |

`base/status.h` 的 `COMMON_PRINTF_FMT` 在 mingw 下按 `gnu_printf` 做格式检查（需同时定义 `__USE_MINGW_ANSI_STDIO=1`），其余编译器仍为 `printf`。

构建开关（独立构建默认全开，行为与原先一致）：`COMMON_WITH_THREADS`、`COMMON_WITH_JSON`、`COMMON_WITH_NETWORK`、`COMMON_WITH_MEDIA`、`COMMON_BUILD_EXAMPLES`、`COMMON_OBJECT_LIBS`。推荐用 preset 组合这些开关；等价的手动命令（产物目录 `build_min/` 仅供一次性使用，不再纳入版本跟踪）：

```bash
cmake -S . -B build_min -DCOMMON_WITH_JSON=OFF -DCOMMON_WITH_NETWORK=OFF -DCOMMON_BUILD_EXAMPLES=OFF
```

`media` / `net` 不依赖任何第三方库，`examples/media_example.cpp` 演示探测、标签与 LRC 用法。

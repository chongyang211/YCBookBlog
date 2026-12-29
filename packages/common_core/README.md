# common — 基础设施库

从 `code/Cpp/Demo` 迁移并持续扩充的通用 C++17 基础库，供 `core/` 及其他工程复用。六个模块互相独立，可单独链接。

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

```bash
cd packages/project/common
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j
./build/examples/common_example_thread      # 线程库示例
./build/examples/common_example_network     # 网络库示例（内置 mini 服务器，无需外网）
./build/examples/common_example_scheduler   # 调度器示例
./build/examples/common_example_log         # 日志库示例（含滚动落盘验证）
./build/examples/common_example_cache       # 缓存示例（LRU/TTL/落盘恢复）
./build/examples/common_example_eventbus    # 事件总线示例（同步/异步/通配/退订）
```

每个示例都是一个独立可执行程序，覆盖该模块的核心用法并自带断言（`ALL PASS` 即全部通过），可直接当作使用教材阅读，见 `examples/` 目录。

首次 configure 会通过 FetchContent 拉取 cpr 1.10.5 与 nlohmann/json v3.12.0（与 `core/third_party` vendored 版本一致）。

## 被 core 使用

`core/CMakeLists.txt` 提供 `BOX_USE_COMMON` 开关（默认 OFF，不影响既有构建门禁）：

```bash
# 在 core 构建时引入 common 六个库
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

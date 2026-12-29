# yc_common — 跨平台 C ABI 基础库

`yc_common` 把 `packages/common_core` 的 C++ 基础模块封装成**稳定的纯 C 接口**（前缀 `yc_`），
供 C / C++ / Kotlin(JNI) / Swift / C# / Dart(FFI) / Node(N-API) / wasm 等宿主以同一套二进制调用。

```text
宿主（任意语言）
   │  只依赖 include/yc/*.h（C11）与 83 个导出符号
   ▼
packages/common_abi   C ABI 薄转换：参数校验 → struct_size 协商 → 调 core → Status 转错误码 → 输出拷贝
   │  以 OBJECT 库方式编入，产物仍是单个 yc_common 动态库 / 静态库
   ▼
packages/common_core  C++17 实现：common::codec / digest / Executor / KvStore / JobScheduler /
                      TopicBus / ByteCache、clog::LogEngine（原有 thread / network / Logger 等模块不变）
```

## 模块一览

| 头文件 | 能力 | core 实现 |
|---|---|---|
| `yc_base.h` | 版本、能力查询 `yc_has_feature`、错误名/描述、线程局部错误详情、`yc_alloc/yc_free` | 本库 |
| `yc_log.h` | 分级日志：stderr / logcat、文件按大小滚动、宿主 sink、同步/异步、带超时 flush | `clog::LogEngine` |
| `yc_codec.h` | base64（标准 / url-safe）、hex、percent 编解码，严格 UTF-8 校验 | `common::codec` |
| `yc_hash.h` | CRC32 / MD5 / SHA-1 / SHA-256，一次性与流式 | `common::digest` |
| `yc_executor.h` | 串行 / 线程池 / 宿主驱动（MANUAL）执行器，延时、取消、排队上限 | `common::Executor` |
| `yc_scheduler.h` | 周期 / 一次性定时任务，暂停、改周期、立即触发、跳过重入、统计 | `common::JobScheduler` |
| `yc_bus.h` | 主题事件总线，`*` 一段 / `#` 多段通配，同步 publish、异步 post | `common::TopicBus` |
| `yc_cache.h` | LRU + TTL 字节缓存，淘汰回调，带 CRC32 的二进制存盘 | `common::ByteCache` |
| `yc_kv.h` | 持久化键值存储（追加日志 + CRC32、崩溃尾部截断、自动整理） | `common::KvStore` |
| `yc_common.h` | 总头：包含以上全部 | — |
| `yc_common.hpp` | 可选 header-only C++17 包装（RAII、`std::function` 回调、`yc::Status`），不进入导出面 | — |

接口约定（返回值、结构体演进、内存所有权、字符串、线程、异常、构建裁剪）集中写在
`include/yc/yc_types.h` 文件头的「ABI 总则」，各模块头文件只写例外。

## 构建与测试

```bash
cmake -S packages/common_abi -B packages/common_abi/build -G Ninja -DCMAKE_BUILD_TYPE=Debug
cmake --build packages/common_abi/build -j
ctest --test-dir packages/common_abi/build --output-on-failure
```

只引入 core 的无第三方依赖模块（json / network / 示例自动关闭），无需联网下载依赖。

| 选项 | 默认 | 说明 |
|---|---|---|
| `YC_BUILD_SHARED` / `YC_BUILD_STATIC` | ON / ON（wasm 下 shared 默认 OFF） | 动态库 `yc_common` / 静态库 `yc_common_static` |
| `YC_WITH_THREADS` | ON（wasm 下 OFF） | 同步传给 core 的 `COMMON_WITH_THREADS`；关闭后执行器只支持 MANUAL，调度器返回 `YC_E_UNSUPPORTED`，日志强制同步 |
| `YC_SANITIZE` | 空 | `address` / `thread` / `undefined`，同时作用于 core 模块 |
| `YC_WERROR` | 顶层构建 ON | 警告即错误（同时作用于 core 模块） |
| `YC_BUILD_TESTS` / `YC_BUILD_EXAMPLES` / `YC_INSTALL` | 顶层构建 ON | 测试、C 示例、安装规则 |
| `YC_COMMON_CORE_DIR` | `../common_core` | core 源码位置 |
| `YC_VERSION_OVERRIDE` | 空 | 覆盖 `yc_version_string()` 中的版本串 |

## 使用

作为子项目：

```cmake
add_subdirectory(<path>/common_abi yc_common)
target_link_libraries(app PRIVATE YcCommon::yc_common)        # 或 YcCommon::yc_common_static
```

安装后：

```cmake
find_package(YcCommon 1 REQUIRED)
target_link_libraries(app PRIVATE YcCommon::yc_common)
```

最小 C 示例（完整版见 `examples/c/quickstart.c`）：

```c
#include <stdio.h>
#include <yc/yc_common.h>

int main(void) {
  yc_kv* kv = NULL;
  if (yc_kv_open("data", &kv) != YC_OK) {
    fprintf(stderr, "%s\n", yc_last_error_message());  /* 如 "yc_kv_open: data is already open" */
    return 1;
  }
  yc_kv_put(kv, "app.theme", "dark", 4);
  char* theme = NULL;
  if (yc_kv_get_string(kv, "app.theme", &theme) == YC_OK) yc_free(theme);
  yc_kv_close(kv);
  return 0;
}
```

## ABI 稳定性

- 导出白名单唯一来源：`abi/yc_common.symbols`（当前 83 个）。`abi/gen_exports.py` 生成
  `.exp`（macOS）/ `.ld`（Linux、Android）/ `.def`（Windows），`--check` 校验四者一致；
  core 的 C++ 符号不导出。
- 动态库 `SOVERSION` = ABI 主版本；产物不含构建机绝对路径（`-ffile-prefix-map`）。
- 错误码与 core 的 `common::Errc` 数值一一对应，只追加、不改值；失败详情格式为
  `"<函数名>: <原因>"`，用 `yc_last_error_message()` 读取。

## 测试矩阵

`tests/` 为单一可执行文件（按模块注册为 10 个 ctest 套件）+ 纯 C11 严格模式编译烟雾。
测试优先链接动态库，同时验证导出白名单没有遗漏。发布前跑：

| 构建 | 命令要点 |
|---|---|
| ASan / TSan / UBSan | `-DYC_SANITIZE=address\|thread\|undefined` |
| Release | `-DCMAKE_BUILD_TYPE=Release` |
| 无线程 | `-DYC_WITH_THREADS=OFF`（依赖后台线程的用例由 `YC_TEST_NO_THREADS` 跳过） |
| 仅静态库 | `-DYC_BUILD_SHARED=OFF` |

变更记录见 `CHANGELOG.md`。

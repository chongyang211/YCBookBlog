# yc_common — 跨平台 C ABI 基础库

`yc_common` 把 `packages/common_core` 的 C++ 基础模块封装成**稳定的纯 C 接口**（前缀 `yc_`），
供 C / C++ / Kotlin(JNI) / Swift / C# / Dart(FFI) / Node(N-API) / wasm 等宿主以同一套二进制调用；
错误码与语义常量另附 C# / Python / Swift / TypeScript 四语言生成绑定（见 `scripts/bindings/`）。

```text
宿主（任意语言）
   │  只依赖 include/yc/*.h（C11）与 103 个导出符号
   ▼
packages/common_abi   C ABI 薄转换：参数校验 → struct_size 协商 → 调 core → Status 转错误码 → 输出拷贝
   │  以 OBJECT 库方式编入，产物仍是单个 yc_common 动态库 / 静态库
   ▼
packages/common_core  C++17 实现：common::codec / digest / Executor / KvStore / JobScheduler /
                      TopicBus / ByteCache、clog::LogEngine、common::net::HttpClient、common::media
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
| `yc_net.h` | HTTP 请求编排：base_url、默认头、Bearer、幂等重试（指数退避 + 抖动）、超时、取消；传输层由宿主注入，库本身不做网络 I/O | `common::net::HttpClient` |
| `yc_media.h` | 格式嗅探（MP3 / FLAC / MP4 / Ogg / Opus / WAV / AAC / 常见视频容器）、标签与封面、时长，LRC 解析与定位；全部手写解析，不依赖 TagLib | `common::media` |
| `yc_common.h` | 总头：包含以上全部 | — |
| `yc_common.hpp` | 可选 header-only C++17 包装（RAII、`std::function` 回调、`yc::Status`），不进入导出面 | — |
| `bindings/typescript/yc_common.ts` | Node / Electron 主进程的 koffi 绑定（`loadYcCommon(koffi, lib)`），不依赖本目录的 node_modules | — |
| `bindings/`（C# / Python / Swift / TS + JSON） | 错误码与语义常量的生成绑定，单源 `scripts/bindings/yc_common.yaml`；`--check` 拦漂移、`--verify-header` 对齐头文件，用法见 `scripts/bindings/README.md` | — |

`yc_net.h` / `yc_media.h` 为 P2 追加，对应导出 20 个（net 8、media 12），合计 103 个。
media 由 `YC_WITH_MEDIA` 控制，关闭后函数仍可链接但返回 `YC_E_UNSUPPORTED`，可先用 `yc_has_feature("media")` 判断。

接口约定（返回值、结构体演进、内存所有权、字符串、线程、异常、构建裁剪）集中写在
`include/yc/yc_types.h` 文件头的「ABI 总则」，各模块头文件只写例外。

## 构建与测试

```bash
cmake -S packages/common_abi -B packages/common_abi/build -G Ninja -DCMAKE_BUILD_TYPE=Debug
cmake --build packages/common_abi/build -j
ctest --test-dir packages/common_abi/build --output-on-failure
```

只引入 core 的无第三方依赖模块（json / network / 示例自动关闭），无需联网下载依赖；media 默认开启。

| 选项 | 默认 | 说明 |
|---|---|---|
| `YC_BUILD_SHARED` / `YC_BUILD_STATIC` | ON / ON（wasm 下 shared 默认 OFF） | 动态库 `yc_common` / 静态库 `yc_common_static` |
| `YC_WITH_THREADS` | ON（wasm 下 OFF） | 同步传给 core 的 `COMMON_WITH_THREADS`；关闭后执行器只支持 MANUAL，调度器返回 `YC_E_UNSUPPORTED`，日志强制同步 |
| `YC_WITH_MEDIA` | ON | 同步传给 core 的 `COMMON_WITH_MEDIA`；关闭后 `yc_media_*` / `yc_lrc_*` 返回 `YC_E_UNSUPPORTED` |
| `YC_WITH_CURL` | OFF | 用 libcurl 提供内置 HTTP 传输层（否则传输层全部由宿主注入） |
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

Node / Electron 主进程（koffi FFI，无需编译）：

```ts
import koffi from 'koffi';
import { loadYcCommon } from '<packages/common_abi>/bindings/typescript/yc_common';

const yc = loadYcCommon(koffi, koffi.load('/abs/path/libyc_common.dylib'));  // 加载时即校验 ABI major
yc.media.probeFile('/music/a.mp3');   // 'mp3'
yc.media.readInfo('/music/a.mp3');    // { title, artist, album, durationMs, cover, ... }
yc.media.parseLrc('[00:01.00]hello'); // [{ timeMs: 1000, text: 'hello', translation: null }]
```

字符串与内存的释放在绑定内部闭合，调用方拿到的都是普通 JS 值。Electron 工程的接入脚本见
`packages/app_palyer/mini-player-electron/scripts/fetch-native.cjs`。

## ABI 稳定性

- 导出白名单唯一来源：`abi/yc_common.symbols`（当前 103 个）。`abi/gen_exports.py` 生成
  `.exp`（macOS）/ `.ld`（Linux、Android）/ `.def`（Windows），`--check` 校验四者一致；
  core 的 C++ 符号不导出。
- 动态库 `SOVERSION` = ABI 主版本；产物不含构建机绝对路径（`-ffile-prefix-map`）。
- 错误码与 core 的 `common::Errc` 数值一一对应，只追加、不改值；失败详情格式为
  `"<函数名>: <原因>"`，用 `yc_last_error_message()` 读取。

## 测试矩阵

`tests/` 为单一可执行文件（按模块注册为 13 个 ctest 套件）+ 纯 C11 严格模式编译烟雾。
测试优先链接动态库，同时验证导出白名单没有遗漏。发布前跑：

| 构建 | 命令要点 |
|---|---|
| ASan / TSan / UBSan | `-DYC_SANITIZE=address\|thread\|undefined` |
| Release | `-DCMAKE_BUILD_TYPE=Release` |
| 无线程 | `-DYC_WITH_THREADS=OFF`（依赖后台线程的用例由 `YC_TEST_NO_THREADS` 跳过） |
| 仅静态库 | `-DYC_BUILD_SHARED=OFF` |
| 关闭媒体模块 | `-DYC_WITH_MEDIA=OFF`（媒体用例跳过，另验证关闭时返回 `YC_E_UNSUPPORTED`） |

## 出包

`scripts/build_package/` 提供与 palm_manager 同构的流水线（prepare → configure → build → test → verify → install → post_install → package）：

```bash
bash scripts/build_package/build_all.sh              # 当前主机原生目标
bash scripts/build_package/build_all.sh all          # 主机上可构建的全部目标；缺工具的目标记为 SKIP（不算失败）
bash scripts/build_package/build_all.sh win-x64      # 指定目标
bash scripts/build_package/pack_sdk.sh               # 聚合 mac-arm64 mac-x64 win-x64 win-ia32 为统一 SDK 包
```

| 目标 | 脚本 | 形态 | 门禁 |
|---|---|---|---|
| `mac-arm64` / `mac-x64` | `build_mac_xxx.sh` | tar.gz（dylib + 静态库 + cmake 配置） | 导出符号精确比对；`otool -L` 只许 libc++ / libSystem；ctypes 加载自检（x64 经 Rosetta） |
| `win-x64` / `win-ia32` | `build_win_xxx.sh`（mingw 交叉） | zip（dll + 导入库 + 静态库 + .def） | PE 导出表比对；只许系统 DLL |
| `linux-x64` | `build_linux_x64.sh` | tar.gz | 原生 Linux，或 `YCP_LINUX_IMAGE=<镜像>` 经 Docker；`ldd` 闭包白名单 |
| `android` | `build_android.sh`（NDK） | zip：`lib/<abi>/libyc_common.so` + 头文件 | 导出比对；只许 libc / libm / libdl / liblog |
| `wasm` | `build_wasm.sh`（emsdk） | zip：`libyc_common_static.a`（无线程） | 用 `examples/c/quickstart.c` 链接并在 node 下运行 |

产物在 `build/dist/`：`yc_common-<版本>-<目标>.tar.gz|zip`、`SHA256SUMS`、调试符号 `symbols/<版本>/<目标>/`、统一包 `yc_common-sdk-<版本>.zip`（含 `find_package` 冒烟）。
版本：`CI_VERSION`（四段）优先，否则 `yc_version.h` 三段版本 + 当天 `MMdd`。统一流水线与钩子约定见 `scripts/build_package/common.sh` 文件头。

变更记录见 `CHANGELOG.md`。

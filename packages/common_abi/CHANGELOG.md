# Changelog

本文件记录 `yc_common`（C ABI）的对外可见变化。版本号见 `include/yc/yc_version.h`。

## [Unreleased]

### 新增

- `yc_net.h`（8 个导出）：HTTP 请求编排。库本身不做网络 I/O，传输层由宿主通过 `yc_http_transport` 注入；
  负责 base_url 拼接、默认请求头、Bearer 鉴权、幂等方法重试（指数退避 + 抖动）、单次尝试超时与取消。
- `yc_media.h`（12 个导出）：媒体格式嗅探（MP3 / FLAC / M4A / MP4 / MOV / Ogg / Opus / WAV / AAC / MKV / WebM / AVI）、
  标签与封面读取、时长，LRC 歌词解析与定位。解析全部手写，不依赖 TagLib；由 `YC_WITH_MEDIA`（默认 ON）控制，
  关闭后返回 `YC_E_UNSUPPORTED`。
- `yc_common.hpp` 新增 `yc::MediaInfo`、`yc::Lrc` RAII 包装。
- `bindings/typescript/yc_common.ts`：Node / Electron 主进程的 koffi 绑定 `loadYcCommon`，加载时校验 ABI major。
- 导出白名单由 83 个增至 103 个（`abi/yc_common.symbols`），既有符号签名与语义不变。
- 构建选项 `YC_WITH_MEDIA`、`YC_WITH_CURL`（内置 libcurl 传输层，默认 OFF）。
- `scripts/build_package/`：mac-arm64 / mac-x64 / win-x64 / win-ia32 / linux-x64 / android / wasm 的出包流水线与统一 SDK 聚合脚本 `pack_sdk.sh`。

### 变更

- mingw 可移植性：`yc_types.h` 的 `YC_PRINTF_FMT` 在 mingw 下按 `gnu_printf` 做格式检查（配套 `__USE_MINGW_ANSI_STDIO=1`，使 `%zu` / `%lld` 可用）；非 mingw 宿主不受影响。

### 变更

- `tests/` 新增 `net`、`media` 套件（共 13 个 ctest 套件）；`media_fixtures.h` 程序化生成各格式样本，不依赖外部文件。
- 1.0.0 条目中的「9 个模块 / 83 个导出」为 P1 交付时的口径，本段之后以 11 个模块 / 103 个为准。

## [1.0.0] - 2026-12-29

### 新增

- 首个版本：9 个模块（base / log / codec / hash / executor / scheduler / bus / cache / kv），共 83 个导出函数，
  导出白名单见 `abi/yc_common.symbols`。
- 可选 header-only C++17 包装 `include/yc/yc_common.hpp`。
- 纯 C 示例 `examples/c/quickstart.c`。

### 架构

- C ABI 层只做薄转换，实现全部来自 `packages/common_core` 的 C++ 基础模块
  （`common::codec / digest / Executor / KvStore / JobScheduler / TopicBus / ByteCache`、`clog::LogEngine`），
  以 OBJECT 库方式编入 `yc_common` 动态库与 `yc_common_static` 静态库；core 的 C++ 符号不导出。
- 构建时只引入 core 的无第三方依赖模块（`COMMON_WITH_JSON/NETWORK/BUILD_EXAMPLES=OFF`），
  `YC_WITH_THREADS` 同步控制 core 的 `COMMON_WITH_THREADS`。

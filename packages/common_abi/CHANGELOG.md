# Changelog

本文件记录 `yc_common`（C ABI）的对外可见变化。版本号见 `include/yc/yc_version.h`。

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

# Plan — common_abi 构建目录收敛与出包产物刷新

> **Story ID**: `0`（占位；关联 spec：`spec-0-common-abi-build-consolidation.md`，Status: draft）
> **Plan Status**: draft（待 spec 评审通过后实施）
> **Author**: AI（codebuddy，基于 spec 与 2026-12-30 定向代码侦察整理）
> **Created**: 2026-12-30
> **涉及仓库**: `src/YCBookBlog`（包 `packages/common_abi/`）
> **Branch**: `feature/0-common-abi-build-consolidation`
> 📁 本 plan 存放于 `src/YCBookBlog/packages/design/v2.6.0/`（项目特殊路径约定，`plan-` 前缀）。

## 设计概述

三步走：①CMakePresets 收敛 7 个日常开发构建目录 → ②干净基线重新出包（6 平台刷新 + linux-x64 补齐）→ ③CHANGELOG 格式修复。出包流水线本身（`scripts/build_package/` 8 阶段 + `build_all.sh` + `pack_sdk.sh`）已成熟，只调用不重写。

### 侦察核实的关键事实（本 plan 的参数依据）

- **7 个顶层 `build_*` 目录实测参数**（generator 全部 Ninja；公共值：`YC_BUILD_EXAMPLES=ON`、`YC_BUILD_STATIC=ON`、`YC_BUILD_TESTS=ON`、`YC_INSTALL=ON`、`YC_WERROR=ON`、`YC_WITH_CURL=OFF`、`YC_COMMON_CORE_DIR=../common_core`）：

| 目录 | BUILD_TYPE | YC_SANITIZE | YC_WITH_MEDIA | YC_WITH_THREADS | YC_BUILD_SHARED |
|---|---|---|---|---|---|
| build_asan | Debug | address | ON | ON | ON |
| build_nomed | Debug | — | OFF | ON | ON |
| build_nt | Debug | — | ON | **OFF** | ON |
| build_rel | Release | — | ON | ON | ON |
| build_static | Release | — | ON | ON | **OFF** |
| build_tsan | Debug | thread | ON | ON | ON |
| build_ubsan | Debug | undefined | ON | ON | ON |

- **重要发现——`build/` 下 5 个子目录与顶层同名目录是"同主题、不同参数"的旧一轮手工配置**：`build/{asan,tsan,ubsan,release}` 均为 `YC_WITH_MEDIA=OFF`（顶层全 ON），`build/nothreads` 更是 `SHARED=OFF + SANITIZE=address + MEDIA=OFF` 的独特组合，与 `build_nt` 完全不同；这些目录未被任何脚本管理（出包脚本只用 `build/yc-<target>` 系列）。它们是**未跟踪**的本地产物。
- 出包脚本事实：`build_all.sh` 目标 = `mac-arm64/mac-x64/linux-x64/win-x64/win-ia32/android/wasm`（mac 主机 buildable 列表不含 linux）；`build_linux_x64.sh` 非 Linux 主机无 `YCP_LINUX_IMAGE` 时记 SKIP（非失败）；8 阶段函数在 `common.sh:204-353`。
- **dist 过期证据**：stage manifest `source_commit=26f47d1b`、`source_has_uncommitted_changes=true`、版本 `1.0.0.1229`；仓库当前 HEAD `304d7bab`。**无 linux-x64 stage**；SDK manifest 的 `targets` 仅 4 个（不含 android/wasm/linux）。
- CHANGELOG：`## [Unreleased]`（L5）下 `### 变更` 重复出现于 **L20 与 L24**；L26"`tests/` 新增 net、media 套件"应归"新增"（Unreleased 目前无 `### 新增` 小节）；L27 是口径说明条目保留在变更。
- 头文件规模：15 个头（14 个 C + 1 个 hpp），`#define YC_` 46 行（含 guard），错误码 14 条（`yc_types.h:90-103`）、枚举常量约 36 个。
- 根 `CMakeLists.txt`：`cmake_minimum_required 3.16`；option `YC_BUILD_SHARED/STATIC/WITH_THREADS/WITH_MEDIA/WITH_CURL/BUILD_TESTS/BUILD_EXAMPLES/WERROR/INSTALL` + 缓存变量 `YC_SANITIZE`/`YC_VERSION_OVERRIDE`/`YC_COMMON_CORE_DIR`；`enable_testing()` 在 `if(YC_BUILD_TESTS)` 内（L238-241）。

## 改动范围

```
# 新增
common_abi/CMakePresets.json

# 刷新（由出包脚本生成）
common_abi/build/dist/stage/{android,mac-arm64,mac-x64,wasm,win-ia32,win-x64}/**   # 全部重出
common_abi/build/dist/stage/linux-x64/**                                            # 新增（视 Docker 条件）
common_abi/build/dist/sdk/**、SHA256SUMS、symbols/<version>/

# 修改
common_abi/CHANGELOG.md   # L20/L24 合并重复「### 变更」；L26 条目归入新建「### 新增」
```

## 实施步骤

### Phase 0：清理与预设冲突处理（前置，半小时）
1. 处理 `build/` 下 5 个旧手工目录（`asan/nothreads/release/tsan/ubsan`）：它们与新 preset 的 `binaryDir build/<preset>` **同名冲突**且参数不同（旧 cache 变量会污染新 configure）。它们未被跟踪、无脚本管理 → 建议**直接删除**（`rm -rf`），**需用户确认**；`build/` 下 `yc-*` 交叉编译目录与 `dist/`/日志文件一律不动。
2. 确认 `build/{electron}` 目录保留（Electron 端 `fetch-native.cjs` 依赖 `build/electron/libyc_common.*`）。

### Phase 1：CMakePresets（半天）
3. 新增 `CMakePresets.json`（schema version 3，Ninja），7 个 preset 按上表逐一映射，命名 `asan/nomed/nt/rel/static/tsan/ubsan`，`binaryDir=${sourceDir}/build/<preset>`；公共参数用隐藏基础 preset（`hidden`）收敛。
4. 逐一 configure + build + `ctest`（现有 13 个套件应全绿），并与旧 `build_*` 产物做关键编译选项抽检（如 `strings libyc_common.*.dylib | grep -c sanitize` 类验证或对比 `CMakeCache` 快照）确认等价。

### Phase 2：干净基线重新出包（1-2 小时机器时间 + 验证）
5. **前置硬约束**：`git status` 必须干净（`source_has_uncommitted_changes=false`）。⚠️ 当前工作区含本批 design/spec/plan 文档未提交——见「待确认项」第 1 条，需用户决策。
6. `bash scripts/build_package/build_all.sh all`（mac 主机 = mac-arm64/mac-x64/win-x64/win-ia32/android/wasm 六平台）。
7. 校验 6 份 stage manifest + SDK manifest：`source_commit` = 当前 HEAD、`dirty=false`、版本按日期规则递增（`1.0.0.1229` → `1.0.0.<新日期>`，沿用现有规则不改逻辑）。
8. `pack_sdk.sh` 产物复核：SHA256SUMS 一致性、符号门禁（`ycp_check_exports`）与路径脱敏扫描通过。

### Phase 3：linux-x64 补齐（视环境）
9. 有 Docker：`YCP_LINUX_IMAGE=<镜像> bash scripts/build_package/build_linux_x64.sh`，产出纳入 SDK 聚合后重跑 `pack_sdk.sh`。
10. 无 Docker：登记风险项"环境受限待补跑"，不阻塞其余验收（脚本本身 SKIP 行为保持，不报错）。

### Phase 4：CHANGELOG 修复（半小时，独立 commit）
11. 合并 L20/L24 两个 `### 变更` 为一个；新建 `### 新增` 小节承接 L26 条目；L27 口径说明留在变更。

## 依赖关系

- 无前置 spec 依赖；`plan-0-common-abi-bindings-codegen.md` 依赖本 plan 的构建入口统一。
- 与 `plan-0-common-core-build-and-docs.md` 并行（独立 CMake 工程，但共用 common_core 源——common_abi configure 依赖 `YC_COMMON_CORE_DIR` 指向 common_core 源码，两边改 CMakeLists 互不影响各自 preset）。

## 风险与应对

| 风险 | 应对 |
|---|---|
| 出包时工作区不干净（本批文档未提交） | 见待确认项 1；两套方案：用户先提交文档 / 接受 dirty=true 并在 manifest 修订说明 |
| win/android/wasm 交叉构建依赖 mingw toolchain/Docker | 上一轮出包（26f47d1b）已在同机成功过，toolchain 文件在库；失败则按平台逐个排查，单独登记 |
| preset 与旧 `build_*` 等价性验证主观 | 用统一核对表（7 行参数 + 产物 .a/.dylib 清单 + ctest 全绿）作为客观验收 |
| 旧 `build/` 5 个子目录删除不可逆 | 均为可重建的本地产物（未跟踪），删除前 `ls` 截图留档即可 |

## 关键技术决策

- **D1**：preset 参数以 7 个旧目录 `CMakeCache.txt` 实测值为准（本 plan 参数表），隐藏基础 preset 收敛公共项。
- **D2**：`build/` 下旧手工子目录（asan/nothreads/release/tsan/ubsan）删除而非重命名让位——它们无脚本管理、可随时按 preset 重建；`build/electron` 与 `build/yc-*` 保留。
- **D3**：出包版本号沿用现有日期递增规则，不改版本逻辑；SDK manifest `targets` 是否纳入 android/wasm/linux 由 `pack_sdk.sh` 现有逻辑决定，本 plan 不改脚本聚合范围（与 spec 非目标一致）。

## 待确认项

- [ ] **出包干净基线 vs 本仓库"不 commit"工作约定**：manifest 的 `source_has_uncommitted_changes=false` 要求干净工作区，但本批 design 文档按约定不提交。请用户拍板：①先提交这批文档再出包（推荐，文档本就该入库）；②接受 dirty=true 出包并在变更摘要说明。
- [ ] `build/` 下 5 个旧手工目录删除确认（Phase 0 步骤 1）。
- [ ] linux-x64 是否具备 Docker 环境（Phase 3 分支）。
- [ ] spec 回流：`spec-0-common-abi-build-consolidation.md` 风险表"build/ 子目录与顶层重叠待核实"已核实为"旧一轮手工配置（MEDIA=OFF 等），非流水线管理"（resolved）——已同步修订记录。

## 预估复杂度

中低。约 1-1.5 个工作日（机器出包时间另计）；脚本零改动，改动仅 1 个新文件 + 1 个 CHANGELOG 修复；主要工作量在 6 平台出包验证与等价性核对。

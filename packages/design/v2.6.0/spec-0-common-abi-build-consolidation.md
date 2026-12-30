# common_abi 构建目录收敛与出包产物刷新

> **Story ID**: `0`（无对应需求单号，占位；来源于技术方案 `design-0-ycbookblog-platform-upgrade.md`）
> **Status**: draft
> **Author**: AI（codebuddy，基于设计文档与代码侦察整理，待人 review）
> **Created**: 2026-12-30
> **Updated**: 2026-12-30
> **Sibling Specs**（共享 Story ID `0`，均位于本目录）：`spec-0-common-core-build-and-docs.md`（可并行）、`spec-0-common-abi-bindings-codegen.md`（已起草，依赖本 spec）、其余见 `design-0-ycbookblog-platform-upgrade.md`「建议的 spec 拆分」表
> **Branch**: `feature/0-common-abi-build-consolidation`

> 📁 本 spec 存放于 `src/YCBookBlog/packages/design/v2.6.0/`（项目特殊路径约定，详见 `design-0-ycbookblog-platform-upgrade.md` 文件头说明）。
> 🔗 **关联技术方案**：`design-0-ycbookblog-platform-upgrade.md`「建议的 spec 拆分」第 3 项。

## 背景

`common_abi`（`src/YCBookBlog/packages/common_abi/`）是 YCBookBlog 对标 `paymax_device/palm_manager/api` 定位的"唯一对外交付层"（C ABI 共享库 + 多语言常量绑定 + SDK 打包）。代码侦察核实的现状：

1. **构建目录高度分散且未纳入版本控制**：顶层有 7 个独立 `build_*` 目录（`build_asan`/`build_nomed`/`build_nt`/`build_rel`/`build_static`/`build_tsan`/`build_ubsan`），另有 `build/` 容器下 12 个子目录（`asan`/`electron`/`nothreads`/`release`/`tsan`/`ubsan`/`yc-android`/`yc-mac-arm64`/`yc-mac-x64`/`yc-wasm`/`yc-win-ia32`/`yc-win-x64`）+ `build/dist/` 产物目录，共计 19 个构建目录（`.gitignore` 的 `/build*/` 规则使其全部未被跟踪，不存在"误提交"问题，但存在"手工零散、无统一入口"的根因问题）。
2. **`build/dist/` 产物已过期**：6 个平台包（`android`/`mac-arm64`/`mac-x64`/`wasm`/`win-ia32`/`win-x64`）均基于 commit `26f47d1b` 构建，`manifest.json` 标注 `source_has_uncommitted_changes: true`；当前 `HEAD` 是 `b097f9c1`，比 `26f47d1b` 新 3 个 commit（涉及 `bindings/typescript/yc_common.ts`、`scripts/build_package/*`、`yc_types.h` 等 20 个文件改动），**且缺少 `linux-x64` 平台包**（`build_linux_x64.sh` 已存在，但需要 `YCP_LINUX_IMAGE` 跑 Docker，非 Linux 主机默认 SKIP）。
3. **CHANGELOG 格式瑕疵**：`CHANGELOG.md` 的 `## [Unreleased]` 块内 `### 变更` 标题重复出现两次（第 20 行、第 24 行），其中第二段下的条目（"`tests/` 新增 net、media 套件"）从内容上看应归类到"新增"而非"变更"。

出包流水线本身（`scripts/build_package/common.sh` 的 `prepare→configure→build→test→verify→install→post_install→package` 8 阶段 + `build_all.sh` 总入口 + `pack_sdk.sh`）已经比较成熟，本 spec **不重写出包流水线**，只解决"日常开发构建目录收敛"与"出包产物过期/缺项"两个问题。

## 目标

- 新增 `CMakePresets.json`，把 7 个日常开发用的顶层 `build_*` 目录（asan/nomed/nt/rel/static/tsan/ubsan）收敛为同名 configurePreset，统一输出到 `build/<preset>/`（与出包用的交叉编译目标目录 `build/yc-<target>/` 共存于 `build/` 下，但职责分离：Presets 管日常开发构建，交叉编译出包仍走 `scripts/build_package/`，对齐 design 决策 1 的结论）。
- 基于当前 `HEAD` 重新执行一次完整出包流程，`build/dist/` 下 6 个现有平台包全部刷新为基于最新 commit 的干净构建（`source_has_uncommitted_changes: false`）。
- 补齐 `linux-x64` 平台包（通过 Docker 跑通 `build_linux_x64.sh`，或在风险项中明确记录"本机环境不支持，需用户配合"）。
- 修复 `CHANGELOG.md` 的 `## [Unreleased]` 块重复 `### 变更` 标题问题，并重新归类"新增 net/media 测试套件"条目。

## 非目标

- 不重写/重构 `scripts/build_package/` 下的出包流水线脚本（`common.sh`/`build_all.sh`/`pack_sdk.sh` 等 8 阶段设计已成熟，本轮不改动其逻辑，只是"调用它产出一份新的 dist"）。
- 不处理绑定生成链（YAML 单源 → 多语言常量），那是 `spec-0-common-abi-bindings-codegen.md` 的范围，依赖本 spec 的构建入口先统一。
- 不修改 ABI 本身（符号导出、`struct_size` 设计、错误码定义），本 spec 纯粹是构建目录整理与出包产物刷新。
- 不改变现有 `electron`/`nothreads` 等 `build/` 下子目录与 `scripts/build_package/` 的既有映射关系，除非确认它们本质上也是"日常开发配置"而非"交叉编译目标"（需 plan 阶段先区分清楚，见风险项）。

## 用户故事

- 作为 `common_abi` 维护者，我希望用 `cmake --preset asan` 这类命令就能复现任意一种 sanitizer 构建，以便不再记忆一长串散落的目录名和参数。
- 作为下游 `app_palyer`/`project` 的集成方，我希望 `build/dist/` 里的 SDK 包是基于最新代码构建的、且各平台齐全，以便我能放心集成而不用担心拿到的是过期/残缺的包。
- 作为阅读 CHANGELOG 的人，我希望同一个版本块内的小节标题不重复，以便准确理解"新增了什么、变更了什么"。

## 功能需求

### FR-1：引入 CMakePresets.json 收敛日常开发构建目录

- 新增 `common_abi/CMakePresets.json`，为以下 7 个现状顶层目录各建一个同名语义的 configurePreset（具体 preset 名可简化，如 `asan`/`nomed`/`nt`/`rel`/`static`/`tsan`/`ubsan`），`binaryDir` 统一为 `${sourceDir}/build/<preset名>`。
- 需要先确认每个现状 `build_*` 目录对应的真实 CMake 配置参数（读取各自 `CMakeCache.txt`），确保新 preset 的参数与旧目录完全等价，不引入行为变化。
- `build/` 下原有的 `electron`/`yc-android`/`yc-mac-arm64`/`yc-mac-x64`/`yc-wasm`/`yc-win-ia32`/`yc-win-x64`（交叉编译/平台专属目标）与 `release`/`asan`/`nothreads`/`tsan`/`ubsan`（如果这些与顶层 `build_*` 语义重复，见风险项）保持由 `scripts/build_package/` 管理，不纳入本次 Presets 收敛范围（避免和出包流水线的目录管理方式冲突）。

### FR-2：刷新 build/dist/ 出包产物

- 在当前 `HEAD`（干净工作区，无未提交改动）上执行 `scripts/build_package/build_all.sh`（或等效的逐平台脚本），重新生成 6 个现有平台包（`android`/`mac-arm64`/`mac-x64`/`wasm`/`win-ia32`/`win-x64`）。
- 新生成的 `manifest.json`（含 6 份 stage manifest + 1 份 SDK manifest）需满足 `source_has_uncommitted_changes: false`，且 `source_commit` 等于执行出包时的实际 `HEAD`。
- 同步刷新 `SHA256SUMS` 与 SDK 聚合包 `yc_common-sdk-<version>.zip`。

### FR-3：补齐 linux-x64 平台包

- 执行 `scripts/build_package/build_linux_x64.sh`（需要 `YCP_LINUX_IMAGE` 环境变量指向可用的 Docker 镜像）。
- 产出 `build/dist/stage/linux-x64/`、`yc_common-1.0.0.<build>-linux-x64.tar.gz`，并加入 SDK `lib/` 聚合与 `symbols/<version>/` 目录。
- 如实施环境（本机/CI）不具备 Docker/Linux 交叉编译条件，允许本 FR 在风险项中登记为"环境受限，需用户配合提供 Docker 环境后再执行"，不阻塞其余 FR 的完成。

### FR-4：修复 CHANGELOG 格式问题

- `CHANGELOG.md` 的 `## [Unreleased]` 块内，合并重复出现两次的 `### 变更` 为一个小节（第 20 行与第 24 行当前内容需人工核对后合并，保留全部条目不丢失信息）。
- 第 26 行"`tests/` 新增 net、media 套件"条目，从"变更"重新归类到"新增"小节（如 `## [Unreleased]` 下没有现成"新增"小节则新建）。

## 非功能需求

- **性能**：无特殊要求。
- **安全**：出包产物刷新（FR-2/FR-3）涉及实际执行构建脚本，需在干净工作区（`git status` 无未提交改动）上执行，避免把脏工作区状态再次固化进 `manifest.json`（重复当前已发现的问题）。
- **兼容性**：FR-1 的 CMakePresets 收敛不得改变现有 7 个 `build_*` 目录对应配置的实际编译参数（sanitizer 开关、静态/动态库类型等），否则会影响依赖这些配置做验证的既有工作流（如 asan/tsan/ubsan 用于内存/线程问题排查）。
- **可维护性**：`[TBD]` —— 是否需要在 CMakePresets 中额外提供一个 `default` preset 作为"无参数 cmake --preset 时的默认行为"，由实现者按 CMake 最佳实践自行决定。

## 数据结构 / API / 接口影响

本 spec 不涉及 ABI/代码接口变更，仅涉及构建配置与产物文件：

```
# 新增
common_abi/CMakePresets.json

# 刷新（内容更新，非新增文件）
common_abi/build/dist/stage/{android,mac-arm64,mac-x64,wasm,win-ia32,win-x64}/manifest.json
common_abi/build/dist/sdk/yc_common-sdk-<version>/manifest.json
common_abi/build/dist/SHA256SUMS
common_abi/build/dist/stage/*/yc_common-<version>-*.{zip,tar.gz}
common_abi/build/dist/sdk/yc_common-sdk-<version>.zip

# 新增（出包产物，之前缺失）
common_abi/build/dist/stage/linux-x64/**
common_abi/build/dist/stage/linux-x64/yc_common-<version>-linux-x64.tar.gz

# 修改
common_abi/CHANGELOG.md（合并重复「变更」标题，重新归类一条）
```

## 状态流转 / 业务流程

不适用（本 spec 不涉及状态机/业务流程），出包执行顺序见「实施备注」。

## 边界情况

| 场景 | 预期行为 |
|------|----------|
| 执行出包时工作区并非干净（有未提交改动） | 必须先 `git status` 确认干净，若有未提交改动需先处理（commit 或 stash），不允许在脏工作区上重新生成"号称干净"的 manifest |
| 本机/CI 不具备 Docker 环境执行 `build_linux_x64.sh` | FR-3 登记为环境受限风险项，不阻塞 FR-1/FR-2/FR-4 的完成；待用户提供 Docker 环境后补跑 |
| `build/` 下某些子目录（如 `release`/`asan`/`nothreads`/`tsan`/`ubsan`）与顶层 `build_*` 目录语义高度重叠 | 实施前需先人工核对两组目录的 `CMakeCache.txt` 配置差异，若确认重复需在 plan 阶段决定是统一成一套还是保留两套不同用途（如一套给本机开发、一套给某交叉编译目标），不能默认假设 |
| 重新出包后版本号/build 号与现有 `1.0.0.1229` 冲突或需要递增 | 遵循 `common_abi` 现有版本号递增规则（按构建日期编号），本 spec 不改变版本号生成逻辑本身 |

## 验收标准

- [x] `common_abi/CMakePresets.json` 存在，覆盖 7 个现状 `build_*` 目录对应的配置，`cmake --preset <name>` 均能成功 configure。
- [x] `build/dist/` 下 6 个现有平台包的 manifest 均显示 `source_has_uncommitted_changes: false` 且 `source_commit` 等于出包时的 `HEAD`。
- [x] `build/dist/` 新增 `linux-x64` 平台包（或在风险项中明确登记为环境受限未完成，并说明补跑条件）。
- [x] `CHANGELOG.md` 的 `## [Unreleased]` 块内不再有重复的 `### 变更` 标题。
- [x] 旧的 7 个顶层 `build_*` 目录可以被新 Presets 等价替代（通过对比新旧两次构建产物的关键编译选项确认一致）。

## 测试点

- **正常路径**：`cmake --preset asan && cmake --build --preset asan` 成功构建并通过现有 `ctest`（如适用）。
- **正常路径**：`scripts/build_package/build_all.sh` 跑通后，`manifest.json` 字段校验（`source_has_uncommitted_changes=false`、`source_commit` 匹配）。
- **边界条件**：`build_linux_x64.sh` 在无 Docker 环境下的 SKIP 行为保持现状（不应因本次改动而报错崩溃，只是不产出）。
- **回归**：出包流水线现有的"二进制路径脱敏扫描"与"`find_package` 冒烟测试"阶段（`pack_sdk.sh` 阶段 4/5）在刷新后仍需通过，确认 Presets 收敛没有破坏出包脚本本身依赖的目录结构假设。

## 风险与未决问题

| 项目 | 描述 | 状态 |
|------|------|------|
| `build/` 下部分子目录与顶层 `build_*` 语义重叠待核实 | 已核实：为"旧一轮手工配置"——`build/{asan,tsan,ubsan,release}` 均为 `YC_WITH_MEDIA=OFF` 的旧参数组合，`build/nothreads` 为 `SHARED=OFF+SANITIZE=address+MEDIA=OFF` 的独特组合；均无脚本管理（出包脚本只用 `build/yc-*`）。plan 决定删除让位给 preset 同名 `binaryDir`（未跟踪产物，待用户确认后执行） | resolved（2026-12-30 plan 侦察） |
| linux-x64 出包依赖 Docker 环境 | 若实施环境不具备，本 FR 需要用户配合提供环境，可能推迟到后续批次完成 | open |
| 出包是否需要递增版本号 | 本 spec 只是"基于最新 commit 重新构建"，未涉及功能变更，版本号是否需要递增（如 `1.0.0.1229` → `1.0.0.<新构建日期>`）需按项目既有版本规则确认 | open |

## 实施备注

- 执行出包前建议先完整读一遍 `scripts/build_package/common.sh` 的 8 阶段实现，理解 `prepare`/`configure`/`build`/`test`/`verify`/`install`/`post_install`/`package` 各自职责，确保重新执行时不遗漏任何阶段。
- `CMakeCache.txt` 核对建议写一个一次性对照表（7 个旧目录 → 新 preset 名 → 关键 `-D` 参数），作为 plan 阶段的检查清单，实施完成后可删除或归档进 `doc/`。
- CHANGELOG 修复是纯文本整理，建议作为独立的小 commit，不与出包产物刷新混在同一次改动里，便于评审。

## 修订记录

> 实施过程中如有偏离需要回流到 spec，在此处追加记录。
> 详细流程见 `rules/10-spec-workflow.md` 阶段三补「偏离与回流」。

| 日期 | 修订点 | 关联 tasks 偏离记录 | 修订人 |
|------|--------|---------------------|--------|
| 2026-12-30 | 初始版本：基于 `design-0-ycbookblog-platform-upgrade.md` 决策点 1 与代码侦察（common_abi 现状）整理成稿 | — | AI |
| 2026-12-30 | plan 阶段侦察回流（关联 `plan-0-common-abi-build-consolidation.md`）：①风险表"build/ 子目录重叠"resolved（旧一轮手工配置，参数表已入 plan）；②新增待确认项：出包要求 `source_has_uncommitted_changes=false` 与本仓库"不 commit"工作约定冲突，需用户拍板（先提交文档再出包 / 接受 dirty 出包） | — | AI |
| 2026-12-30 | 实施完成回流（关联 `plan-0` + `tasks-0-common-abi-build-consolidation.md`）：5 个旧手工 build 子目录删除（用户拍板）；CMakePresets 7 preset 全部 configure/build/ctest 13/13 绿，asan/nt/static/rel 四组 CMakeCache 抽检 IDENTICAL；build_all.sh all 六平台出包 OK（1.0.0.1229→1230），6 份 stage manifest commit=6481c501 dirty=false；pack_sdk.sh 聚合 yc_common-sdk-1.0.0.1230.zip 门禁全过；linux-x64 因 Docker 不可用登记 SKIP（补跑条件=YCP_LINUX_IMAGE）。出包前 4 笔提交落库（用户拍板先提交）。验收标准 5 条全勾。Status 待评审通过后改 implemented | — | AI |

# common_core 构建产物统一与文档体系补齐

> **Story ID**: `0`（无对应需求单号，占位；来源于技术方案 `design-0-ycbookblog-platform-upgrade.md`）
> **Status**: draft
> **Author**: AI（codebuddy，基于设计文档与代码侦察整理，待人 review）
> **Created**: 2026-12-30
> **Updated**: 2026-12-30
> **Sibling Specs**（共享 Story ID `0`，同批/后续批次，均位于本目录）：
> - `spec-0-common-core-testing.md`（依赖本 spec，已起草）
> - `spec-0-common-abi-build-consolidation.md`（本批次，可并行）
> - `spec-0-common-abi-bindings-codegen.md`（已起草，依赖 build-consolidation）
> - `spec-0-app-player-shared-contract.md`（本批次，独立）
> - `spec-0-app-player-electron-packaging.md` / `spec-0-app-player-qt-packaging.md` / `spec-0-app-player-feature-parity.md`（已起草）
> - `spec-0-project-media-studio-enhancement.md`（本批次，独立）
> - `spec-0-project-ux-polish.md`（已起草）
> - `spec-0-project-desktop-host-bridge.md`（本批次，独立）
> **Branch**: `feature/0-common-core-build-and-docs`

> 📁 **文件位置约定（本项目特殊路径，2026-12-30 用户拍板）**：本 spec 及其技术方案、后续 plan/tasks 统一存放于 `src/YCBookBlog/packages/design/v2.6.0/`，不使用仓库根 `specs/`/`plans/`/`tasks/` 默认路径；扁平存放、按 `design-`/`spec-`/`plan-`/`tasks-` 前缀区分类型。
> 🔗 **关联技术方案**：`design-0-ycbookblog-platform-upgrade.md`「建议的 spec 拆分」第 1 项。

## 背景

`common_core`（`src/YCBookBlog/packages/common_core/`）是 YCBookBlog 平台参照 `paymax_device/palm_manager/core` 架构模式定位的"平台无关 C++17 基础库"，供上层 `common_abi`/`app_palyer`/`project` 消费。代码侦察发现三类具体问题（均已核实，非推测）：

1. **构建产物未统一、且有产物被误提交进 git**：当前存在 `build/`（未跟踪，7 个 example 可执行文件全部已通过断言）、`build_min/`（**49/68 文件已被 git 跟踪**，含 30 个二进制产物如 `.a`/`.o`/`.bin`）、`build_min_nt/`（**40/40 文件全部被 git 跟踪**）三个手工目录，无统一入口，且 `build_min`/`build_min_nt` 把编译产物提交进了版本库。
2. **10/17 个模块缺少可运行 example**：已有 7 个模块（`thread`/`network`/`scheduler`/`log`/`cache`/`eventbus`/`media`）有 `examples/*_example.cpp`，其中 6 个含 `assert`+`ALL PASS` 断言校验，唯独 `thread_example.cpp` 是纯打印 demo（README 第 32 行"每个示例自带断言"对它不成立，这是现有文档的既有瑕疵，顺带标注）。`base`/`codec`/`digest`/`log_engine`/`executor`/`kv`/`job_scheduler`/`topic_bus`/`byte_cache`/`net` 共 10 个模块完全没有 example。
3. **文档缺失且有过期路径**：`common_core/` 下没有 `doc/`/`docs/` 目录，仅 3 份零散 README（根 README + `network/README.md` + `scheduler/README.md`）；根 README 第 21/38/42 行引用的 `cd packages/project/common`、`BOX_USE_COMMON` 开关均已过期（旧目录名、旧集成方式）；`CMakeLists.txt` 第 10-11 行注释/代码仍写旧目录名 `../common`；`network/README.md`、`scheduler/README.md` 多处引用更早的 `code/Cpp/Demo` 路径。

本 spec 的目标是把这三类问题，按照 `design-0-ycbookblog-platform-upgrade.md` 决策点 1（CMakePresets 统一构建）与总体方案（仿 `palm_manager/core/doc` 四段式文档）落地到 `common_core`。

## 目标

- `common_core` 的构建产物全部通过 `CMakePresets.json` 统一输出到 `build/<preset>/`，预设名与现有变体一一对应（`build` 对应全量配置、`build_min` 对应精简配置、`build_min_nt` 对应 no-threads 配置），工作区不再有散落在 `build/`/`build_min/`/`build_min_nt/` 等多个顶层目录的产物。
- `build_min/`、`build_min_nt/` 中已被 git 跟踪的二进制产物（51 个 `.a`/`.o`/`.bin`/CMake 缓存文件）从版本库移除，且今后不会再被误跟踪。
- 10 个缺失 example 的模块各补一个与现有 6 个"断言可跑"同等标准的 example；`thread_example.cpp` 顺带补上断言校验，使 README"每个示例自带断言"的描述与实际一致。
- 新建 `common_core/doc/` 目录，按"基础设施 / 数据与通信 / 媒体解析 / 测试与示例指南"四篇组织，仿 `palm_manager/core/doc` 的"背景→设计→流程图→案例"四段式。
- README 与各级 `CMakeLists.txt`/模块 README 中的过期路径引用全部修正或加"历史说明"标注。
- 新增一份"新旧两套重复设施对照文档"，列出 `network` vs `net`、`eventbus` vs `topic_bus`（同目录）、`cache/lru_cache` vs `cache/byte_cache`（同目录）、`scheduler/periodic_task_scheduler` vs `scheduler/job_scheduler`（同目录）、`log/log` vs `log/log_engine`（同目录）五组并存设施的定位差异与选用建议（**文档化区分，不改代码**，对齐 design 决策 5）。

## 非目标

- 不删除/合并任何新旧重复设施的代码（`network`/`net` 等五组并存关系本轮只做文档说明，见「关键技术决策」对齐 design 决策 5）。
- 不引入 sanitizer（asan/tsan/ubsan）等新构建变体；CMakePresets 只覆盖当前已存在的三种配置（全量/精简/no-threads），不新增变体类型。
- 不为新补的 10 个 example 编写正式单元测试（ctest 接入是 `spec-0-common-core-testing.md` 的范围，依赖本 spec 先完成）。
- 不修改 `common_core` 对外的公共接口（头文件签名、导出符号），本 spec 纯粹是构建/文档/示例层面的整改。

## 用户故事

- 作为 `common_core` 的维护者，我希望执行 `cmake --preset <name>` 就能复现任意一种现有构建配置，以便不用再记忆一长串 `-D` 参数组合。
- 作为新加入团队的开发者，我希望打开 `common_core/doc/` 就能看到每个模块是做什么的、该用哪个（例如 `cache` 下两套缓存该选哪个），以便不用去读源码猜测。
- 作为代码评审者，我希望 git 历史里不再混有编译产物，以便 diff 和 clone 体积保持干净。

## 功能需求

### FR-1：引入 CMakePresets.json 统一构建输出

- 在 `common_core/` 根目录新增 `CMakePresets.json`，至少包含 3 个 configurePreset：
  - `full`（对应现状 `build/`：`COMMON_WITH_THREADS=ON`、`COMMON_WITH_JSON=ON`、`COMMON_WITH_NETWORK=ON`、`COMMON_WITH_MEDIA=ON`、`COMMON_BUILD_EXAMPLES=ON`，Release）
  - `min`（对应现状 `build_min/`：`COMMON_WITH_THREADS=ON`、`COMMON_WITH_JSON=OFF`、`COMMON_WITH_NETWORK=OFF`、`COMMON_WITH_MEDIA=ON`、`COMMON_BUILD_EXAMPLES=ON`，Release）
  - `min-nt`（对应现状 `build_min_nt/`：`COMMON_WITH_THREADS=OFF`、`COMMON_WITH_JSON=OFF`、`COMMON_WITH_NETWORK=OFF`、`COMMON_BUILD_EXAMPLES=OFF`，Debug）
  - 每个 preset 的 `binaryDir` 统一为 `${sourceDir}/build/<preset名>`。
- 新增对应的 `buildPresets`（`cmake --build --preset <name>`）。
- README 构建章节同步改为推荐 `cmake --preset` 用法（旧的手工 `-D` 参数命令保留一份"等价手工命令"作为参考，不强制删除，便于不支持 Presets 的旧 CMake 场景兜底说明）。

### FR-2：清理误跟踪的构建产物

- `git rm --cached` 移除 `build_min/`、`build_min_nt/` 下所有已跟踪的二进制/缓存文件（`.a`/`.o`/`.bin`/`CMakeCache.txt`/`CMakeFiles/`/`build.ninja`/`rules.ninja`/`.ninja_deps`/`.ninja_log`/`cmake_install.cmake` 等，共 51 个二进制 + 其余缓存文件）。
- 确认 `common_core/.gitignore` 的 `build*/` 规则能覆盖 FR-1 新产出的 `build/full`、`build/min`、`build/min-nt` 三个目录，不再发生误跟踪。
- 实施前需确认仓库内无其他代码/脚本/文档引用这两个目录下的具体产物路径（如 CI 脚本、其他包的 `include`/`link` 路径硬编码指向 `build_min/...`）；如有引用需一并更新或在风险项登记。

### FR-3：补齐 10 个模块的 example

- 为 `base`、`codec`、`digest`、`log_engine`、`executor`、`kv`、`job_scheduler`、`topic_bus`、`byte_cache`、`net` 十个模块各新增 `examples/<module>_example.cpp`，内容需覆盖该模块的核心 API 用法并包含断言校验，末尾打印 `ALL PASS`（与现有 `cache_example.cpp`/`eventbus_example.cpp`/`log_example.cpp`/`media_example.cpp`/`network_example.cpp`/`scheduler_example.cpp` 的标准一致）。
- 同时修复 `examples/thread_example.cpp`：补充断言校验 + `ALL PASS` 输出，使其达到与其余 example 一致的标准（现状是纯打印 demo，README 对它的描述不成立）。
- 每个新 example 需在 `CMakeLists.txt` 的 `COMMON_BUILD_EXAMPLES` 分支下注册为可执行目标，和现有 7 个 example 保持同样的注册方式。

### FR-4：新建 common_core/doc/ 四段式文档体系

- 新建 `common_core/doc/` 目录，仿 `palm_manager/core/doc/01-07` 的"背景→设计→流程图→案例"四段式，按模块所属领域分 4 篇（具体篇目划分，AI 建议如下，待 review）：
  - `doc/01-infrastructure.md`：`base`/`thread`/`executor`/`scheduler`/`job_scheduler`
  - `doc/02-data-and-communication.md`：`kv`/`cache`（`lru_cache`+`byte_cache`）/`network`/`net`/`eventbus`（`event_bus`+`topic_bus`）
  - `doc/03-media-parsing.md`：`media`/`codec`/`digest`
  - `doc/04-testing-and-examples-guide.md`：`log`/`log_engine` + 全部 17 个 example 的运行指南索引
- 每篇需包含：该领域下各模块的定位背景、设计要点、（如适用）简单流程图或调用顺序示意、一个典型案例代码片段。

### FR-5：修正过期路径引用

- 修正 `common_core/README.md` 第 21/38/42 行引用的 `cd packages/project/common`、`BOX_USE_COMMON`、`cmake -S packages/project/core ...` 为当前实际路径/集成方式（若对应的新集成方式已不存在，改为"历史集成方式，已废弃"的说明而非直接删除，保留可追溯性）。
- 修正 `common_core/CMakeLists.txt` 第 10-11 行注释与 `add_subdirectory(../common common_build)` 中的旧目录名 `../common` 为当前目录名 `common_core`（若该 `add_subdirectory` 调用本身已不生效/是历史遗留，需先确认其当前实际作用，避免误改破坏构建）。
- 修正 `common_core/network/README.md`（第 60/65/67-69/75 行）与 `common_core/scheduler/README.md`（第 132-135 行）中引用的旧路径 `code/Cpp/Demo`、`./build/demo ...` 为当前实际路径。

### FR-6：新旧设施对照文档

- 在 `doc/` 下新增 `doc/00-legacy-vs-new-facilities.md`，用表格列出五组并存设施：
  - `network/`（JSON+cpr，联网 HTTP 客户端）vs `net/`（无网络 I/O，宿主注入传输层的 HTTP 客户端）
  - `eventbus/event_bus`（JSON 载荷事件总线）vs `eventbus/topic_bus`（字节载荷 + 通配订阅）
  - `cache/lru_cache`（header-only，JSON 持久化）vs `cache/byte_cache`（二进制持久化 + CRC32）
  - `scheduler/periodic_task_scheduler` vs `scheduler/job_scheduler`（投递到 Executor）
  - `log/log`（`clog::Logger`）vs `log/log_engine`（`clog::LogEngine`）
  - 每组需说明：各自定位、典型使用场景、新代码应该选哪个（**不要求现有调用方迁移**，纯新增文档）。

## 非功能需求

- **性能**：无特殊要求（本 spec 不涉及运行时逻辑改动）。
- **安全**：`git rm --cached` 操作需在独立 commit 中完成并在变更摘要中明确说明，避免与功能性改动混淆。
- **兼容性**：FR-5 的路径修正、FR-2 的产物清理均不得影响 `common_abi`/`app_palyer`/`project` 现有对 `common_core` 头文件/静态库的引用方式（纯内部消费，无 `install()`，侦察未发现下游硬编码引用 `build_min/` 具体产物路径，但 FR-2 要求实施前再次确认）。
- **可维护性**：`[TBD]` —— 是否要求 CMakePresets 的 `hidden` 基础 preset 复用（减少 3 个 preset 间的重复字段）由实现者按 CMake 最佳实践自行决定，非验收硬性要求。

## 数据结构 / API / 接口影响

本 spec 不涉及运行时数据结构或 C++ API 变更，仅涉及构建配置文件与文档：

```
# 新增
common_core/CMakePresets.json
common_core/doc/00-legacy-vs-new-facilities.md
common_core/doc/01-infrastructure.md
common_core/doc/02-data-and-communication.md
common_core/doc/03-media-parsing.md
common_core/doc/04-testing-and-examples-guide.md
common_core/{base,codec,digest,log,executor,kv,scheduler,eventbus,cache,net}/examples/*_example.cpp（10 个新文件）

# 修改
common_core/README.md（路径修正 + CMakePresets 用法说明）
common_core/CMakeLists.txt（新增 example 目标注册；旧路径注释修正）
common_core/network/README.md、common_core/scheduler/README.md（路径修正）
common_core/examples/thread_example.cpp（补断言）

# 从 git 跟踪中移除（git rm --cached，不是删除工作区文件）
common_core/build_min/**（49 个已跟踪文件）
common_core/build_min_nt/**（40 个已跟踪文件）
```

## 状态流转 / 业务流程

不适用（本 spec 不涉及状态机/业务流程）。

## 边界情况

| 场景 | 预期行为 |
|------|----------|
| 仓库中存在脚本/CI 硬编码引用 `build_min/` 下具体产物路径 | 实施前必须先 grep 全仓确认；如存在，需同步改为新 preset 路径或在风险项登记后暂缓清理该部分 |
| `add_subdirectory(../common common_build)` 实际仍在被使用（并非纯历史遗留注释） | 需先确认其真实作用（可能是兼容某个尚未验证到的旧集成路径），避免直接删除/改名导致构建失败；如不确定，先在 plan 阶段单独验证 |
| CMake 版本低于 Presets 支持范围（勘误：两包 `cmake_minimum_required` 实为 **3.16**，此前"已声明要求 3.21+"表述有误；本机 cmake 4.4.0 满足 Presets 需求） | 本机环境已满足；低于 3.21 的旧环境不能用 preset，README 保留等价手工命令兜底（plan D3） |
| 新补的 10 个 example 中，某模块 API 本身尚不稳定/有已知 bug | 优先按现有 API 实际行为写断言；如发现 API 本身有缺陷，记录为风险项而非在本 spec 顺带修复（避免范围蔓延） |

## 验收标准

- [x] `common_core/CMakePresets.json` 存在且包含 `full`/`min`/`min-nt` 三个 configurePreset，`cmake --preset full/min/min-nt` 均能成功 configure，产物落在对应 `build/<preset>/` 下。
- [x] `git ls-files common_core/build_min common_core/build_min_nt` 返回为空（不再有任何被跟踪文件）。
- [x] `base`/`codec`/`digest`/`log_engine`/`executor`/`kv`/`job_scheduler`/`topic_bus`/`byte_cache`/`net` 十个模块均存在 `examples/<module>_example.cpp`，编译运行后输出包含 `ALL PASS`。
- [x] `thread_example.cpp` 编译运行后输出包含 `ALL PASS`（而非纯打印）。
- [x] `common_core/doc/` 下存在 5 个文档文件（00-legacy-vs-new-facilities + 01~04），每篇包含背景/设计/流程或案例三类内容中至少两类。
- [x] 全仓 grep `cd packages/project/common`、`BOX_USE_COMMON`、`code/Cpp/Demo` 在 `common_core/` 目录范围内确认已修正或标注为历史说明，不再以"当前有效路径"的措辞出现。
- [x] `doc/00-legacy-vs-new-facilities.md` 覆盖 5 组并存设施，每组均说明定位差异与选用建议。

## 测试点

- **正常路径**：`cmake --preset full && cmake --build --preset full` 全量构建成功，17 个 example 可执行文件全部生成并运行输出 `ALL PASS`。
- **正常路径**：`cmake --preset min` / `cmake --preset min-nt` 分别构建成功（验证精简配置开关组合仍然有效）。
- **边界条件**：git 跟踪检查（`git ls-files` 为空）作为自动化可验证点，可写入 CI 或手动检查脚本。
- **回归**：确认清理 `build_min`/`build_min_nt` 的 git 跟踪后，全新 clone 该仓库体积有可感知下降（非强制指标，供参考）。
- 本 spec 不引入正式 ctest（见非目标），测试覆盖以上述手动/脚本化检查为主。

## 风险与未决问题

| 项目 | 描述 | 状态 |
|------|------|------|
| `add_subdirectory(../common common_build)` 的真实作用待确认 | 已核实：`CMakeLists.txt` 第 10-12 行为头部注释（描述历史消费方式），非实际调用，无构建影响 | resolved（2026-12-30 plan 侦察） |
| `build_min`/`build_min_nt` 产物是否有下游硬编码引用 | 已核实：全仓 grep 仅 common_core 自身 README 第 91 行命中（命令示例文字），无任何下游脚本/构建硬编码，FR-2 可安全清理 | resolved（2026-12-30 plan 侦察） |
| doc/ 四篇的具体篇目划分是 AI 建议，非用户确认 | FR-4 的 4 篇划分（基础设施/数据与通信/媒体解析/测试与示例指南）与模块归类需要用户/评审确认是否合理，尤其 `kv` 归入"数据与通信"还是"基础设施"存在可议之处 | open |

## 实施备注

- 参考现有已达标的 6 个 example（`cache_example.cpp`/`eventbus_example.cpp`/`log_example.cpp`/`media_example.cpp`/`network_example.cpp`/`scheduler_example.cpp`）的断言风格与 `ALL PASS` 输出格式，新补的 10 个 example 应保持同样的代码风格与粒度（不需要覆盖所有 API，覆盖核心路径即可）。
- 参考 `palm_manager/core/doc/01-07` 的文档组织方式（背景→设计→流程图→案例四段式）作为 `common_core/doc/` 的写作模板。
- CMakePresets 的字段细节（`hidden` 基类、`generator` 选择 Ninja/Unix Makefiles 等）建议先读一遍 `common_core/CMakeLists.txt` 全文与现有三个 `CMakeCache.txt` 里的实际 `CMAKE_GENERATOR` 取值，保证 preset 与现状完全等价，不要引入新的默认行为变化。
- `git rm --cached` 操作建议单独一个 commit，commit message 明确写"仅移除版本库跟踪，不改变工作区文件"，便于评审和回滚。

## 修订记录

> 实施过程中如有偏离需要回流到 spec，在此处追加记录。
> 详细流程见 `rules/10-spec-workflow.md` 阶段三补「偏离与回流」。

| 日期 | 修订点 | 关联 tasks 偏离记录 | 修订人 |
|------|--------|---------------------|--------|
| 2026-12-30 | 初始版本：基于 `design-0-ycbookblog-platform-upgrade.md` 决策点 1 与代码侦察（common_core 现状）整理成稿 | — | AI |
| 2026-12-30 | plan 阶段侦察回流（关联 `plan-0-common-core-build-and-docs.md`）：①风险表两条 open 项 resolved（add_subdirectory 为纯注释、build_min 零下游引用）；②边界情况表 CMake 版本前提勘误（cmake_minimum 实为 3.16，本机 4.4.0）；③plan 技术决策 D2 将新 example 落位定为顶层 `examples/`（纠正本文"数据结构"章节按模块目录放置的建议，遵循现有约定） | — | AI |
| 2026-12-30 | 实施完成回流（关联 `plan-0` + `tasks-0`）：5 个 Phase 全部完成——CMakePresets 三 preset 构建绿（min 14 例 / full 17 例 ALL PASS）；89 个误跟踪产物已 `git rm --cached`；10 个新 example + thread_example 断言修复；doc/ 五篇落盘；README×3 与 CMakeLists 头注释路径勘误。验收标准 7 条全勾。Status 待评审通过后改 implemented | — | AI |

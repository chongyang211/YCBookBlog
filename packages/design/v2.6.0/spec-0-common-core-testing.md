# common_core 单元测试接入（ctest + 自建测试框架）

> **Story ID**: `0`（无对应需求单号，占位；来源于技术方案 `design-0-ycbookblog-platform-upgrade.md`）
> **Status**: draft
> **Author**: AI（codebuddy，基于设计文档与代码侦察整理，待人 review）
> **Created**: 2026-12-30
> **Updated**: 2026-12-30
> **Sibling Specs**（共享 Story ID `0`，均位于本目录）：`spec-0-common-core-build-and-docs.md`（本 spec 依赖的前置 spec）、`spec-0-common-abi-build-consolidation.md` / `spec-0-common-abi-bindings-codegen.md`（并行批次，详见 `design-0-ycbookblog-platform-upgrade.md`「建议的 spec 拆分」表）
> **Branch**: `feature/0-common-core-testing`

> 📁 本 spec 存放于 `src/YCBookBlog/packages/design/v2.6.0/`（项目特殊路径约定，详见 `design-0-ycbookblog-platform-upgrade.md` 文件头说明）。
> 🔗 **关联技术方案**：`design-0-ycbookblog-platform-upgrade.md`「建议的 spec 拆分」第 2 项。
> ⚠️ **前置依赖**：本 spec 必须在 `spec-0-common-core-build-and-docs.md` 的 FR-1（CMakePresets 统一构建入口）完成后再实施，测试目标需要挂接到该 spec 新增的 preset 体系下，避免在旧的三个手工 `build*` 目录上重复定义测试入口。

## 背景

`common_core`（`src/YCBookBlog/packages/common_core/`）代码侦察证实：**全仓库没有 `enable_testing()`、没有 `ctest`、没有任何形式的 `gtest` 依赖，也没有 `tests/` 目录**。现有的"验证手段"只是 17 个模块中 7 个模块（`thread`/`network`/`scheduler`/`log`/`cache`/`eventbus`/`media`）各自的 `examples/*_example.cpp`，其中 6 个内嵌 `assert` + 打印 `ALL PASS`，但这些 example 的运行方式是"手动编译后运行可执行文件看输出"，不是 `ctest` 可发现、可在 CI 中统一跑、可单独筛选失败用例的正式测试。

代码侦察在同一仓库内找到两种可参考的现成测试基础设施模式，均已核实可行：

- **模式 A（gtest）**：`packages/project/core/CMakeLists.txt`（第 88-124 行）用 `FetchContent` 拉取 `googletest` v1.16.0，配合 `gtest_discover_tests`，测试文件组织在 `tests/*_test.cpp`（21 个文件）。
- **模式 B（自建零依赖框架）**：`packages/common_abi/CMakeLists.txt`（第 58 行、第 238-241 行）+ `packages/common_abi/tests/CMakeLists.txt`，用自建的 header-only 测试框架 `tests/yc_test.h`（宏 `YC_TEST`），编译成单一可执行文件 `yc_common_tests`，每个测试套件通过 `add_test(NAME yc.${_suite} ...)` 注册进 ctest，`TIMEOUT 120`。

**AI 推断（待 review）**：建议 `common_core` 采用模式 B，而非模式 A。理由：
1. `common_core` 与 `common_abi` 是同一仓库内定位相近的基础设施层（`common_core` 对标 paymax 的 `core/`，`common_abi` 对标 `api/`），沿用同一套自建框架可减少团队要维护的测试基础设施种类。
2. `common_core` 存在 `COMMON_WITH_NETWORK=OFF`、`min-nt` 等精简配置变体，`FetchContent` 拉取 `googletest` 需要网络访问（除非有本地缓存），与"最小化外部依赖"的基础设施库定位有潜在冲突；自建框架零依赖，在任何精简配置下都能编译。
3. `common_abi` 的 `yc_test.h` 框架已在同仓库内验证可用，直接复用/移植成本低于引入 gtest。

此结论为 AI 建议，**非用户最终拍板**，需在评审时确认或调整；如评审认为模式 A（gtest）更合适（例如团队更熟悉 gtest 断言宏、未来希望用 gtest 的 mock/参数化能力），可在 plan 阶段切换，不影响本 spec 其余章节的验收标准结构。

## 目标

- `common_core` 根目录新增 `enable_testing()` 与 `tests/` 目录，引入与 `common_abi` 同构的自建测试框架（`tests/yc_test.h` 移植/适配）。
- 17 个模块中，**当前完全没有任何验证手段的 10 个模块**（`base`/`codec`/`digest`/`log_engine`/`executor`/`kv`/`job_scheduler`/`topic_bus`/`byte_cache`/`net`，即 `spec-0-common-core-build-and-docs.md` FR-3 新补 example 的同一批模块）各补一个 `tests/<module>_test.cpp`，覆盖该模块的关键路径（正常路径 + 至少 1 个边界/错误路径）。
- 已有 example 断言的 7 个模块（`thread`/`network`/`scheduler`/`log`/`cache`/`eventbus`/`media`），将其 example 中已验证过的核心断言逻辑迁移/复用为正式 ctest 用例，使 `ctest` 一条命令即可跑通全部 17 个模块的关键路径验证（example 本身保留，定位不变——example 面向"人读代码学用法"，test 面向"自动化回归"）。
- 测试目标通过新增的 CMake 选项 `COMMON_BUILD_TESTS`（默认 `ON`，语义对齐现有 `COMMON_BUILD_EXAMPLES`）接入 `spec-0-common-core-build-and-docs.md` 新增的 3 个 CMakePresets（`full`/`min`/`min-nt`），按各 preset 实际启用的模块子集跑对应测试（见「边界情况」关于 `min-nt` 的说明）。

## 非目标

- 不引入 gtest/FetchContent（模式 A），除非评审阶段推翻 AI 建议（见「背景」）。
- 不要求 100% 行覆盖率或覆盖所有 API 分支，只要求每个模块的"关键路径"（最常用的核心功能 + 至少一个边界/错误场景）有断言覆盖。
- 不引入覆盖率统计工具（如 `gcov`/`llvm-cov`）、不引入 CI 流水线配置（本 spec 只负责"能跑 ctest"这件事本身，CI 接入留待后续评估）。
- 不修改 `common_core` 任何模块的公共接口（头文件签名），测试只调用既有公共 API。
- 不处理 `common_abi`/`app_palyer`/`project` 的测试（各自范围见对应 spec 或已有测试基础设施）。

## 用户故事

- 作为 `common_core` 的维护者，我希望执行 `ctest` 就能知道 17 个模块的核心功能是否仍然正常，而不用逐个手动跑 17 个 example 可执行文件看输出。
- 作为给 `common_core` 提交改动的开发者，我希望改坏了某个模块的核心逻辑时，`ctest` 能在本地立刻告诉我是哪个模块、哪个用例失败，而不是等到被 `common_abi`/`app_palyer` 集成时才发现问题。
- 作为代码评审者，我希望看到新模块（`base`/`codec`/`digest` 等）有和老模块（`thread`/`network` 等）同等地位的测试覆盖，而不是"老模块有 example 断言、新模块裸奔"的不对称状态。

## 功能需求

### FR-1：引入自建测试框架骨架

- 新增 `common_core/tests/yc_test.h`，参照 `common_abi/tests/yc_test.h` 的宏设计（`YC_TEST` 宏注册用例、简单断言宏如 `YC_ASSERT_EQ`/`YC_ASSERT_TRUE` 等，具体宏名称以移植时实际内容为准，保持与 `common_abi` 一致以降低团队学习成本）。
- 新增 `common_core/tests/CMakeLists.txt`，参照 `common_abi/tests/CMakeLists.txt` 的组织方式：所有 `tests/*_test.cpp` 编译进单一可执行目标（如 `common_core_tests`），每个测试套件通过 `add_test(NAME yc.${_suite} COMMAND common_core_tests --suite=${_suite})` 或等效方式注册（具体套件筛选机制以移植时 `common_abi` 实际实现为准），`TIMEOUT` 值参考 `common_abi` 的 120 秒设置。
- `common_core/CMakeLists.txt` 根文件新增 `enable_testing()` 与 `option(COMMON_BUILD_TESTS "Build common_core unit tests" ON)`，在 `COMMON_BUILD_TESTS` 为真时 `add_subdirectory(tests)`。

### FR-2：为 10 个零覆盖模块补充 ctest 用例

- 为 `base`、`codec`、`digest`、`log_engine`、`executor`、`kv`、`job_scheduler`、`topic_bus`、`byte_cache`、`net` 十个模块各新增 `tests/<module>_test.cpp`，每个文件至少包含：
  - 1 个正常路径用例（核心 API 按预期输入调用，验证返回值/副作用符合预期）。
  - 1 个边界或错误路径用例（如非法入参、空数据、资源不存在等，验证模块能正确返回错误码/抛出预期异常/拒绝处理，而非崩溃或静默错误）。
- 测试用例可以参考 `spec-0-common-core-build-and-docs.md` FR-3 新补的同名 `examples/<module>_example.cpp` 中已经写好的断言逻辑作为起点（该 spec 若先行落地，example 中的断言可直接改写/迁移为 `YC_TEST` 用例，避免重复设计测试场景）；若两个 spec 并行实施，实施者可自行决定测试用例与 example 用例的设计顺序，但最终需保证两者逻辑不冲突、无矛盾断言。

### FR-3：为 7 个已有 example 断言的模块补充同等 ctest 用例

- 为 `thread`、`network`、`scheduler`、`log`、`cache`、`eventbus`、`media` 七个模块各新增 `tests/<module>_test.cpp`，将对应 `examples/<module>_example.cpp` 中已验证过的核心断言迁移为正式 `YC_TEST` 用例（不要求逐行照搬，允许在迁移时补充更清晰的用例命名与断言粒度）。
- `thread_example.cpp` 若在 `spec-0-common-core-build-and-docs.md` 中已补齐断言，`thread_test.cpp` 可直接复用该断言逻辑；若尚未补齐，本 spec 实施时需自行为 `thread` 模块设计至少 1 个正常路径用例。

### FR-4：测试目标与 CMakePresets 集成

- `COMMON_BUILD_TESTS` 选项在 `spec-0-common-core-build-and-docs.md` 新增的 3 个 CMakePresets（`full`/`min`/`min-nt`）中均默认开启，但测试内容需与各 preset 实际启用的模块开关（`COMMON_WITH_THREADS`/`COMMON_WITH_JSON`/`COMMON_WITH_NETWORK`/`COMMON_WITH_MEDIA`）联动：某模块对应的宏开关为 `OFF` 时，该模块的测试文件不编译进 `common_core_tests`（通过 CMake 条件判断跳过，而非编译后运行时判断跳过）。
- README 构建章节（`spec-0-common-core-build-and-docs.md` FR-1 已涉及改动的同一处）补充一行"运行测试"说明：`ctest --preset <name>` 或 `cd build/<preset> && ctest`。

## 非功能需求

- **性能**：单个测试套件执行时间应控制在秒级，全部 17 个模块的 ctest 总耗时目标 < 30 秒（参考 `common_abi` 现有 `TIMEOUT 120` 是单用例超时上限，不是预期耗时）。
- **安全**：无特殊要求。
- **兼容性**：新增测试不得修改任何模块的公共头文件签名；若测试发现某模块现有 API 行为与预期不符（疑似 bug），记录为风险项而非顺带修复（对齐项目"不做无关重构"原则）。
- **可维护性**：测试文件命名、断言风格需与 `common_abi/tests/` 下已有测试文件保持一致的代码风格，便于团队用同一套心智模型维护两个包的测试。

## 数据结构 / API / 接口影响

本 spec 不涉及运行时数据结构或公共 API 变更，仅涉及测试基础设施与测试文件：

```
# 新增
common_core/tests/yc_test.h                                    # 移植自 common_abi/tests/yc_test.h
common_core/tests/CMakeLists.txt                                # 移植自 common_abi/tests/CMakeLists.txt
common_core/tests/{base,codec,digest,log_engine,executor,kv,job_scheduler,topic_bus,byte_cache,net}_test.cpp   # 10 个新文件
common_core/tests/{thread,network,scheduler,log,cache,eventbus,media}_test.cpp                                  # 7 个新文件

# 修改
common_core/CMakeLists.txt（新增 enable_testing() + COMMON_BUILD_TESTS 选项 + add_subdirectory(tests)）
common_core/README.md（补充 ctest 运行说明，与 spec-0-common-core-build-and-docs.md 的 README 改动同一批次协调，避免冲突编辑）
```

## 状态流转 / 业务流程

不适用（本 spec 不涉及状态机/业务流程）。

## 边界情况

| 场景 | 预期行为 |
|------|----------|
| `min-nt` preset 下 `COMMON_WITH_THREADS=OFF`/`COMMON_WITH_JSON=OFF`/`COMMON_WITH_NETWORK=OFF`（且 `COMMON_BUILD_EXAMPLES=OFF`） | 对应 `thread`/`network` 等模块的测试文件在该 preset 下不编译进 `common_core_tests`；`ctest --preset min-nt` 只跑该配置下实际启用的模块子集，不应因缺少被禁用模块的测试而报错 |
| 模块本身在禁用某编译开关后根本不参与编译（如 `COMMON_WITH_MEDIA=OFF` 时 `media` 模块源码都不编译） | 测试文件同样需要同一开关保护，不能出现"模块未编译但测试文件尝试 include 其头文件"导致的编译错误 |
| 测试发现某模块现有实现有 bug（如返回值与文档/命名预期不符） | 记录为风险项并在变更摘要中说明，不在本 spec 顺带修复该 bug（除非该 bug 直接导致测试无法编写，此时需与用户确认是否属于本 spec 范围） |
| `spec-0-common-core-build-and-docs.md` 与本 spec 并行推进，两者都要修改 `common_core/README.md`/`CMakeLists.txt` | 实施顺序建议本 spec 排在后面（已在依赖关系中声明），若确需并行，两边改动需在合并前人工核对无冲突 |

## 验收标准

- [x] `common_core/` 根目录执行 `cmake --preset full && cmake --build --preset full && ctest --test-dir build/full`（或等效命令）全部通过。
- [x] 17 个模块（`base`/`codec`/`digest`/`log_engine`/`executor`/`kv`/`job_scheduler`/`topic_bus`/`byte_cache`/`net`/`thread`/`network`/`scheduler`/`log`/`cache`/`eventbus`/`media`）均存在对应 `tests/<module>_test.cpp`，且均被 ctest 发现并执行。
- [x] `ctest --preset min` / `ctest --preset min-nt` 分别只运行该配置下实际启用模块的测试子集，不因被禁用模块缺少测试而失败。
- [x] 任意一个测试用例故意改坏断言条件后，`ctest` 能明确报出失败的套件名称（验证 `add_test` 命名粒度可用于定位问题）。
- [x] README 新增的 ctest 运行说明与实际命令行为一致。

## 测试点

- **正常路径**：全量 `ctest` 在 `full` preset 下 17 个套件全部 PASS。
- **正常路径**：`min`/`min-nt` preset 下测试子集按模块开关正确裁剪并全部 PASS。
- **边界条件**：每个新增测试文件内的"边界/错误路径"用例本身需要验证到位（如传入非法参数时模块返回预期错误码而非崩溃）。
- **回归**：本 spec 实施后，若 `spec-0-common-core-build-and-docs.md` 的 example 断言逻辑后续被修改，建议同步检查本 spec 迁移出的同名测试用例是否也需要同步更新（记录在实施备注，非强制自动化检查）。

## 风险与未决问题

| 项目 | 描述 | 状态 |
|------|------|------|
| 模式 A（gtest）vs 模式 B（自建框架）的选择是 AI 建议，非用户拍板 | 需评审确认，若改用模式 A 需调整 FR-1 的具体实现方式，其余 FR 的验收标准结构不受影响 | open |
| 测试用例是否与 `spec-0-common-core-build-and-docs.md` 新补的 example 断言逻辑重复 | 两个 spec 均涉及"为模块补验证逻辑"，存在一定重叠（example 面向人读学习、test 面向自动化回归），需在 plan 阶段明确两者的具体代码是否共享（如测试调用 example 里抽出的辅助函数）还是完全独立实现 | open |
| `yc_test.h` 移植到 `common_core` 后是否需要作为两包共享的独立小库 | 若未来还有更多包需要同款自建测试框架，是否应该把 `yc_test.h` 提升为跨包共享的测试工具（而非各自拷贝一份），本 spec 暂不处理，记录供后续评估 | open |

## 实施备注

- 建议实施顺序：先读一遍 `common_abi/tests/yc_test.h` 与 `common_abi/tests/CMakeLists.txt` 全文，确认宏设计与 `add_test` 筛选机制的具体实现细节，再开始移植，避免凭接口描述猜测实现。
- 10 个零覆盖模块的测试用例设计，建议直接与 `spec-0-common-core-build-and-docs.md` FR-3 的 example 编写同步进行（哪怕两个 spec 分批实施，也建议同一个人/同一轮次先设计好"核心路径是什么"，example 和 test 复用同一份理解，减少返工）。
- 7 个已有 example 断言的模块迁移测试时，建议直接对照 example 源码逐条迁移，保持断言意图不变，仅调整为 `YC_TEST` 宏语法。

## 修订记录

> 实施过程中如有偏离需要回流到 spec，在此处追加记录。
> 详细流程见 `rules/10-spec-workflow.md` 阶段三补「偏离与回流」。

| 日期 | 修订点 | 关联 tasks 偏离记录 | 修订人 |
|------|--------|---------------------|--------|
| 2026-12-30 | 初始版本：基于 `design-0-ycbookblog-platform-upgrade.md`「建议的 spec 拆分」第 2 项与代码侦察（common_core 零测试现状、common_abi/project 两种现成测试框架模式对比）整理成稿；模式选择为 AI 建议待 review | — | AI |
| 2026-12-30 | 实施完成回流（关联 `plan-0-common-core-testing.md` + `tasks-0-common-core-testing.md`）：yc_test 框架原样移植，17 套件全部落盘；full 17 / min 14 / min-nt 10 套件 ctest 全绿；故意改坏断言实测 ctest 报出 `yc.thread` 套件名与文件行号；README 增补 ctest 用法。验收标准 5 条全勾。Status 待评审通过后改 implemented | — | AI |

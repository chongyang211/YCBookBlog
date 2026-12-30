# Plan — common_core 单元测试接入（ctest + 自建测试框架）

> **Story ID**: `0`（占位；关联 spec：`spec-0-common-core-testing.md`，Status: draft）
> **Plan Status**: draft（依赖 `plan-0-common-core-build-and-docs.md` 先行）
> **Author**: AI（codebuddy，基于 spec 与 2026-12-30 定向代码侦察整理）
> **Created**: 2026-12-30
> **涉及仓库**: `src/YCBookBlog`（包 `packages/common_core/`）
> **Branch**: `feature/0-common-core-testing`
> 📁 本 plan 存放于 `src/YCBookBlog/packages/design/v2.6.0/`（项目特殊路径约定，`plan-` 前缀）。

## 设计概述

移植 `common_abi` 已验证的自建测试框架（`yc_test.h`），为 17 个模块各建一个测试套件，编译进单一可执行文件，按套件注册 ctest；通过 `COMMON_BUILD_TESTS` 选项挂接 build-and-docs plan 产出的 3 个 preset，测试源清单与模块编译开关（THREADS/JSON/NETWORK/MEDIA）同构裁剪。

### 侦察核实的关键事实

- **参考框架**（`common_abi/tests/yc_test.h`，宏清单）：`YC_TEST(suite, name)`（L97）注册用例，断言宏 `YC_EXPECT_TRUE/FALSE/EQ/NE/LT/LE/GT/GE/STREQ`（L103-122）与 `YC_ASSERT_TRUE/EQ`（L124-126）；框架入口 `yc_test::run_all(argc, argv)`（L4/L67），**按命令行前缀参数筛选套件**。
- **参考注册方式**（`common_abi/tests/CMakeLists.txt`）：源文件聚合进 `YC_TEST_SOURCES` → 单一可执行 `yc_common_tests` → `foreach(_suite ...) add_test(NAME yc.${_suite} COMMAND yc_common_tests "${_suite}.")` + `TIMEOUT 120`（L54-57）。
- **common_core 侧**：`cmake_minimum_required 3.16`、project `box_common`；模块目标 `common_<name>`（基础模块经 `common_add_base_module()` 生成，L127-178）；`log_engine` 在 `log/`、`job_scheduler` 在 `scheduler/`、`topic_bus` 在 `eventbus/`、`byte_cache` 在 `cache/`（include 路径形态）；**无 enable_testing/tests 目录**；`common_cache` 是 INTERFACE header-only。
- 模块与编译开关的从属关系（决定测试源裁剪）：`thread`/`scheduler`/`network`/`eventbus` 等受 `COMMON_WITH_THREADS/JSON/NETWORK` 分支控制（CMakeLists L77-178）；`base/codec/digest/executor/kv/job_scheduler/topic_bus/byte_cache/net` 为无开关基础模块；`media` 受 `COMMON_WITH_MEDIA`。
- 本机 cmake 4.4.0、ctest 可用；`min-nt` preset 下 THREADS/JSON/NETWORK=OFF（build-and-docs plan Phase 1 已定义）。

## 改动范围

```
# 新增
common_core/tests/yc_test.h                          # 移植自 common_abi/tests/yc_test.h（宏名保持一致）
common_core/tests/main.cpp                           # yc_test::run_all 入口（参照 common_abi/tests/main.cpp）
common_core/tests/{base,codec,digest,log_engine,executor,kv,job_scheduler,topic_bus,byte_cache,net}_test.cpp
common_core/tests/{thread,network,scheduler,log,cache,eventbus,media}_test.cpp
common_core/tests/CMakeLists.txt

# 修改
common_core/CMakeLists.txt   # option(COMMON_BUILD_TESTS ...) + 条件 enable_testing()/add_subdirectory(tests)
common_core/README.md        # ctest 运行说明（与 build-and-docs plan Phase 1 的 README 改动协调）
```

## 实施步骤

### Phase 0：前置确认（半小时）
1. 确认 `common_abi` 对 `common_core` 的消费方式（`YC_COMMON_CORE_DIR` 缓存变量指向 ../common_core）：若以 `add_subdirectory` 嵌入构建，则 `COMMON_BUILD_TESTS` 默认值须做 top-level 守卫（`option(COMMON_BUILD_TESTS "..." <顶级才 ON>)`，仿 common_abi 的 `YC_BUILD_TESTS=${YC_TOP_LEVEL}`），避免嵌套构建时注册测试目标。
2. 通读 `common_abi/tests/yc_test.h` 与 `tests/CMakeLists.txt` 全文，确认套件筛选机制细节（前缀参数匹配）后开始移植。

### Phase 1：框架移植与骨架（半天）
3. 新增 `tests/yc_test.h`（原样移植，不改造）+ `tests/main.cpp`。
4. `tests/CMakeLists.txt`：`foreach` 注册 `yc.<module>` 套件（17 个，TIMEOUT 120）；测试源清单按模块开关条件加入：
   - 无条件：base/codec/digest/log_engine/executor/kv/job_scheduler/topic_bus/byte_cache/net/log/cache*；
   - `COMMON_WITH_THREADS`：thread/scheduler/eventbus（若其实现依赖 threads，以 CMakeLists 现有分支为准核对）；
   - `COMMON_WITH_JSON`：network 相关；`COMMON_WITH_MEDIA`：media。
   - `cache` 为 INTERFACE header-only，测试直接编译用例即可（无库可链）。
5. 根 `CMakeLists.txt` 接线：`enable_testing()` + `add_subdirectory(tests)` 放在 `COMMON_BUILD_TESTS` 分支内。

### Phase 2：10 个零覆盖模块测试（1 天）
6. 逐模块编写 `tests/<module>_test.cpp`：每模块 ≥1 正常路径 + ≥1 边界/错误路径用例；场景设计复用 build-and-docs plan Phase 3 同名 example 的断言逻辑（example 面向人读、test 面向回归，断言意图一致、粒度可更细）。
7. include 路径注意子目录形态：`log/log_engine.h`、`scheduler/job_scheduler.h`、`eventbus/topic_bus.h`、`cache/byte_cache.h`。

### Phase 3：7 个已有 example 模块迁移（1 天）
8. 对照 `examples/<module>_example.cpp` 逐断言迁移为 `YC_TEST` 用例（thread_example 若届时已补断言则直接复用）；`media`/`network` 等涉及时序的模块控制测试耗时（秒级内），避免逼近 120s 超时。

### Phase 4：preset 集成验证（半天）
9. 三个 preset 分别 `cmake --preset <n> && cmake --build --preset <n> && ctest --test-dir build/<n>`：full 全 17 套件绿；min/min-nt 套件数按开关裁剪且全绿。
10. 故意改坏 1 个断言，确认 `ctest` 报出 `yc.<module>` 套件名（验收定位能力）。
11. README 补 ctest 用法一行。

## 依赖关系

- **前置**：`plan-0-common-core-build-and-docs.md`（preset 体系 + example 断言逻辑）。
- 无下游依赖方；common_core 与 common_abi 两套测试框架自此同构。

## 风险与应对

| 风险 | 应对 |
|---|---|
| 测试暴露模块既有 bug（如 API 行为与命名预期不符） | 按 spec 约定记录风险项不顺带修；阻塞用例先标 skip 并登记 |
| min-nt 下被禁用模块的测试源误编译 | 裁剪清单与 CMakeLists 现有模块分支同构编写，Phase 4 步骤 9 实测三 preset 兜底 |
| 异步/定时模块（thread/scheduler/eventbus）测试 flaky | 超时留足余量（TIMEOUT 120 是上限不是预期）；避免真实长 sleep，用短延时 + 轮询 |
| 与 build-and-docs plan 并行改 CMakeLists/README 冲突 | 依赖关系已声明本 plan 后行；若并行需在合并前人工核对 |

## 关键技术决策

- **D1**：采用模式 B（自建 `yc_test.h`，spec 的 AI 建议沿用），与 `common_abi` 框架完全同构，宏名不改造，降低双包维护心智。
- **D2**：套件命名 `yc.<module>` 与 common_abi 对齐（`yc.base`、`yc.thread`……），单一可执行 + 前缀筛选的注册方式照搬。
- **D3**：`COMMON_BUILD_TESTS` 默认值带 top-level 守卫（Phase 0 步骤 1 结论决定具体写法）。
- **D4**：测试源裁剪与模块编译开关同构（编译期排除，不做运行时跳过）。

## 待确认项

- [ ] 模式 A（gtest）vs 模式 B 的 spec 级评审结论（若推翻 D1，仅 Phase 1 重写，后续 Phase 结构不变）。
- [ ] `common_abi` 嵌入 common_core 的方式确认（Phase 0 步骤 1）。
- [ ] 17 个模块"关键路径"清单的评审抽查（每模块 2+ 用例的选取是否合理）。

## 预估复杂度

中等。约 2.5-3 个工作日；框架移植零风险（已验证实现照搬），工作量集中在 17 份测试用例设计，其中 10 个零覆盖模块需从零理解 API。

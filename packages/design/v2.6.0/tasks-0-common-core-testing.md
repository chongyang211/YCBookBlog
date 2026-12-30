# Tasks — common_core 单元测试接入（ctest + 自建测试框架）

> **Story ID**: `0`（占位）
> **关联**：`spec-0-common-core-testing.md` + `plan-0-common-core-testing.md`（均在本目录）
> **Branch**：沿用 `feature/v2.0.2`（用户拍板不单开分支，同 build-and-docs）
> **Created**: 2026-12-30

## 进度概览

| Phase | 内容 | 状态 |
|---|---|---|
| P0 | 前置确认（消费方式 + 框架机制） | ✅ 完成 |
| P1 | 框架移植与骨架 | ✅ 完成 |
| P2 | 10 个零覆盖模块测试 | ✅ 完成 |
| P3 | 7 个已有 example 模块迁移 | ✅ 完成 |
| P4 | preset 集成验证 | ✅ 完成 |

## 任务清单

### Phase 0：前置确认
- [x] T0.1 确认 common_abi 以 `add_subdirectory(EXCLUDE_FROM_ALL)` 嵌入 common_core → `COMMON_BUILD_TESTS` 默认值带 top-level 守卫（`CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR`）
- [x] T0.2 通读 `common_abi/tests/yc_test.h`（`YC_TEST` / `YC_EXPECT_*` / `run_all` 前缀筛选）与 `tests/CMakeLists.txt`（单一可执行 + `foreach add_test` + TIMEOUT 120）

### Phase 1：框架移植与骨架
- [x] T1.1 `tests/yc_test.h` 原样移植 + `tests/main.cpp` 入口
- [x] T1.2 `tests/CMakeLists.txt`：源清单按 THREADS/JSON/NETWORK/MEDIA 同构裁剪；`yc.<module>` 套件注册；`COMMON_TEST_HAS_THREADS` 编译定义
- [x] T1.3 根 `CMakeLists.txt`：`COMMON_BUILD_TESTS`（top-level 守卫默认值）+ `enable_testing()` + `add_subdirectory(tests)`

### Phase 2：10 个零覆盖模块测试
- [x] T2.1 base / codec / digest 测试
- [x] T2.2 log_engine / executor 测试
- [x] T2.3 kv / byte_cache 测试
- [x] T2.4 job_scheduler / topic_bus / net 测试（无线程分支覆盖）

### Phase 3：7 个已有 example 模块迁移
- [x] T3.1 thread / scheduler / log 测试
- [x] T3.2 cache / eventbus 测试
- [x] T3.3 network / media 测试

### Phase 4：preset 集成验证
- [x] T4.1 full（17 套件）/ min（14 套件）/ min-nt（10 套件）三 preset 构建 + ctest 全绿
- [x] T4.2 故意改坏 1 个断言，确认 ctest 报出 `yc.<module>` 套件名
- [x] T4.3 README 补 ctest 用法

## 偏离记录

| 日期 | 状态 | 描述 | 决策 |
|---|---|---|---|
| 2026-12-30 | accepted-as-is | 不新建 `feature/0-common-core-testing` 分支，沿用 `feature/v2.0.2` | 用户拍板（同 build-and-docs） |

## 阻塞记录

（无）

## 完成定义（DoD）

- 三个 preset 全部 `ctest` 绿（套件数 17/14/10）；`yc.<module>` 套件名可在失败时定位；README 有 ctest 用法；spec 验收标准全勾。

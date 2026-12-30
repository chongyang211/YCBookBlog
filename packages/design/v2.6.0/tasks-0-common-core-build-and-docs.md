# Tasks — common_core 构建产物统一与文档体系补齐

> **Story ID**: `0`（占位）
> **关联**：`spec-0-common-core-build-and-docs.md` + `plan-0-common-core-build-and-docs.md`（均在本目录）
> **Branch**：沿用 `feature/v2.0.2`（2026-12-30 用户拍板：就在当前分支开发，不单开分支）
> **Created**: 2026-12-30

## 进度概览

| Phase | 内容 | 状态 |
|---|---|---|
| P1 | CMakePresets + 3 preset 构建验证 | ✅ 完成 |
| P2 | git rm --cached 89 个误跟踪产物 | ✅ 完成 |
| P3 | 10 个零覆盖模块 example + thread_example 补断言 + CMake 注册 | ✅ 完成 |
| P4 | doc/ 五篇文档 | ✅ 完成 |
| P5 | README/路径勘误 | ✅ 完成 |

## 任务清单

### Phase 1：CMakePresets + 构建验证
- [x] T1.1 新增 `common_core/CMakePresets.json`（full/min/min-nt，binaryDir=build/<preset>，参数照 plan 实测表）
- [x] T1.2 `cmake --preset min` configure + build 成功（无第三方依赖，本地可验）
- [x] T1.3 `cmake --preset min-nt` configure + build 成功
- [x] T1.4 `cmake --preset full` configure（207s）+ build（287/287，23s）全绿；7 个 example 逐个运行：6 个 ALL PASS，thread_example 无断言输出（T3.4 待修，符合预期）
- [x] T1.5 产物落 `build/<preset>/`，min 与旧 build_min 产物 .a 清单对比等价（14 个 libcommon_*.a 完全一致）

### Phase 2：误跟踪产物清理（独立 commit 由用户掌握）
- [x] T2.1 `git rm -r --cached common_core/build_min common_core/build_min_nt`（89 文件）
- [x] T2.2 `git ls-files` 复验为空；工作区文件仍在

### Phase 3：example 补齐
- [x] T3.1 base/codec/digest/net example（顶层目录无子目录形态）
- [x] T3.2 log_engine/executor/kv example
- [x] T3.3 job_scheduler/topic_bus/byte_cache example（子目录 include 形态）
- [x] T3.4 thread_example.cpp 补 CHECK + ALL PASS
- [x] T3.5 CMakeLists.txt 注册 10 个 example 目标（base/codec/digest/log_engine/kv/byte_cache/topic_bus/net 无条件注册；executor/job_scheduler 随 COMMON_WITH_THREADS 裁剪）
- [x] T3.6 min preset 全量构建 + 14 个 example 逐个运行 ALL PASS；full preset 全量构建 + 17 个 example 逐个运行 ALL PASS

### Phase 4：doc/ 文档
- [x] T4.1 doc/00-legacy-vs-new-facilities.md（5 组设施对照 + 新增模块公共约定）
- [x] T4.2 doc/01-infrastructure.md（base/thread/executor/scheduler/job_scheduler）
- [x] T4.3 doc/02-data-and-communication.md（kv/cache×2/network/net/eventbus×2）
- [x] T4.4 doc/03-media-parsing.md（media/codec/digest）
- [x] T4.5 doc/04-testing-and-examples-guide.md（log/log_engine + 17 example 索引 + preset 运行方式）

### Phase 5：README/路径勘误
- [x] T5.1 根 README：L3 来源表述、L21 路径改 common_core + preset 口径、L24-29 运行清单扩为 17 个示例（按 preset 标注可用性）、L38-42「历史集成方式，已废弃」标注、L91 命令标注 build_min 不再跟踪
- [x] T5.2 network/README.md、scheduler/README.md 的 `code/Cpp/Demo`/`./build/demo` 改为当前 examples 运行方式（保留旧路径废弃说明）
- [x] T5.3 CMakeLists.txt 头部注释：独立构建示例同步 preset 口径；`../common`/BOX_USE_COMMON 标注历史集成方式
- [x] T5.4 终验：全仓 grep `code/Cpp/Demo`/`packages/project/common`/`BOX_USE_COMMON` 清零（残留仅为来源表述与废弃标注语境）；`cmake --preset min` 重新 configure 通过

## 偏离记录

| 日期 | 状态 | 描述 | 决策 |
|---|---|---|---|
| 2026-12-30 | accepted-as-is | 按用户指示不新建 `feature/0-common-core-build-and-docs` 分支，沿用 `feature/v2.0.2` 开发 | 用户拍板 |

## 阻塞记录

（无）

## 完成定义（DoD）

- spec 验收标准 7 条全勾；min/min-nt preset 构建绿 + example 全 ALL PASS；`git ls-files build_min build_min_nt` 为空；全仓过期路径 grep 清零。

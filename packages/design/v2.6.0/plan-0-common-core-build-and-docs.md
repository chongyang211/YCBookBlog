# Plan — common_core 构建产物统一与文档体系补齐

> **Story ID**: `0`（占位；关联 spec：`spec-0-common-core-build-and-docs.md`，Status: draft）
> **Plan Status**: draft（待 spec 评审通过后实施）
> **Author**: AI（codebuddy，基于 spec 与 2026-12-30 定向代码侦察整理）
> **Created**: 2026-12-30
> **涉及仓库**: `src/YCBookBlog`（包 `packages/common_core/`，无独立子仓库）
> **Branch**: `feature/0-common-core-build-and-docs`
> 📁 本 plan 存放于 `src/YCBookBlog/packages/design/v2.6.0/`（项目特殊路径约定，`plan-` 前缀）。

## 设计概述

四个相对独立的工作块，按依赖排序：①CMakePresets 统一构建入口（后续一切验证的基础）→ ②git 误跟踪产物清理 → ③example 补齐与 thread_example 修复 → ④doc/ 文档体系 + README/路径勘误。侦察已把 spec 中全部 open 事实核实完毕（preset 参数、误跟踪文件数、example 断言现状、过期引用行号），实施阶段无需再大范围侦察。

### 侦察核实的关键事实（本 plan 的参数依据）

- `CMakeLists.txt`（288 行）：`cmake_minimum_required 3.16`（**非 3.21**，spec 相关表述需回流修正；本机 cmake 4.4.0，Presets 功能不受影响）；project `box_common 0.1.0`；option：`COMMON_WITH_THREADS/JSON/NETWORK/MEDIA`（默认 ON）、`COMMON_BUILD_EXAMPLES`（ON）、`COMMON_OBJECT_LIBS`（OFF）；L44-46 有 network 依赖 json+threads 的 FATAL_ERROR 约束。
- 三个现存构建目录实测参数（`CMakeCache.txt`）：

| 参数 | build/（全量） | build_min/ | build_min_nt/ |
|---|---|---|---|
| CMAKE_BUILD_TYPE | Release | Release | Debug |
| COMMON_WITH_THREADS | ON | ON | OFF |
| COMMON_WITH_JSON | ON | OFF | OFF |
| COMMON_WITH_NETWORK | ON | OFF | OFF |
| COMMON_WITH_MEDIA | ON | ON | **缓存无此键**（早期配置） |
| COMMON_BUILD_EXAMPLES | ON | **ON**（README L91 写 OFF，与实际不符） | OFF |

- 误跟踪产物：`git ls-files build_min build_min_nt` 共 **89** 个（49+40：.o×26、.a×21、.bin×4、CMakeCache×2、其余 CMake/Ninja 缓存文件）；`.gitignore` 已有 `build*/`，对已跟踪文件不生效，`git rm --cached` 即可。
- examples：全部位于**顶层 `examples/` 目录**（不在各模块目录下），逐个 `add_executable(common_example_<name>)` 注册（L229-276），统一设置 `RUNTIME_OUTPUT_DIRECTORY=${CMAKE_BINARY_DIR}/examples`；6 个用自定义 `CHECK` 宏 + `ALL PASS`，`thread_example.cpp` 无断言（README L32 声称不成立）。
- `CMakeLists.txt` L10-11 的 `add_subdirectory(../common common_build)` **只是头部注释**（描述历史消费方式），非实际调用，无破坏风险。
- 过期引用精确行号：根 README L3（code/Cpp/Demo）、L21（cd packages/project/common）、L24-29（运行清单缺 media_example）、L32（断言声称）、L38/L42（BOX_USE_COMMON）、L91（build_min 命令）；network/README.md L65、scheduler/README.md L132（code/Cpp/Demo）。
- `build_min` 在 common_core 之外**零引用**（全仓 grep 仅命中其自身 README L91），FR-2 清理无下游风险。

## 改动范围

```
# 新增
common_core/CMakePresets.json
common_core/examples/{base,codec,digest,net}_example.cpp                # 4 个顶层新文件
common_core/examples/{log_engine,executor,kv,job_scheduler,topic_bus,byte_cache}_example.cpp  # 6 个（模块实现在子目录，example 统一放顶层 examples/）
common_core/doc/00-legacy-vs-new-facilities.md
common_core/doc/{01-infrastructure,02-data-and-communication,03-media-parsing,04-testing-and-examples-guide}.md

# 修改
common_core/CMakeLists.txt       # example 目标注册（+10）、L10-11 注释勘误
common_core/README.md            # L3/L21/L24-29/L32/L38/L42/L91 勘误 + CMakePresets 用法
common_core/network/README.md    # L65 勘误
common_core/scheduler/README.md  # L132 勘误
common_core/examples/thread_example.cpp  # 补 CHECK + ALL PASS

# git 跟踪移除（git rm --cached，工作区文件不动）
common_core/build_min/**（49）、common_core/build_min_nt/**（40）
```

## 实施步骤

### Phase 1：CMakePresets + 构建验证（半天）
1. 新增 `CMakePresets.json`（schema version 3，generator Ninja），三个 configurePreset + buildPreset，`binaryDir=${sourceDir}/build/<preset>`：
   - `full`：Release，THREADS/JSON/NETWORK/MEDIA/EXAMPLES 全 ON；
   - `min`：Release，JSON=OFF、NETWORK=OFF，其余 ON（**以 build_min 实际 cache 为准**，EXAMPLES=ON）；
   - `min-nt`：Debug，THREADS/JSON/NETWORK=OFF、EXAMPLES=OFF、**MEDIA=OFF**（复现 build_min_nt 无 media 产物的实际形态）。
2. 逐一 `cmake --preset <n> && cmake --build --preset <n>`，确认产物落 `build/<preset>/`，与旧目录产物清单对比（`ls` 对比 .a 文件集合）验证等价。
3. README 构建章节同步 `cmake --preset` 用法（旧手工命令保留为"等价参考"并修正 L91 与实际不符处）。

### Phase 2：误跟踪产物清理（半小时，独立 commit）
4. `git rm -r --cached common_core/build_min common_core/build_min_nt`；commit message 注明"仅移除版本库跟踪，不改变工作区文件"。
5. 验证 `git ls-files common_core/build_min common_core/build_min_nt` 为空；`git status` 确认工作区文件仍在、且不再出现在 untracked（被 `build*/` 忽略）。
6. 旧 `build/`/`build_min/`/`build_min_nt/` 工作区目录是否物理删除：**待用户确认**（建议删除，避免与新 `build/<preset>` 混淆）。

### Phase 3：example 补齐（1 天）
7. 为 10 个零 example 模块各写 `examples/<module>_example.cpp`，沿用现有 `CHECK` 宏 + 失败计数 + `ALL PASS` 风格（参照 `cache_example.cpp` L17-21 模板），核心路径 + 至少 1 个边界断言；`log_engine`/`job_scheduler`/`topic_bus`/`byte_cache` 的 include 路径分别为 `log/log_engine.h`、`scheduler/job_scheduler.h`、`eventbus/topic_bus.h`、`cache/byte_cache.h`。
8. `thread_example.cpp` 补 CHECK 断言 + ALL PASS（保持现有打印演示内容）。
9. `CMakeLists.txt` L229-276 区域按现有方式逐个 `add_executable(common_example_<name> examples/<name>_example.cpp)` + 链接对应 `common::<module>`，加入 `_common_examples` 列表统一设置输出目录；注意 `base`/`codec` 等无第三方依赖的 example 在 `min` 配置下也应可构建。
10. 全量构建 + 逐个运行 17 个 example，全部输出 ALL PASS。

### Phase 4：文档体系（1 天）
11. 写 `doc/00-legacy-vs-new-facilities.md`（5 组设施对照表）与 01-04 四篇（背景→设计→流程/示意→案例，参考 palm_manager/core/doc 风格）。
12. 每篇含全部 17 个 example 的运行方式索引（04 篇）。

### Phase 5：README 与路径勘误（半天）
13. 根 README：L3 来源表述改写、L21/L38/L42 改为"历史集成方式，已废弃"说明、L24-29 运行清单补 media 与 10 个新 example、L32 声称在 Phase 3 完成后即属实、L91 命令同步 preset 口径。
14. network/scheduler README 的 `cd code/Cpp/Demo` 改为当前实际运行方式；`CMakeLists.txt` L10-11 头部注释中旧目录名 `../common` 补"历史路径"标注。

## 依赖关系

- 无前置 spec/plan 依赖。
- **被依赖**：`plan-0-common-core-testing.md` 的测试目标须挂接本 plan 的 preset 体系，实施顺序在本 plan 之后。
- Phase 2 独立 commit，与 Phase 3-5 不混提交。

## 风险与应对

| 风险 | 应对 |
|---|---|
| `full` preset 首次 configure 需 FetchContent 拉 cpr/json（需网络） | 本机 `build/` 已成功拉取过（有完整产物），FetchContent 有本地缓存；若沙箱/网络受限，请用户终端代跑一次 configure |
| preset 与旧目录参数不完全等价（如 build_min EXAMPLES=ON 但 README 写 OFF） | 以 **CMakeCache 实测值**为准（本 plan 参数表），README 勘误时一并纠正；等价性靠产物 .a 清单对比验证 |
| 新 example 暴露模块既有 bug | 按 spec 边界约定：记录风险项不顺带修，必要时与用户确认 |
| `min-nt` 下 MEDIA 开关取值缺历史依据（旧缓存无此键） | 已定 MEDIA=OFF 复现旧行为；若评审认为应 ON，仅改 preset 一处，无连带影响 |

## 关键技术决策

- **D1**：preset 参数以三个旧目录 `CMakeCache.txt` 实测值为单一依据，不采信 README 文字（README L91 与实际不符，勘误已在范围内）。
- **D2**：10 个新 example 统一放**顶层 `examples/`**（纠正 spec 数据结构章节"放各模块目录"的建议——现有 7 个 example 全在顶层 examples/ 且注册方式基于此，遵循现有约定优先）。
- **D3**：preset schema version 3（cmake ≥3.21 可读；本机 4.4.0；两包 `cmake_minimum_required 3.16` 不影响 Presets 使用，只是低于 3.21 的环境无法用 preset——README 保留手工命令兜底）。
- **D4**：`min-nt` 显式 `COMMON_WITH_MEDIA=OFF`（见风险表末行）。

## 待确认项

- [ ] 旧 `build/`/`build_min/`/`build_min_nt/` 工作区目录是否物理删除（Phase 2 步骤 6）。
- [ ] doc/ 四篇的模块归类（spec FR-4 的 AI 建议，评审确认）。
- [ ] spec 回流：`spec-0-common-core-build-and-docs.md` 风险表"add_subdirectory 真实作用"已核实为纯注释（resolved）、"build_min 下游引用"已核实为零引用（resolved）、边界情况"CMake 3.21"前提更正为"两包 cmake_minimum 3.16，本机 4.4.0"——已同步修订记录。

## 预估复杂度

中等。约 2-3 个工作日；代码改动集中（1 个 CMakeLists + 11 个 example + 5 篇文档 + 3 处 README），无运行时逻辑风险。

# Tasks — common_abi 构建目录收敛与出包产物刷新

> **Story ID**: `0`（占位）
> **关联**：`spec-0-common-abi-build-consolidation.md` + `plan-0-common-abi-build-consolidation.md`
> **Branch**：沿用 `feature/v2.0.2`（用户拍板不单开分支）
> **Created**: 2026-12-30

## 进度概览

| Phase | 内容 | 状态 |
|---|---|---|
| P0 | 旧目录清理与冲突处理 | ✅ 完成 |
| P1 | CMakePresets 7 preset + 等价性验证 | ✅ 完成 |
| P2 | 干净基线重新出包（6 平台） | ✅ 完成 |
| P3 | linux-x64 补齐（视 Docker） | ✅ 完成（Docker 不可用，登记 SKIP） |
| P4 | CHANGELOG 修复 | ✅ 完成 |

## 任务清单

### Phase 0：清理与冲突处理
- [x] T0.1 `build/` 下 5 个旧手工目录（asan/nothreads/release/tsan/ubsan）删除前 ls 留档 → `rm -rf`（用户拍板：直接删除）
- [x] T0.2 确认 `build/electron`（fetch-native.cjs 依赖）与 `build/yc-*` 交叉目录、`build/dist` 保留

### Phase 1：CMakePresets
- [x] T1.1 新增 `CMakePresets.json`（schema v3，Ninja，hidden 基础 preset，7 preset：asan/nomed/nt/rel/static/tsan/ubsan，binaryDir=build/<preset>，参数照 plan 实测表）
- [x] T1.2 逐一 configure + build + ctest（7 preset 全部零错误，ctest 13/13 全绿）
- [x] T1.3 与旧 `build_*` 等价性抽检（asan/nt/static/rel 四组 CMakeCache 关键变量 diff 全部 IDENTICAL）

### Phase 2：干净基线重新出包
- [x] T2.1 提交工作区改动（4 笔：09770c14 / ad489882 / dde43850 / 6481c501；用户写作改动在 packages/common_abi 之外，不影响 dirty 判定）
- [x] T2.2 `build_all.sh all` 六平台全部 OK，产出 yc_common-1.0.0.1230 六个单平台包
- [x] T2.3 六份 stage manifest 全部 ver=1.0.0.1230 / commit=6481c501 / dirty=false；版本按日期规则 1229→1230 递增
- [x] T2.4 `pack_sdk.sh --reuse-stage` 聚合出 yc_common-sdk-1.0.0.1230.zip（公共头一致性/manifest 一致/SHA256SUMS/脱敏扫描/find_package 冒烟全过；targets 仍 4 个，android/wasm 独立形态不聚合）

### Phase 3：linux-x64
- [x] T3.1 Docker 探测不可用 → 按 plan 步骤 10 登记风险项"环境受限待补跑"，不阻塞其余验收

### Phase 4：CHANGELOG 修复
- [x] T4.1 合并重复 `### 变更`；`tests/` 套件条目归入 `### 新增`；口径说明留在变更

## 偏离记录

| 日期 | 状态 | 描述 | 决策 |
|---|---|---|---|
| 2026-12-30 | accepted-as-is | 不新建 `feature/0-common-abi-build-consolidation` 分支，沿用 `feature/v2.0.2` | 用户拍板 |
| 2026-12-30 | accepted-as-is | Unreleased 实际已有 `### 新增` 小节（侦察时误记为无），tests 条目并入现有小节而非新建 | 以现状为准 |

## 阻塞记录

（无）

## 完成定义（DoD）

- 7 preset 全部 configure/build/ctest 绿且与旧目录等价；6 平台 stage manifest dirty=false 且 source_commit=HEAD；SHA256SUMS/符号门禁/脱敏扫描通过；CHANGELOG 无重复小节。

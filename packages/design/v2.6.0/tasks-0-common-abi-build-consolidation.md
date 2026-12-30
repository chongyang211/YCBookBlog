# Tasks — common_abi 构建目录收敛与出包产物刷新

> **Story ID**: `0`（占位）
> **关联**：`spec-0-common-abi-build-consolidation.md` + `plan-0-common-abi-build-consolidation.md`
> **Branch**：沿用 `feature/v2.0.2`（用户拍板不单开分支）
> **Created**: 2026-12-30

## 进度概览

| Phase | 内容 | 状态 |
|---|---|---|
| P0 | 旧目录清理与冲突处理 | 进行中 |
| P1 | CMakePresets 7 preset + 等价性验证 | 待开始 |
| P2 | 干净基线重新出包（6 平台） | 待开始（前置：提交文档） |
| P3 | linux-x64 补齐（视 Docker） | 待开始 |
| P4 | CHANGELOG 修复 | ✅ 完成 |

## 任务清单

### Phase 0：清理与冲突处理
- [ ] T0.1 `build/` 下 5 个旧手工目录（asan/nothreads/release/tsan/ubsan）删除前 ls 留档 → `rm -rf`（用户拍板：直接删除）
- [ ] T0.2 确认 `build/electron`（fetch-native.cjs 依赖）与 `build/yc-*` 交叉目录、`build/dist` 保留

### Phase 1：CMakePresets
- [ ] T1.1 新增 `CMakePresets.json`（schema v3，Ninja，hidden 基础 preset，7 preset：asan/nomed/nt/rel/static/tsan/ubsan，binaryDir=build/<preset>，参数照 plan 实测表）
- [ ] T1.2 逐一 configure + build + ctest（13 套件全绿）
- [ ] T1.3 与旧 `build_*` 等价性抽检（CMakeCache 关键变量对比）

### Phase 2：干净基线重新出包
- [ ] T2.1 提交工作区全部改动（用户拍板：先提交文档再出包；commit 不 push）
- [ ] T2.2 `bash scripts/build_package/build_all.sh all`（mac 主机 6 平台）
- [ ] T2.3 校验 6 份 stage manifest + SDK manifest（source_commit=HEAD、dirty=false、版本递增）
- [ ] T2.4 `pack_sdk.sh` 复核（SHA256SUMS、符号门禁、脱敏扫描）

### Phase 3：linux-x64
- [ ] T3.1 探测 Docker；有则 `YCP_LINUX_IMAGE=<镜像>` 补跑，无则登记风险项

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

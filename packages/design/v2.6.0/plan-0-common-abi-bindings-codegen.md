# Plan — common_abi 多语言绑定生成链（YAML 单源 + 漂移门禁）

> **Story ID**: `0`（占位；关联 spec：`spec-0-common-abi-bindings-codegen.md`，Status: draft）
> **Plan Status**: draft（依赖 `plan-0-common-abi-build-consolidation.md` 先行）
> **Author**: AI（codebuddy，基于 spec、paymax 参考实现与 2026-12-30 定向代码侦察整理）
> **Created**: 2026-12-30
> **涉及仓库**: `src/YCBookBlog`（包 `packages/common_abi/`）
> **Branch**: `feature/0-common-abi-bindings-codegen`
> 📁 本 plan 存放于 `src/YCBookBlog/packages/design/v2.6.0/`（项目特殊路径约定，`plan-` 前缀）。

## 设计概述

照 paymax `generate_language_files.py` 的形态，在 common_abi 落地「YAML 单源 → 中性 JSON → 四语言常量文件 + `--check` 漂移门禁 + 头文件一致性校验」。侦察已把 common_abi 侧的常量清单、现有绑定形态、Electron 消费方式全部锁定，实施阶段可直接照单施工。

### 侦察核实的关键事实

- **常量/错误码盘点**（YAML 单源的完整输入清单）：
  - 错误码 14 条：`yc_types.h:90-103`（`YC_OK=0` … `YC_E_INTERNAL=-99`）；
  - 枚举常量 36 个：cache 4（`yc_cache.h:23-26`）、executor 3、hash 4、log 6、media 13（`yc_media.h:19` 起）、net 6（HTTP 方法）；
  - 独立宏：`YC_CACHE_TTL_DEFAULT/NEVER`（yc_cache.h:18-19）、`YC_HASH_MAX_DIGEST`（yc_hash.h:23）、`YC_NUL_TERMINATED`（yc_types.h:87）；
  - **版本宏 8 条不纳入单源**（`yc_version.h:16-23`，属构建期口径，继续手写维护）。
- **现有 bindings 现状（修正 spec 假设）**：`bindings/typescript/yc_common.ts`（368 行）仅 7 个导出——6 个 interface + `loadYcCommon()`；**没有任何导出常量**，仅文件内部私有 `const LOG_LEVELS`（L187）。即"替换现有手写 TS 常量"实际是"新增常量文件 + 让 `yc_common.ts` 收编生成产物"，不存在大规模替换。
- **Electron 消费点**（路径不能变的约束）：`mini-player-electron/src/main/native/bindings.ts:7`、`src/main/__tests__/kvBinding.test.ts:8`、`scripts/smoke-test.mjs:15` 三处相对路径 import `common_abi/bindings/typescript/yc_common`；出包流水线把该文件打进 SDK 包（stage manifest `share/yc_common/bindings/...`）。
- **README 现状**：`README.md:4` 宣称 Kotlin(JNI)/Swift/C#/Dart(FFI)/Node(N-API) 多宿主，实际只有 TS koffi 一份绑定——spec 目标正是消解此落差。
- **paymax 参考实现**：`scripts/bindings/generate_language_files.py`（500 行，逐语言字符串模板，无 Jinja）+ `gen_common.py:12-34` `write_or_check`（字节级 `!=` 比较，missing 报告，drift 返回 1）；生成文件头 `AUTO-GENERATED - DO NOT EDIT` + `Source:` + `Regenerate:`。
- **测试框架侧**（本包已有 13 个 ctest）：可为生成器脚本补 Python 单测或以脚本自检代替。

## 改动范围

```
# 新增
common_abi/scripts/bindings/yc_common.yaml                # 单源（错误码 14 + 枚举 36 + 独立宏 4）
common_abi/scripts/bindings/generate_language_files.py    # 生成器（--write 默认 / --check / --verify-header）
common_abi/scripts/bindings/README.md                     # 用法说明（也可并入包 README）
common_abi/bindings/yc_common_constants.json、yc_common_error_codes.json    # 中性 JSON（生成产物）
common_abi/bindings/csharp/YcCommon{Constants,ErrorCodes}.cs
common_abi/bindings/python/yc_common_{constants,error_codes}.py
common_abi/bindings/swift/YcCommon{Constants,ErrorCodes}.swift
common_abi/bindings/typescript/yc_common_{constants,error_codes}.ts

# 修改
common_abi/bindings/typescript/yc_common.ts   # 私有 LOG_LEVELS 改引生成常量；路径与既有 7 个导出不变
common_abi/README.md                          # :34 表格补四语言常量文件行；:4 措辞按实际产物校准
```

## 实施步骤

### Phase 0：单源盘点底稿（半天）
1. 以侦察统计为起点，逐项核对 15 个头文件的非 guard `#define` 与全部 enum 值，产出"头文件定义 → YAML 条目"对照表（含名称/数值/类型/分组/描述），人工复核一遍 diff 再进 Phase 1（防迁移性错误，spec 最高优先级风险）。
2. 定 YAML schema：`error_codes`（categories→codes：name/value/description）+ `constants`（groups→constants：name/value/type/description），对齐 paymax 中性 JSON 结构反推。

### Phase 1：YAML 与 JSON 中间产物（半天）
3. 编写 `yc_common.yaml`（Phase 0 对照表落盘）。
4. 生成器实现 JSON 派生（`bindings/yc_common_{constants,error_codes}.json`），先跑通"YAML→JSON"链路并 diff 校验数值。

### Phase 2：四语言生成器（1-1.5 天）
5. 逐语言实现字符串模板（C# `public static class` 常量、Python 模块级 `IntEnum`/常量、Swift `enum/struct` + 常量、TS `export const` + 联合类型），文件头三行声明（AUTO-GENERATED/Source/Regenerate，按语言注释语法）。
6. 每语言生成后立即做语法冒烟：Python `python -c "import ..."`、TS `tsc --noEmit`（两端工具链本机可用）；C# `dotnet`/Swift `swiftc` 可用性实测，缺失则降级人工审查并登记风险。

### Phase 3：`--verify-header` 头文件一致性校验（半天）
7. 解析 `include/yc/*.h` 的 `#define YC_*` 数值与 enum 值，与 YAML 派生值逐项比对；不一致时列出差项（名称/YAML 值/头文件值）并返回非零。
8. 跑通校验（此刻应全绿），把该步骤写进 `scripts/bindings/README.md` 的标准流程。

### Phase 4：`--check` 门禁（半天）
9. 实现 `write_or_check` 等价逻辑（字节级比较，missing/drift/OK 三态输出与退出码）。
10. 端到端演练：生成 → `--check` 返回 0 → 手改一个生成文件 → `--check` 返回非零并准确指认文件。

### Phase 5：TS 绑定收编与 README 校准（半天）
11. `yc_common.ts` 私有 `LOG_LEVELS`（L187）改为从 `yc_common_constants.ts` import；对外 7 个导出与文件路径不变（三处 Electron 消费点零改动），可选增强：导出错误码常量供调用方解读 `lastError()`。
12. README `:34` 表格补四语言常量文件行；`:4` 多宿主措辞按实际产物校准（保留 FFI 封装手写的说明）。
13. Electron 侧回归：`mini-player-electron` 的 `pnpm test` + `pnpm smoke` 通过（bindings 路径未变，理论零影响）。

## 依赖关系

- **前置**：`plan-0-common-abi-build-consolidation.md`（出包流水线会打进 bindings 产物，先统一构建入口再扩产物清单；若顺序颠倒，新文件需重跑一次出包）。
- 无下游 plan 依赖；但 SDK 产物清单变化影响下次出包。

## 风险与应对

| 风险 | 应对 |
|---|---|
| YAML 梳理错误破坏 ABI 兼容承诺 | Phase 0 对照表人工复核 + Phase 3 `--verify-header` 双保险；头文件本体不修改（git diff 验收） |
| C#/Swift 工具链本机缺失 | Phase 2 步骤 6 实测降级为人工审查，登记风险项不阻塞 |
| 生成文件被手改后漂移 | `--check` 门禁 + 文件头 DO NOT EDIT 声明；是否接 pre-commit/CI 留待后续（spec 不强制） |
| Electron 三处相对路径 import 受影响 | 路径与导出契约锁死不动（D2），Phase 5 步骤 13 回归兜底 |

## 关键技术决策

- **D1**：生成器照搬 paymax 的"逐语言字符串模板、无模板引擎"形态，零新依赖；`--check`/`--verify-header` 合并为同一脚本的不同参数。
- **D2**：`bindings/typescript/yc_common.ts` 的路径、文件名与既有 7 个导出**绝对不变**，常量走新增的同目录文件——Electron 消费点与出包 manifest 的 `share/yc_common/bindings/...` 结构保持兼容。
- **D3**：版本宏（yc_version.h）不纳入 YAML 单源，继续手写——它们由构建期解析（common_abi CMakeLists L23-32 从该头读版本），纳入单源会引入双向生成循环。
- **D4**：语言集合固定 C#/Python/Swift/TypeScript（design 决策点 2），Android Java 不产出（决策点 3：Android 端不直接消费 ABI）。

## 待确认项

- [x] C#/Swift 工具链可用性（Phase 2 步骤 6 实测）：Swift `/usr/bin/swiftc` 可用；本机无 `dotnet`，C# 降级人工审查（已登记 tasks 偏离记录）。
- [x] README `:4` 措辞校准幅度（最小改动 = 仅加一句"多语言常量绑定见 bindings/"）：已按最小改动执行，另在模块表补一行生成绑定入口。
- [x] spec 回流：spec FR-5"替换现有手写 TS 常量定义部分"的前提已修正——现有 TS 绑定未导出常量，实际动作是"新增常量文件 + 私有 LOG_LEVELS 收编"，已在本 plan 与 spec 修订记录对齐。

## 预估复杂度

中等。约 3-3.5 个工作日；模板拼接本身机械，主要工作量在 Phase 0 盘点复核（防 ABI 梳理错误）与四语言模板调试。

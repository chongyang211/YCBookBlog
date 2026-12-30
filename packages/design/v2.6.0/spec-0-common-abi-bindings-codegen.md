# common_abi 多语言绑定生成链（YAML 单源 + 漂移门禁）

> **Story ID**: `0`（无对应需求单号，占位；来源于技术方案 `design-0-ycbookblog-platform-upgrade.md`）
> **Status**: draft
> **Author**: AI（codebuddy，基于设计文档与代码侦察整理，待人 review）
> **Created**: 2026-12-30
> **Updated**: 2026-12-30
> **Sibling Specs**（共享 Story ID `0`，均位于本目录）：`spec-0-common-abi-build-consolidation.md`（本 spec 依赖的前置 spec）、`spec-0-common-core-testing.md`（并行批次），其余见 `design-0-ycbookblog-platform-upgrade.md`「建议的 spec 拆分」表
> **Branch**: `feature/0-common-abi-bindings-codegen`

> 📁 本 spec 存放于 `src/YCBookBlog/packages/design/v2.6.0/`（项目特殊路径约定，详见 `design-0-ycbookblog-platform-upgrade.md` 文件头说明）。
> 🔗 **关联技术方案**：`design-0-ycbookblog-platform-upgrade.md`「建议的 spec 拆分」第 4 项 + 决策点 2（用户已拍板选择方案 A：仿 paymax 引入 YAML 单源生成链）。

## 背景

`common_abi`（`src/YCBookBlog/packages/common_abi/`）当前只有一份手写的 TypeScript 常量绑定（基于 `koffi`），与 README 宣称的"多语言 SDK 矩阵"存在落差：常量/错误码的多语言一致性完全依赖人工同步，没有生成器、没有漂移检测。

参考侧 `paymax_device/palm_manager` 已有一套成熟的生成链路，代码侦察核实如下（`src/paymax_device/palm_manager/scripts/bindings/generate_language_files.py`，共 500 行；`scripts/bindings/gen_common.py` 的 `write_or_check` 函数，第 12-34 行）：

- **输入**：两份中性 JSON（`palm_manager_error_codes.json`、`palm_manager_constants.json`）。这两份 JSON 本身是从更上游的 YAML 预先生成的（该上游生成环节不在 `generate_language_files.py` 范围内，侦察未深入追溯）。错误码 JSON 的结构是 `categories` 包 `codes` 数组；常量 JSON 的结构是 `groups` 包 `constants` 数组。
- **输出**：C#、Python、TypeScript、Swift 四种语言的常量/错误码定义文件，另有一套面向旧 Android 集成方式的 Java 文件（共 11 个输出文件）。生成方式是**逐语言手写字符串模板拼接**，不借助 Jinja 等模板引擎。
- **`--check` 漂移门禁**（`gen_common.py:12-34`）：对每个目标文件，读取现有文件内容（UTF-8），与"刚渲染出的期望内容"做字节级 `!=` 比较；文件不存在时报告为 `(missing)`；全部一致打印 `OK (N files consistent)` 并返回 0，存在任何差异打印 `drift detected` 并返回 1（可用于 CI 门禁或本地预提交检查）。
- **生成文件头部约定**：每个生成文件顶部带 `// AUTO-GENERATED - DO NOT EDIT`（按各语言注释语法）+ `Source:`（指向 YAML 单源路径）+ `Regenerate:`（指向重新生成所用的命令）三行声明。

本 spec 对齐 `design-0-ycbookblog-platform-upgrade.md` 决策点 2（用户已拍板方案 A）：为 `common_abi` 引入同构的 YAML 单源生成链，**只生成"常量 + 错误码"这一层，FFI 封装本身（koffi 函数签名/结构体声明）不在生成范围内，仍手写**，与 paymax 侧的定位完全一致，避免过度设计。

## 目标

- 新增 `common_abi/scripts/bindings/yc_common.yaml` 作为常量与错误码的单一事实来源，覆盖当前手写头文件（`include/yc/*.h`）中已有的全部常量与错误码定义。
- 新增生成脚本 `common_abi/scripts/bindings/generate_language_files.py`（仿 paymax 同名脚本），从 YAML 派生中性 JSON（`yc_common_constants.json`/`yc_common_error_codes.json`），再派生 C#/Python/Swift/TypeScript 四种语言的常量/错误码文件。
- 新增 `--check` 模式（仿 `gen_common.py` 的 `write_or_check`），对已生成文件做字节级漂移检测，返回非零退出码时可阻断 CI 或本地提交。
- 现有手写头文件 `include/yc/*.h` 中的常量/错误码定义**不被替换**，而是新增一个校验步骤，确认 YAML 单源派生出的数值/名称与手写头文件中的 `#define`/`enum` 定义**逐项一致**，防止 YAML 单源与 C ABI 实际导出值出现分歧（对齐 `design-0-ycbookblog-platform-upgrade.md`"校验现有手写头与生成段一致，而非完全替换"的决策描述）。
- 现有手写的 TypeScript 常量定义替换为生成产物（保留 `AUTO-GENERATED` 头部声明），FFI 函数签名/结构体声明部分保持手写不变。

## 非目标

- 不生成/修改 FFI 封装代码本身（koffi 函数声明、结构体 layout 声明等），这部分继续手写，仿照 paymax"生成的只是常量/错误码"的定位。
- 不替换/重写现有手写 C 头文件 `include/yc/*.h` 的内容格式，本 spec 只新增"校验一致性"的步骤，不做头文件生成器（降低破坏已发布 ABI 兼容承诺的风险，见「风险与未决问题」）。
- 不新增 Java/Kotlin 绑定产物：`design-0-ycbookblog-platform-upgrade.md` 决策点 3 已确认 `app_palyer` 的 Android 端当前不直接消费 `common_abi` 的原生 ABI（仅做字段映射文档对齐），因此本 spec 不像 paymax 那样额外产出面向旧 Android 集成方式的 Java 常量文件；若未来 Android 端需要直接消费 `common_abi`，可在后续 spec 中补充。
- 不处理 `common_abi` 多语言矩阵覆盖的具体语言清单之外的语言（如 Kotlin、C++ 客户端包装等），本 spec 固定为 C#/Python/Swift/TypeScript 四种。
- 不涉及 `common_abi` 构建目录/出包流水线改动（`spec-0-common-abi-build-consolidation.md` 的范围，本 spec 依赖其先完成）。

## 用户故事

- 作为 `common_abi` 的维护者，我希望新增一个错误码时只改一份 YAML，就能自动同步到 C#/Python/Swift/TypeScript 四种语言，而不用手动改 4 处容易遗漏的代码。
- 作为代码评审者，我希望 CI（或本地检查）能在有人手改了生成文件却忘记同步 YAML 时报错，而不是让生成文件和源头悄悄分裂。
- 作为消费 `common_abi` SDK 的下游开发者（如 `app_palyer` Electron 端），我希望拿到的 TypeScript 常量文件和 C 头文件里的实际数值完全一致，不用担心绑定层有手动同步遗漏的陈旧值。

## 功能需求

### FR-1：定义 YAML 单源 schema

- 新增 `common_abi/scripts/bindings/yc_common.yaml`，结构参照 paymax 中性 JSON 反推的分组方式：
  - 错误码部分按 `categories`（分类）包 `codes`（错误码：名称、数值、描述）组织。
  - 常量部分按 `groups`（分组）包 `constants`（常量：名称、数值、类型、描述）组织。
- YAML 内容需要覆盖 `common_abi/include/yc/*.h` 中**当前已存在**的全部常量与错误码定义（需先完整梳理现有头文件逐项列出，确保无遗漏，具体头文件清单与条目数量留待 plan 阶段核实后记录进 tasks）。

### FR-2：生成脚本（YAML → JSON → 多语言）

- 新增 `common_abi/scripts/bindings/generate_language_files.py`，流程：读取 `yc_common.yaml` → 生成中性 JSON（`yc_common_constants.json`、`yc_common_error_codes.json`，落盘到 `common_abi/bindings/` 下约定目录）→ 逐语言生成文件：
  - C#：`bindings/csharp/YcCommonConstants.cs`、`YcCommonErrorCodes.cs`
  - Python：`bindings/python/yc_common_constants.py`、`yc_common_error_codes.py`
  - Swift：`bindings/swift/YcCommonConstants.swift`、`YcCommonErrorCodes.swift`
  - TypeScript：`bindings/typescript/yc_common_constants.ts`、`yc_common_error_codes.ts`（或与现有 `bindings/typescript/yc_common.ts` 合并/替换，具体文件切分方式由实施者参考现有 TS 绑定文件组织方式决定）
- 每个生成文件顶部写入 `AUTO-GENERATED - DO NOT EDIT`（按各语言注释语法：C#/Swift/TS 用 `//`，Python 用 `#`）+ `Source: scripts/bindings/yc_common.yaml` + `Regenerate: python scripts/bindings/generate_language_files.py` 三行声明，与 paymax 侧约定一致。
- 生成逻辑采用手写字符串模板拼接方式（不引入 Jinja2 等新依赖），对齐参考侧实现方式与项目"不引入新外部依赖"的编码规则。

### FR-3：现有手写头文件一致性校验

- 新增校验脚本（可与 FR-2 的生成脚本合并为同一脚本的一个子命令，如 `--verify-header`），读取 `include/yc/*.h` 中已有的常量/错误码 `#define`/`enum` 定义，与 YAML 单源派生值逐项比对数值与名称。
- 比对不一致时报错并列出具体差异项（名称、YAML 值、头文件值），退出码非零；比对全部一致时不修改头文件内容，仅报告通过。
- 此校验作为"YAML 单源迁移"阶段的安全网：确保新建的 YAML 不会与已发布 ABI 实际导出值产生分歧（见「风险与未决问题」）。

### FR-4：`--check` 漂移门禁

- 生成脚本支持 `--check` 参数（仿 `gen_common.py` 的 `write_or_check`）：对 FR-2 列出的全部目标文件，比较"现有文件内容"与"重新渲染后的期望内容"，字节级不一致则报告 `drift detected` 并返回非零退出码；文件缺失报告为 `(missing)`；全部一致打印 `OK (N files consistent)` 并返回 0。
- 不带 `--check` 参数时为"写入模式"，直接覆盖目标文件为最新生成内容。

### FR-5：现有手写 TypeScript 常量替换为生成产物

- 现有手写的 TypeScript 常量定义（侦察确认位于 `common_abi` 的 TS 绑定相关文件中）替换为 FR-2 生成的文件，保留 `AUTO-GENERATED` 头部声明；FFI 函数签名/koffi 声明部分保持原有手写代码不变，不受本 spec 影响。
- `app_palyer` Electron 端对该 TS 常量文件的现有引用方式（相对路径引用，参考 `spec-0-app-player-shared-contract.md` 背景中提到的"Electron 现有对 `common_abi/bindings/typescript/yc_common.ts` 的相对路径引用先例"）需确认替换后路径/导出符号保持兼容，不破坏下游引用（具体受影响文件需在 plan 阶段 grep 确认）。

## 非功能需求

- **性能**：生成脚本执行耗时预期秒级（纯文本处理，YAML/JSON 规模小），无特殊性能要求。
- **安全**：无特殊要求。
- **兼容性**：**最高优先级约束**——FR-3 的头文件一致性校验必须在 YAML 单源落地后、生成文件替换现有手写文件之前执行并通过，确保不会因为 YAML 单源与现有手写定义存在数值分歧而破坏已发布的 `1.0.0` ABI 兼容承诺（详见「风险与未决问题」）。
- **可维护性**：生成脚本需要有清晰的使用说明（命令行 `--help` 或 README 补充章节），团队任何人改了 YAML 后知道该跑哪条命令重新生成。

## 数据结构 / API / 接口影响

```
# 新增
common_abi/scripts/bindings/yc_common.yaml                       # 常量 + 错误码单一源
common_abi/scripts/bindings/generate_language_files.py           # 生成脚本（含 --check / --verify-header）
common_abi/bindings/yc_common_constants.json                     # 中性 JSON（生成产物）
common_abi/bindings/yc_common_error_codes.json                   # 中性 JSON（生成产物）
common_abi/bindings/csharp/YcCommonConstants.cs
common_abi/bindings/csharp/YcCommonErrorCodes.cs
common_abi/bindings/python/yc_common_constants.py
common_abi/bindings/python/yc_common_error_codes.py
common_abi/bindings/swift/YcCommonConstants.swift
common_abi/bindings/swift/YcCommonErrorCodes.swift

# 修改（替换为生成产物，保留 AUTO-GENERATED 头）
common_abi/bindings/typescript/yc_common.ts（或拆分为 yc_common_constants.ts / yc_common_error_codes.ts，具体切分方式待 plan 阶段确定）

# 不修改内容，仅新增校验（FR-3）
common_abi/include/yc/*.h
```

## 状态流转 / 业务流程

```
改 YAML（新增/修改常量或错误码）
  → python scripts/bindings/generate_language_files.py --verify-header
      （确认与现有手写 C 头文件无数值分歧，不一致则先解决分歧再继续）
  → python scripts/bindings/generate_language_files.py
      （写入模式，刷新 JSON + 4 语言文件）
  → python scripts/bindings/generate_language_files.py --check
      （CI/本地提交前门禁，确认已提交的生成文件与最新 YAML 一致，无遗漏的手改/漏生成）
```

## 边界情况

| 场景 | 预期行为 |
|------|----------|
| YAML 单源派生值与现有手写头文件数值不一致（如头文件某常量实际是 `0x10` 但梳理 YAML 时误写成 `0x01`） | FR-3 校验脚本必须能检测到并报错，阻止继续生成/替换，需人工核实后修正 YAML（而不是修改头文件，头文件是已发布 ABI 的事实来源） |
| 生成文件被人手改后未重新生成 | `--check` 模式检测出字节级差异，报 `drift detected`，提示应重新运行生成脚本而非手改生成文件 |
| 新增一个只在某一种语言场景下才有意义的常量（如仅 C# 侧需要的某平台特定常量） | 本 spec 范围内不支持"语言特定常量"，YAML 单源设计为所有语言公共可见；如确有语言特定需求，记录为风险项留待后续评估 schema 扩展 |
| TypeScript 常量文件替换后，`app_palyer` Electron 端现有导入路径/符号名发生变化 | 需在 plan 阶段先 grep 全部引用方，替换时保持导出符号名不变（哪怕内部文件切分方式变化），避免破坏下游编译 |

## 验收标准

- [x] `common_abi/scripts/bindings/yc_common.yaml` 存在，覆盖现有 `include/yc/*.h` 中全部常量与错误码定义（无遗漏，通过 FR-3 校验脚本确认）。
- [x] `python scripts/bindings/generate_language_files.py --verify-header` 执行通过，确认 YAML 单源与现有手写头文件数值/名称完全一致。
- [x] `python scripts/bindings/generate_language_files.py` 执行后，C#/Python/Swift/TypeScript 四种语言的常量/错误码文件全部生成，且每个文件头部包含 `AUTO-GENERATED`/`Source`/`Regenerate` 三行声明。
- [x] `python scripts/bindings/generate_language_files.py --check` 在刚生成完的状态下返回 0（`OK (N files consistent)`）；故意手改任一生成文件后再次执行 `--check` 返回非零并报告 `drift detected`。
- [x] `app_palyer` Electron 端对 TS 常量的现有引用（如有）在替换后编译通过，不出现导入错误。
- [x] 现有手写头文件 `include/yc/*.h` 内容未被本 spec 修改（通过 git diff 确认只新增文件，无头文件改动，除非 FR-3 校验发现并修正了既有分歧，此时需在修订记录中说明）。

## 测试点

- **正常路径**：YAML 新增一条常量/错误码后，重新生成四种语言文件，人工抽查数值与命名在各语言文件中正确对应。
- **正常路径**：`--check` 在生成产物与 YAML 一致时返回 0，不一致时返回非零并准确报告缺失/漂移的具体文件。
- **边界条件**：`--verify-header` 在 YAML 与头文件故意制造一处数值不一致时，能准确报出是哪一项、期望值与实际值分别是什么。
- **回归**：生成四种语言文件后，分别用各语言的编译器/解释器做语法检查（C# `csc`/`dotnet build`、Python `python -c "import ..."`、Swift `swiftc -parse`、TypeScript `tsc --noEmit`），确认生成代码本身语法正确可编译（具体工具链是否在实施环境可用需在 plan 阶段确认，若某语言工具链缺失，记录为风险项降级为"人工审查生成文件语法"）。

## 风险与未决问题

| 项目 | 描述 | 状态 |
|------|------|------|
| YAML 单源迁移的"字节级一致性"风险 | 现有常量/错误码定义分散在手写头文件中，梳理成 YAML 单源时如果出现任何一处梳理错误（如进制、符号位、枚举顺序），都可能破坏已发布 `1.0.0` ABI 的兼容承诺；FR-3 的校验步骤是本 spec 应对此风险的核心手段，实施时需格外仔细，建议梳理完成后先人工复核一遍 diff 再跑自动校验 | open |
| README 宣称的"多语言矩阵"具体包含哪些语言，本 spec 假设为 C#/Python/Swift/TypeScript | AI 基于参考侧 paymax 的常见桌面/移动语言矩阵做的假设推断，未逐字核对 `common_abi/README.md` 的实际文案措辞；若 README 实际宣称的语言清单与此不同（如还包含 Kotlin 或不包含 Swift），需在 plan 阶段核实并调整 FR-2 的语言清单 | open |
| C#/Python/Swift/TypeScript 各语言工具链在实施环境是否齐全，用于语法校验 | 实测：Python import / Swift `swiftc -parse` / TS `tsc --noEmit`（借 electron 包本地 tsc）全过；本机无 `dotnet`，C# 降级人工审查（纯 const 声明，已审） | closed（C# 降级已登记 tasks 偏离记录） |
| 是否需要同时产出面向旧 Android 集成方式的 Java 常量文件 | 本 spec 当前结论是不需要（因 `app_palyer` Android 端不直接消费 ABI），但若后续 `spec-0-app-player-feature-parity.md` 或其他方向决定让 Android 直接集成 `common_abi`，需要回来补齐这块 | open（已与设计决策对齐，暂不处理） |

## 实施备注

- 建议先完整梳理一遍 `common_abi/include/yc/*.h` 中全部常量与错误码定义，列成一张"头文件定义 → YAML 条目"对照表，作为 YAML 编写与 FR-3 校验的工作底稿，完成后可归档进 `doc/` 或直接删除。
- 生成脚本的字符串模板拼接风格建议直接参考 paymax `generate_language_files.py` 的代码组织方式（每种语言一个生成函数，公共部分抽成辅助函数），保持可读性。
- `--check` 与 `--verify-header` 建议作为同一 Python 脚本的不同命令行参数而非独立脚本，便于团队记忆唯一入口。

## 修订记录

> 实施过程中如有偏离需要回流到 spec，在此处追加记录。
> 详细流程见 `rules/10-spec-workflow.md` 阶段三补「偏离与回流」。

| 日期 | 修订点 | 关联 tasks 偏离记录 | 修订人 |
|------|--------|---------------------|--------|
| 2026-12-30 | 初始版本：基于 `design-0-ycbookblog-platform-upgrade.md` 决策点 2（用户已拍板方案 A）与 paymax `generate_language_files.py`/`gen_common.py` 代码侦察整理成稿；语言矩阵假设与 Android 绑定范围排除均已在风险项标注 | — | AI |
| 2026-12-30 | plan 阶段侦察回流（关联 `plan-0-common-abi-bindings-codegen.md`）：①FR-5 前提修正——现有 `bindings/typescript/yc_common.ts` **未导出任何常量**（仅 6 interface + loadYcCommon，内部私有 LOG_LEVELS），"替换手写 TS 常量"实际动作 = 新增常量文件 + 私有 LOG_LEVELS 收编生成产物，Electron 三处相对路径 import 的路径/导出契约保持不变；②常量盘点锁定：错误码 14 条（yc_types.h:90-103）+ 枚举 36 个 + 独立宏 4 条，版本宏 8 条不纳入单源（构建期口径）；③README:4 多宿主宣称与实际落差已实测确认，README 措辞校准纳入 plan Phase 5 | — | AI |
| 2026-12-30 | 实施完成回流：①实施结果——YAML 单源 + 生成器 + 10 产物落盘，`--verify-header` 54/54（14 错误码 + 36 枚举 + 4 宏）全绿，`--check` 门禁演练（篡改→非零点名→重生成恢复）通过，T1.2 JSON↔YAML 全量 diff 一致；②FR-5 实际动作与 plan 修订一致：新增 `yc_common_constants.ts`/`yc_common_error_codes.ts`，`yc_common.ts` 仅收编 LOG_LEVELS 数值（7 导出与路径不变）；③偏离——收编导入须带 `.ts` 扩展名（`smoke-test.mjs` 以 Node type-stripping 裸跑 `.ts`，ESM 要求显式扩展），相应在 mini-player-electron `tsconfig.node.json` 开 `allowImportingTsExtensions`+`noEmit`（构建走 electron-vite/esbuild 不经 tsc emit，安全）；④C# 工具链缺失降级人工审查；⑤新增交付物 `scripts/bindings/README.md`（标准流程）与包 README 模块表/措辞校准；⑥Electron 回归 `pnpm typecheck`/`test`(33/33)/`smoke`/`build`（主进程 bundle 含生成常量）全绿；⑦`include/yc/*.h` git diff 零改动 | tasks 偏离记录 2 条 | AI |

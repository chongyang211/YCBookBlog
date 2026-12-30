# Tasks — common_abi 多语言绑定生成链（YAML 单源 + 漂移门禁）

> **Story ID**: `0`（占位）
> **关联**：`spec-0-common-abi-bindings-codegen.md` + `plan-0-common-abi-bindings-codegen.md`
> **Branch**：沿用 `feature/v2.0.2`（用户拍板不单开分支）
> **Created**: 2026-12-30

## 进度概览

| Phase | 内容 | 状态 |
|---|---|---|
| P0 | 单源盘点底稿（头文件→YAML 对照表） | 完成 |
| P1 | YAML + JSON 中间产物 | 完成 |
| P2 | 四语言生成器 + 语法冒烟 | 完成（C# 无 dotnet，降级人工审查，见偏离记录） |
| P3 | --verify-header 头文件一致性校验 | 完成（54/54 绿） |
| P4 | --check 漂移门禁 + 端到端演练 | 完成 |
| P5 | TS 绑定收编 + README 校准 + Electron 回归 | 完成 |

## 任务清单

### Phase 0：单源盘点底稿
- [x] T0.1 逐项核对 15 个头文件的非 guard `#define YC_*` 与全部 enum 值，产出对照表（错误码 14 + 枚举 36 + 独立宏 4；版本宏 8 条不纳入）
- [x] T0.2 定 YAML schema（error_codes: categories→codes；constants: groups→constants，对齐 paymax 中性 JSON 结构）

### Phase 1：YAML 与 JSON 中间产物
- [x] T1.1 编写 `scripts/bindings/yc_common.yaml`
- [x] T1.2 生成器实现 YAML→JSON 派生（bindings/yc_common_{constants,error_codes}.json）并 diff 校验数值

### Phase 2：四语言生成器
- [x] T2.1 C# / Python / Swift / TS 四语言字符串模板 + 文件头三行声明
- [x] T2.2 每语言语法冒烟（Python import / tsc --noEmit；C#/Swift 工具链实测，缺失降级人工审查登记）

### Phase 3：--verify-header
- [x] T3.1 解析 include/yc/*.h 的 #define 与 enum 值与 YAML 逐项比对，不一致列差项返回非零
- [x] T3.2 校验跑通全绿；写进 scripts/bindings/README.md 标准流程

### Phase 4：--check 门禁
- [x] T4.1 write_or_check 字节级比较（missing/drift/OK 三态）
- [x] T4.2 端到端演练：生成→check=0→手改→check 非零并指认文件

### Phase 5：TS 收编与 README
- [x] T5.1 yc_common.ts 私有 LOG_LEVELS 改引生成常量（7 个导出与路径不变）
- [x] T5.2 包 README :34 表格补四语言常量行；:4 措辞校准
- [x] T5.3 Electron 回归：pnpm test + pnpm smoke

## 偏离记录

| 日期 | 状态 | 描述 | 决策 |
|---|---|---|---|
| 2026-12-30 | accepted-as-is | 不新建 `feature/0-common-abi-bindings-codegen` 分支，沿用 `feature/v2.0.2` | 用户拍板 |
| 2026-12-30 | accepted-as-is | C# 冒烟降级为人工审查：本机无 dotnet 工具链 | 生成内容为纯 const 声明，人工审查通过；dotnet 就绪后可补 `dotnet build` 冒烟 |
| 2026-12-30 | plan-updated | yc_common.ts 收编的导入须带 `.ts` 扩展名（smoke-test.mjs 以 Node type-stripping 裸跑 .ts，ESM 要求显式扩展），相应在 mini-player-electron `tsconfig.node.json` 开 `allowImportingTsExtensions` + `noEmit` | typecheck/test/smoke/build 四项全绿 |

## 阻塞记录

（无）

## 完成定义（DoD）

- YAML 单源与 15 个头文件一致（--verify-header 绿）；四语言常量文件生成且语法冒烟过；--check 门禁演练通过；yc_common.ts 收编后 Electron pnpm test/smoke 绿；包 README 与实际产物一致；spec 验收全勾。

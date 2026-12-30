# Technical Design — 对照 paymax_device 架构完善 YCBookBlog 四大工程包（common_core / common_abi / app_palyer / project）

> **关联 Intake**: 无（用户直接对话描述需求，未走 `docs/intake/`）
> **Story ID**: `0`（无对应需求单号，占位）
> **Author**: AI（codebuddy，与用户多轮澄清后整理）
> **Reviewers**: TBD
> **Created**: 2026-12-30
> **Updated**: 2026-12-30
> **Status**: draft

> 📁 本文件：`src/YCBookBlog/packages/design/v2.6.0/design-0-ycbookblog-platform-upgrade.md`
> 📌 **路径约定（用户 2026-12-30 拍板）**：本项目 design / spec / plan / tasks 全部产物统一收敛到 `src/YCBookBlog/packages/design/<VERSION>/` 下，扁平存放、按类型前缀命名区分（`design-`/`spec-`/`plan-`/`tasks-`），不使用仓库根 `designs/`/`specs/`/`plans/`/`tasks/` 的默认路径。
> 评审通过（status: approved）后，由 `/spec-draft` 基于本方案「建议的 spec 拆分」逐个起草子 spec（均属 Story ID `0`，命名为 `spec-0-<slug>.md`，归入同一 `packages/design/v2.6.0/` 目录）。

## 需求背景与目标

- 背景：用户在 `/Users/ugit/CoSpec/src/paymax_device/palm_manager/` 下维护了一套成熟的「C ABI 基础库 + 跨平台接入」工程（`api/` C ABI 层、`core/` 平台无关基础库、`android/` 与 `demo/desktop/` 两个跨平台接入范例）。用户希望参照这套工程的架构模式、构建产物规范、文档组织方式，完善 `/Users/ugit/CoSpec/src/YCBookBlog/packages/` 下四个定位不同但都偏基础设施/工程化的包：
  1. `common_core/`（C++17 基础设施库）
  2. `common_abi/`（跨平台 C ABI / SDK 包）
  3. `app_palyer/`（四端播放器：Qt / Electron / Android / Web）
  4. `project/`（"百宝箱" Web 工具集，六端定位）
- 技术目标（本方案要回答的核心问题）：
  1. `common_core` 如何补齐构建产物规范、示例�covered、文档体系，并识别可进一步沉淀的通用能力？
  2. `common_abi` 如何完善 ABI 设计、跨平台产物与多语言 SDK 输出、构建产物规范与文档？
  3. `app_palyer` 如何在保持代码精简的前提下让四端播放功能更完善、更好维护，并打通 Windows/macOS 等多平台安装包产出？
  4. `project` 作为体量巨大的工程，距离"高质量产品/功能体验"的查缺补漏清单是什么？
- 业务目标 / ROI / 上线节奏：`[TBD]`（用户未给出，本方案只回答技术路线，具体验收标准与节奏由后续 `/spec-draft` + 人确认）。

## 现状分析

### 参考侧：paymax_device/palm_manager（架构侵察结论）

- **分层**：`comm/`（C 契约头单一存放处，错误码/常量/类型三头） → `core/`（平台无关 `PalmSdkCore` 静态库，唯一接口是进程内类型化直连桥 `palm_core_manager.h`，不对外导出，无 `install()`） → `api/`（唯一对外交付层：C ABI 共享库 + 公共头 + 打包/安装/符号门禁）。
- **C ABI 设计**：手写头（数据面）+ YAML 生成段（函数声明/符号清单/版本宏）分离；三段式错误码（`<0` 同步拒绝 / `>0` 业务码 / `0` 受理）+ `error_name/message/category` 自描述查询；`struct_size` 首字段 + 入参尾 `reserved` 做前向兼容；回调按业务域聚合、覆盖式注册、完成回调恰好一次；符号导出用白名单（macOS export list / Linux version script / Windows `.def`，三者由同一份 `palm_manager.yaml` 生成）+ `abi_snapshot.py` 布局快照门禁。
- **bindings**：不是 FFI 代码生成器，只生成"常量 + 错误码"给多语言（`generate_language_files.py` 从两份中性 JSON 派生 C#/Python/Swift/TypeScript 常量文件），FFI 封装本身（JNI/koffi/ctypes/P-Invoke）由各端手写。
- **构建与出包**：`core`/`api` 各自独立 CMake 目标，构建树统一到 `build/pmapi-<target>/`，打包流水线 `scripts/build_package/common.sh` 用钩子式 8 阶段（prepare→configure→build→test→verify→install→post_install→package）产出到 `build/dist/`（`manifest.json` + `SHA256SUMS` + 分平台产物 + 统一 SDK zip）。
- **跨平台接入**：Android 用手写 JNI shim（旧 djinni 已退役）；Electron 侧用 koffi + 独立 `utilityProcess` 隔离 FFI + 超时看门狗 + 有限重生；原生库按 `<platform>-<arch>` 切片暂存 + 导出符号门禁 + 路径脱敏校验；electron-builder 平台级 `files` 会整体替换顶层（需三处全量维护）；NSIS 装有覆盖安装自愈钩子；`dependencies` 只放运行时真正 `require` 的包，前端框架放 `devDependencies` 以便 electron-builder 自动裁剪。
- **文档体系**：`core/doc/01-07` 与 `api/docs/1-5` 均为编号中文文档，统一「背景→设计→流程图→案例」四段式，`01` 单独成章讲"跨域共性契约"，退役文档保留并加横幅声明。

### 目标侧：YCBookBlog 四个包（现状侦察结论）

| 包 | 现状亮点 | 主要缺口 |
|---|---|---|
| `common_core` | 17 个模块（老 6 新 11）分层清晰；7 个 example 内嵌断言可跑 | 10/11 新模块无 example；零单元测试；3 个 build 目录手工零散（`build_min`/`build_min_nt` 产物还被 git 误跟踪）；README/CMake 注释有过期路径（`packages/project/common`、`BOX_USE_COMMON`） |
| `common_abi` | ABI 设计本身扎实（`struct_size`、符号白名单、SOVERSION、出包流水线都已具备） | 13+ 个并存 build 目录无规范；绑定层只有一份手写 TS(koffi)，与 README 宣称的多语言矩阵不符且无生成器/漂移门禁；`build/dist/` 缺 linux-x64 包且基于旧 commit（已过期，`source_has_uncommitted_changes=true`） |
| `app_palyer` | Web 端功能最全（EQ/睡眠定时/字幕/响应式）；Electron 工程架构最完整（三进程隔离+IPC契约+FFI复用common_abi）；Qt 端 CMake 单配置三端条件编译、平台适配抽象干净 | 四端 `MediaItem`/`LoopMode` 字段命名互不一致，`queueLogic`/`lyricsParser` 等逻辑在 Web 与 Electron 重复实现；均**未真正跑出**过 Win/macOS 安装包（Electron 只有配置、Qt 只有 `install()` 规则）；Android 仅 v0.1 雏形缺后台播放/MediaSession；均无 CI |
| `project` | 定位"百宝箱"六端工具集，核心 272 ctest + 前端 426 vitest 基础不薄；九宫格相关功能已存在（`media.image.split` 九宫格切图 + 水印九宫格锚点） | 无 3×3 拼图玩法；e2e 仅 14 条覆盖面窄；Tauri 桌面壳是空壳（README 声称已接的 `box_host_call` 实际未实现）；无 LICENSE，含 LGPL 依赖（`lamejs`）未做合规说明；README 引用的 `specs/`、`plan/`、`docs/` 目录实际不存在于仓库 |

> **重要更正（已与用户确认）**：初次侦察误判 `project/` 未纳入版本控制。核实后 `packages/project/` 在 `YCBookBlog` 仓库（分支 `feature/v2.0.2`）中被完整跟踪（514 个文件），`git status` 干净，最新提交 `b097f9c1`（2026-12-30）。该误判源于把 CoSpec 根仓库的 `.gitignore`（忽略整个 `src/`，预期行为）与 YCBookBlog 自身仓库状态混淆。README 中大量"未 commit"字样是历史记录当时的状态描述，不是当前事实。因此本方案**不包含**"建立版本控制基线"这一项；仅有的真实缺口是 README 引用的 `specs/`、`plan/`、`docs/` 目录确实不存在（内容缺失或存放在别处），已在「风险与未决问题」中登记。

## 总体方案

一句话：**三层分层模式（契约/实现分离 + 生成段单源 + 门禁可执行化）从 paymax_device 迁移到 YCBookBlog，按包适配粒度落地**——`common_core` 对标 `core/`（平台无关基础库，补 example/文档/构建规范，不对外导出）；`common_abi` 对标 `api/`（唯一对外交付层，补多语言绑定生成链 + 构建统一 + 出包刷新）；`app_palyer` 对标 `android/` + `demo/desktop/`（跨平台接入范例，补共享契约层 + 真实出包链路）；`project` 是应用层产品，不直接套用 ABI 模式，而是借鉴其"文档可追溯 + 门禁可执行化"的工程治理思路做产品体验查缺补漏。

```
目标架构（本方案落地后）：

common_core（平台无关 C++17 基础库，内部消费，无 install）
  │  CMakePresets.json 统一 build/<preset>/
  │  doc/01-05 四段式文档 + 10 模块补 example
  ▼
common_abi（唯一对外交付层：yc_common C ABI 共享库 + 多语言常量绑定 + SDK 打包）
  │  scripts/bindings/ 新增 YAML 单源 → JSON → C#/Python/Swift/TS 常量生成链（仿 paymax generate_language_files.py）
  │  CMakePresets.json 统一 build/<preset>/，出包仍落 build/dist/
  ▼
┌─────────────────────────────┬─────────────────────────────┐
│ app_palyer（4 端接入 yc_common）│ project（Web 工具集，不依赖 ABI 分层，独立产品）│
│  packages/app_palyer/shared-contract（TS 共享契约，Web+Electron 复用）│  媒体工坊功能完善 + UI/UX 打磨 + Tauri box_host_call 补齐│
│  Electron/Qt 真实打通 Win/macOS 安装包产出                     │                               │
└─────────────────────────────┴─────────────────────────────┘
```

## 方案对比

### 决策点 1：common_core / common_abi 构建产物如何统一输出到 `build/` 下

| 方案 | 优点 | 缺点 | 结论 |
|------|------|------|------|
| A. 引入 `CMakePresets.json`，预设名对应现有变体（default/min/asan/tsan/ubsan/nomed/static/nt），统一输出 `build/<preset>/` | CMake 官方机制，IDE（CLion/VSCode）原生识别；一处定义避免命令行参数漂移；可清晰替代当前 13+ 个手工 `build_xxx` 目录 | 需要 CMake ≥ 3.21（两包均已要求 3.21+，可行）；预设名需要和现有命名习惯做一次映射迁移 | ✅ 推荐 |
| B. 保留当前"每个变体一个顶层目录"模式，只是手工规范命名 + 写文档说明 | 改动最小，不涉及 CMake 新语法 | 不解决"手工零散、无统一入口"的根因，后续仍会不断长出新 build_xxx 目录；不满足用户"输出都到 build 下"的明确要求（现状变体就是分散在顶层，不在 build/ 下） | ❌ 淘汰 |
| C. 完全照搬 paymax 的 `build/pmapi-<target>/` 命名 + 独立 shell 脚本封装（不用 Presets） | 与参考侧命名风格一致 | paymax 该模式服务于"多目标交叉编译出包"场景，common_core/common_abi 日常开发更需要的是"本机多种 sanitizer/配置快速切换"，CMake Presets 对这个场景更合适；出包场景可与 Presets 共存（出包仍用现有 `scripts/build_package` 风格） | ❌ 淘汰（出包部分吸收，见决策 3） |

**结论**：选 A，日常开发构建用 CMake Presets 输出到 `build/<preset>/`；跨平台交叉出包仍复用 common_abi 已有的 `scripts/build_package/` 风格（该流水线本身已经做得不错，只需把工作区从 13+ 处收敛、并统一产物落 `build/dist/`）。

### 决策点 2：common_abi 多语言绑定生成链的范围

| 方案 | 优点 | 缺点 | 结论 |
|------|------|------|------|
| A. 仿 paymax：新增 YAML 单一源（错误码 + 常量）→ 生成 C 头校验 + 中性 JSON + C#/Python/Swift/TS 常量 + `--check` 漂移门禁 | 彻底解决"README 宣称多语言矩阵，实际只有一份手写 TS"的落差；为未来真正接入 Kotlin/Swift/C# 宿主打好地基；门禁可执行化防止手改 | 工作量较大：需要先把现有手写头（`include/yc/*.h` 里的常量/错误码定义）收敛出一份 YAML 单源，涉及对现有头文件做一次"source of truth 迁移"，需要谨慎保证生成头与手写头字节级一致 | ✅ 推荐（用户已拍板选择此方案） |
| B. 只巩固现有 C/TS，不扩语言 | 改动最小，符合最小改动原则 | 不满足用户"跨平台产物输出，sdk 输出"的原始诉求里对"SDK 完整性"的期待；仅已用到的 TS 继续人工同步，漂移风险仍在 | ❌ 淘汰（用户已否决） |
| C. 按消费方实际需求来定，只做 TS | 最省力 | 同 B，且不具备前瞻性，后续若 app_palyer 新增 Android/iOS 原生端会重走弯路 | ❌ 淘汰 |

**结论**：选 A。注意：**FFI 封装本身（koffi 函数签名/结构体声明）不在生成范围内**，仍手写——生成的只是"常量/错误码"这一层，与 paymax 的定位完全一致，避免过度设计。

### 决策点 3：app_palyer 跨端共享逻辑如何收敛

| 方案 | 优点 | 缺点 | 结论 |
|------|------|------|------|
| A. 新建 TS workspace 共享包（`packages/app_palyer/shared-contract`），Web + Electron 直接引用；Qt/Android 出字段映射文档对齐命名，不强制代码复用 | Web/Electron 同语言可以真正消除重复（`queueLogic`/`lyricsParser`/`MediaItem` 类型等）；Qt/Android 跨语言代码复用不现实，用文档约束成本最低且可落地 | 仍有"四端命名最终对齐"这一轮改动需要触达 Qt（C++）与 Android（Java）现有类型定义，存在兼容性影响（需在 plan 阶段评估调用方） | ✅ 推荐 |
| B. 四端都不改，只写一份协议说明文档 | 零代码改动风险最低 | 不解决 Web/Electron 的实际代码重复问题，维护成本持续累积 | ❌ 淘汰 |
| C. 用代码生成（如从一份 schema 生成 TS + C++ + Java 三端类型） | 理论上最彻底 | 工作量和复杂度远超当前诉求（四端差异大、各自类型系统差异大），属过度设计 | ❌ 淘汰 |

**结论**：选 A。

### 决策点 4：app_palyer Win/macOS 安装包产出方式

| 方案 | 优点 | 缺点 | 结论 |
|------|------|------|------|
| A. Electron 仿 paymax `pack.mjs` 做多目标编排脚本，真实跑出 dmg（mac）+ nsis（win），不做正式签名/公证（ad-hoc，对齐 `identity: null` 模式）；Qt 补 CPack / `macdeployqt` / `windeployqt` 打通安装包产出 | 直接对标参考侧已验证可行的模式；用户明确选择"打通产出"但未选择"需要签名公证"，ad-hoc 签名完全够用，不需要额外证书/账号成本 | 未签名安装包在用户机器上会有安全提示（Gatekeeper/SmartScreen），但这是用户已知且接受的取舍 | ✅ 推荐 |
| B. 同时做正式签名与公证 | 分发体验更好，无安全提示 | 需要 Apple 开发者账号证书 + Windows 代码签名证书，属于额外资金/资质成本，用户未选择此项 | ❌ 淘汰（用户未选） |
| C. 只做 Qt，不动 Electron（Electron 已有配置暂不验证） | 省工作量 | Electron 是四端里"工程完成度最高、最接近可交付"的一端，不验证反而浪费已有投入；不满足用户"打通 Win/macOS 安装包产出"的诉求（未限定只打通一端） | ❌ 淘汰 |

**结论**：选 A。

### 决策点 5：project 包的完善方式

| 方案 | 优点 | 缺点 | 结论 |
|------|------|------|------|
| A. 聚焦产品/功能体验三项（媒体工坊功能完善含九宫格拼图、UI/UX 打磨、桌面壳宿主能力补齐），不引入 CI/合规/应用商店上架相关工作 | 与用户澄清结果完全对齐（用户明确说"是产品体验、功能体验"而非应用商店上架标准）；范围可控 | 不解决 CI 缺失、LGPL 合规说明缺失等工程治理缺口（已在侦察中发现），但这些不在用户本轮诉求范围内 | ✅ 推荐 |
| B. 同时补 CI/合规/发布治理 | 更接近真正的"发布市场标准" | 超出用户本轮明确圈定的范围（三项产品体验维度），属于范围蔓延 | ❌ 淘汰（已与用户确认范围，记录为风险项供后续评估） |

**结论**：选 A；CI/合规缺口记录在「风险与未决问题」供用户后续决定是否单独立项。

## 关键技术决策

- **决策 1**：common_core/common_abi 均采用 `CMakePresets.json` 统一构建产物到 `build/<preset>/` — 理由：CMake 官方机制、IDE 原生支持、一处定义消除当前 13+ 个手工目录的命名漂移；淘汰方案：纯文档规范（不解决根因）、完全照搬 paymax 的 shell 封装（更适合出包场景而非日常开发）。
- **决策 2**：common_abi 新增 YAML 单源多语言绑定生成链（仿 `generate_language_files.py`），只生成常量/错误码，FFI 封装仍手写 — 理由：解决 README 承诺与实现脱节，门禁可执行化防手改漂移；淘汰方案：只巩固 TS 不扩语言（用户已否决）。
- **决策 3**：app_palyer 新建 TS 共享契约包（Web+Electron 复用），Qt/Android 用文档映射对齐命名 — 理由：跨语言代码复用不现实，同语言（TS）复用性价比最高；淘汰方案：纯文档约束四端（不解决 Web/Electron 实际重复）、代码生成三端类型（过度设计）。
- **决策 4**：app_palyer 的 Win/macOS 安装包产出采用 ad-hoc/不签名方式，仿 paymax `pack.mjs` 编排模式 — 理由：用户未选择签名公证选项，ad-hoc 足以验证打包链路；淘汰方案：正式签名公证（需额外证书成本，用户未选）。
- **决策 5**：common_core/common_abi 新旧两套重复设施（`network` vs `net`、`eventbus` vs `topic_bus`、`cache`/`scheduler`/`log` 各两套）仅做文档化区分，不动代码 — 理由：用户拍板选择最小改动原则；淘汰方案：标记 deprecated + 迁移计划、立即清理合并（均超出本轮范围）。
- **决策 6**：project 包聚焦产品/功能体验三项（媒体工坊完善、UI/UX 打磨、桌面壳宿主能力），不在本轮纳入 CI/合规/应用商店上架 — 理由：用户已明确澄清"市场标准"指产品体验非上架合规；淘汰方案：同时补 CI/合规（范围蔓延，已否决）。
- **决策 7（更正后新增）**：project 不需要"建立版本控制基线"前置工作 — 理由：核实后 `packages/project/` 已在 YCBookBlog 仓库中完整跟踪且工作区干净，初次侦察结论有误，已向用户更正并达成一致。

## 跨系统 / 跨仓库影响

| 仓库 / 系统 | 是否改动 | 影响说明 |
|------------|---------|---------|
| `src/paymax_device/`（参考侧） | ❌（仅参照，不改动） | 本方案只借鉴其架构模式，不涉及该仓库任何代码改动 |
| `src/YCBookBlog/packages/common_core/` | ✅ | 新增 `CMakePresets.json`、10 个 example、`doc/` 文档体系；清理 `build_min/`、`build_min_nt/` 的误跟踪产物；README/CMake 注释勘误 |
| `src/YCBookBlog/packages/common_abi/` | ✅ | 新增 `CMakePresets.json`、`scripts/bindings/` 生成链、刷新 `build/dist/` 产物；现有 13+ build 目录收敛 |
| `src/YCBookBlog/packages/app_palyer/mini-player-electron/` | ✅ | 新增/完善打包编排脚本，首次真实产出 dmg/nsis；消费新的共享契约包 |
| `src/YCBookBlog/packages/app_palyer/mini-player-qt/` | ✅ | 新增 CPack/部署脚本；字段命名对齐（需评估兼容影响） |
| `src/YCBookBlog/packages/app_palyer/mini-player-web/` | ✅ | 消费新的共享契约包，替换重复的 `queueLogic`/`lyricsParser` 实现 |
| `src/YCBookBlog/packages/app_palyer/mini-player-android/` | ✅（2026-12-30 交叉核验时按用户澄清更新，原评估为"仅文档对齐"） | 字段映射文档参考（shared-contract，不消费 TS 共享包）+ 播放可靠性代码改造（PlaybackService/MediaSession/后台播放/崩溃修复/QueueLogic 抽取，见 `spec-0-app-player-feature-parity.md`） |
| `src/YCBookBlog/packages/project/` | ✅ | 媒体工坊功能增强、UI/UX 打磨、Tauri 宿主能力补齐 |
| 上下游系统 | — | 均为本地工程/客户端能力，无外部服务依赖变化 |

## 数据结构 / 接口影响（高层）

> 高层示意，非最终定义，具体字段在各子 spec / plan 阶段确定。

```
# common_abi 新增绑定生成源（仿 palm_manager.yaml / error_codes.yaml 模式）
scripts/bindings/yc_common.yaml        # 常量与错误码单一源
  → include/yc/yc_*.h（校验现有手写头与生成段一致，而非完全替换）
  → bindings/yc_common_constants.json / yc_common_error_codes.json
  → bindings/{csharp,python,swift,typescript}/YcCommon*.{cs,py,swift,ts}

# app_palyer 新增共享契约包（TS，高层形态）
packages/app_palyer/shared-contract/
  types.ts        # MediaItem / PlaybackState / LoopMode 对齐后的统一定义
  queueLogic.ts   # 从 Web/Electron 重复实现中抽取的纯函数
  lyricsParser.ts # 同上
  docs/protocol-mapping.md  # Qt(C++)/Android(Java) 字段命名映射表（文档，非代码）
```

## 建议的 spec 拆分（核心产出）

> 共享 Story ID `0`，均以 `spec-0-<slug>.md` 命名归入 `src/YCBookBlog/packages/design/v2.6.0/`。依赖关系已标注，建议按序号大致顺序推进，但不同包之间（1-2 / 3-4 / 5-8 / 9-11）相互独立，可并行。

| 建议 spec（slug） | 边界 / 职责 | 关联仓库 | 依赖 |
|------------------|------------|---------|------|
| `0-common-core-build-and-docs` | common_core 引入 CMakePresets 统一构建产物到 `build/<preset>/`；清理 `build_min`/`build_min_nt` 误跟踪产物；为 10 个缺失 example 的模块补 example；新建 `common_core/doc/`（仿 palm_manager/core/doc 四段式，按"基础设施/数据与通信/媒体解析/测试与示例指南"分篇）；README/CMake 注释勘误；新旧两套设施对照文档 | YCBookBlog | — |
| `0-common-core-testing` | 为 common_core 新 11 模块补充最基础的 ctest（关键路径），接入 CMake `enable_testing()` | YCBookBlog | 依赖 `0-common-core-build-and-docs`（先有统一构建入口再接测试） |
| `0-common-abi-build-consolidation` | common_abi 引入 CMakePresets 收敛 13+ 个 build 目录；刷新 `build/dist/` 产物（补 linux-x64、基于最新 commit 重新出包）；CHANGELOG 修复（重复"变更"标题等小瑕疵） | YCBookBlog | 可与 `0-common-core-build-and-docs` 并行（独立 CMake 工程） |
| `0-common-abi-bindings-codegen` | 新增 YAML 单源（常量+错误码）→ 生成校验头 + JSON + C#/Python/Swift/TS 常量 + `--check` 门禁；替换现有手写 TS 常量定义部分（FFI 签名仍手写） | YCBookBlog | 依赖 `0-common-abi-build-consolidation`（构建入口统一后再接生成链校验） |
| `0-app-player-shared-contract` | 新建 TS 共享契约包（`packages/app_palyer/shared-contract`），Web + Electron 迁移消费 `queueLogic`/`lyricsParser`/`MediaItem` 等；产出 Qt(C++)/Android(Java) 字段映射文档 | YCBookBlog | — |
| `0-app-player-electron-packaging` | 仿 paymax `pack.mjs` 完善打包编排脚本，首次真实产出 mac dmg + win nsis（ad-hoc，不签名） | YCBookBlog | 依赖 `0-app-player-shared-contract`（契约包先落地，打包产物才是最终形态） |
| `0-app-player-qt-packaging` | 补 CPack / `macdeployqt` / `windeployqt`，打通 Qt 端安装包产出 | YCBookBlog | 可与 `0-app-player-electron-packaging` 并行 |
| `0-app-player-feature-parity` | 四端播放功能差距补齐（视具体范围可能再按端拆分，如 Android 后台播放+MediaSession、Qt/Electron 补 EQ 或睡眠定时等），以 `0-app-player-shared-contract` 产出的协议为准 | YCBookBlog | 依赖 `0-app-player-shared-contract` |
| `0-project-media-studio-enhancement` | 图片/音频/视频工坊功能完善度提升，含九宫格 3×3 拼图玩法、切图间隙/白边/圆角/编号预览等缺项补齐 | YCBookBlog | — |
| `0-project-ux-polish` | UI/UX 打磨（视觉一致性、交互细节、响应式/可访问性补齐），具体打磨点留后续 spec 细化 | YCBookBlog | 建议在 `0-project-media-studio-enhancement` 之后或并行（视觉规范统一后再细化交互） |
| `0-project-desktop-host-bridge` | Tauri `box_host_call` 等宿主能力按 README 声称口径补齐实现（当前 `src-tauri/src/lib.rs` 仅注册 log 插件） | YCBookBlog | — |

## 风险与未决问题

| 项目 | 描述 | 状态 |
|------|------|------|
| common_abi 绑定生成链的"单源迁移"风险 | 现有常量/错误码定义在手写头 `include/yc/*.h` 中，迁移到 YAML 单源时必须保证生成结果与现有手写定义字节级一致，否则会破坏已发布的 `1.0.0` ABI 兼容承诺；需要在 plan 阶段先做"生成结果 diff 现有头"的校验步骤 | open |
| common_core/common_abi 新旧两套设施长期并存的技术债 | 本轮只做文档化区分，不代表问题已解决，5 组重复设施（network/net 等）仍会持续增加维护成本；建议后续单独评估是否需要废弃计划 | open（已与用户确认本轮不处理） |
| app_palyer Qt/Android 字段命名对齐的兼容性影响 | Qt（C++ `LoopMode`/`PlaybackState`）与 Android（Java `PlayMode`/`PlayerState.State`）如果要对齐命名，需要先在 plan 阶段评估各自现有调用方，避免破坏性改动范围失控；本设计倾向优先"文档映射"而非强制重命名，具体改动程度留给 `0-app-player-shared-contract` 的 spec 阶段细化 | open |
| app_palyer 未做正式签名/公证，安装包会有系统安全提示 | 用户已确认接受此取舍，仅记录以防后续混淆为"最终可直接分发"的生产级安装包 | accepted-as-is |
| project 的 `specs/`、`plan/`、`docs/` 目录缺失 | README 大量引用这些路径但仓库中不存在，内容缺失原因不明（未提交/存放别处/已丢失），可能影响"产品体验"类 spec 的历史背景追溯；建议后续单独确认是否需要找回或重建 | open |
| project 的 CI/合规缺口（LGPL 依赖 `lamejs`、无 LICENSE、无自动化门禁） | 本轮已与用户确认范围不含这些工程治理项，但产品体验改进（如打磨媒体工坊）可能间接触及这些依赖，建议实施时留意不要引入新的合规风险 | open |
| `0-app-player-feature-parity` 的具体范围已与用户澄清（2026-12-30） | 范围 = "确保基础音视频播放正常工作 + 架构更清晰合理"，Android 后台播放服务 + MediaSession 为**必备项**；高级功能矩阵拉齐（EQ/睡眠定时等）不在本轮，如需另行立项。已按此口径落成 `spec-0-app-player-feature-parity.md` | resolved |

## 评审记录

| 日期 | 评审人 | 评审结论 | 关键意见 / 调整 |
|------|--------|---------|----------------|
| —    | —      | 待评审   | —              |

## 修订记录

| 日期 | 修订点 | 修订人 |
|------|--------|--------|
| 2026-12-30 | 初始版本：基于 5 路架构侦察（paymax_device api/core/android/demo-desktop + YCBookBlog 四包现状）与多轮用户澄清整理成稿；含对 project 版本控制状态的侦察更正 | AI |
| 2026-12-30 | 11 篇子 spec 全部起草完成后的 AI 交叉核验修正：①跨系统影响表 Android 行由"⚠️ 仅文档对齐"更新为 ✅（用户澄清 feature-parity 范围含 Android 播放可靠性代码改造，不影响 shared-contract 的"Android 不消费 TS 共享包"结论）；②风险项"feature-parity 范围未细化"更新为 resolved（用户已拍板范围与必备项） | AI |

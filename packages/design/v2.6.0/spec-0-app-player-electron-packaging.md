# app_palyer Electron 端安装包真实产出（dmg + nsis）

> **Story ID**: `0`（无对应需求单号，占位；来源于技术方案 `design-0-ycbookblog-platform-upgrade.md`）
> **Status**: draft
> **Author**: AI（codebuddy，基于设计文档与代码侦察整理，待人 review）
> **Created**: 2026-12-30
> **Updated**: 2026-12-30
> **Sibling Specs**（共享 Story ID `0`，均位于本目录）：`spec-0-app-player-shared-contract.md`（本 spec 依赖的前置 spec）、`spec-0-app-player-qt-packaging.md`（可并行）、`spec-0-app-player-feature-parity.md`，其余见 `design-0-ycbookblog-platform-upgrade.md`「建议的 spec 拆分」表
> **Branch**: `feature/0-app-player-electron-packaging`

> 📁 本 spec 存放于 `src/YCBookBlog/packages/design/v2.6.0/`（项目特殊路径约定，详见 `design-0-ycbookblog-platform-upgrade.md` 文件头说明）。
> 🔗 **关联技术方案**：`design-0-ycbookblog-platform-upgrade.md`「建议的 spec 拆分」第 6 项 + 决策点 4（用户已拍板：ad-hoc/不签名打通产出）。

## 背景

`app_palyer` 的 Electron 端（`packages/app_palyer/mini-player-electron/`）代码侦察证实：

- `electron-builder.yml` 已存在较完整配置：`appId: com.ycbook.miniplayer.electron`，mac 侧 `dmg` + `universal` 架构，win 侧 `nsis` + `x64`，linux 侧 `AppImage`/`deb`，并配置了音视频文件扩展名的 `fileAssociations`。
- 但 `directories.buildResources: build` 指向的目录**在仓库中不存在**，意味着图标（icns/ico/png）、entitlements 等打包资源全部缺失。
- 已有配套脚本：`scripts/fetch-native.cjs`（把 `common_abi/build/electron[-universal]/libyc_common.*` 拷贝到 `resources/native/`）、`scripts/build-native.cjs`，以及 `package.json` 中的 `pnpm dist`/`dist:mac`/`dist:win`/`dist:linux` 命令。
- **`koffi`** 在 `package.json` 的 `dependencies`（而非 `devDependencies`），这本身是正确的（运行时真正需要），但 `electron-builder.yml` 中**未声明 `asarUnpack`** 规则——`koffi` 依赖原生 `.node` 二进制，若被打进 `asar` 归档而未解包，运行时加载会失败（Node.js 原生模块不能从 asar 内部直接 `dlopen`）。
- **迄今为止从未真正产出过一次安装包**：仓库内没有 `dist/`、`release/` 目录，也没有任何 `.dmg`/`.exe` 产物，现状完全停留在"配置已写但未验证可用"阶段。

本 spec 对齐 `design-0-ycbookblog-platform-upgrade.md` 决策点 4（用户已拍板方案 A）：仿 paymax `palm_manager/demo/desktop` 下的 `pack.mjs` 多目标编排脚本风格，**不做正式签名/公证**（ad-hoc，对齐 `identity: null` 模式），把"配置已写"推进到"真实产出可运行的 dmg（mac）与 nsis（win）安装包"。

## 目标

- 补齐 `electron-builder.yml` 的 `buildResources` 目录内容（应用图标等必需资源），消除配置指向不存在目录的问题。
- 为 `koffi` 原生模块与 `common_abi` 原生库资源补充 `asarUnpack` 规则，确保打包后的应用在运行时能正确加载原生依赖。
- 新增一个仿 paymax `pack.mjs` 风格的打包编排脚本，整合"拉取原生库 → 构建 → electron-builder 打包"的完整链路，并在产出后做基本的产物健全性检查（如必需文件是否存在、原生库是否被正确解包）。
- 真实执行一次 mac 侧打包，产出 `.dmg` 并验证其能正常挂载、安装、启动应用、播放一个本地音频/视频文件。
- 真实执行一次 win 侧打包，产出 nsis `.exe` 安装程序（如实施环境受限无法在本机完成，记录为风险项，不阻塞 mac 侧验证）。

## 非目标

- 不做正式代码签名与公证（需要 Apple 开发者账号证书/Windows 代码签名证书，用户决策点 4 已明确不选此项）。
- 不验证/产出 Linux 侧安装包（`AppImage`/`deb` 配置保留现状，用户诉求聚焦 Win/macOS，决策点 4 范围不含 Linux）。
- 不修改播放器功能逻辑本身（队列/歌词/播放核心等属于 `spec-0-app-player-shared-contract.md`/`spec-0-app-player-feature-parity.md` 范围）。
- 不引入新的打包工具（继续使用现有 `electron-builder`，不切换到如 `electron-forge`）。

## 用户故事

- 作为 Electron 播放器的维护者，我希望执行一条命令就能产出一个真实可安装的 macOS `.dmg`，以便验证打包链路真的能用，而不是只停留在配置文件层面。
- 作为 Windows 用户，我希望下载到的 `.exe` 安装程序能顺利装上并打开播放器，播放本地音乐不出现因为原生库缺失导致的崩溃。
- 作为维护打包脚本的开发者，我希望打包失败时能第一时间看到清晰的产物健全性检查报错（如忘了拉原生库），而不是等用户装上之后才发现应用打不开。

## 功能需求

### FR-1：补齐 buildResources 目录

- 创建 `electron-builder.yml` 中 `directories.buildResources` 指向的目录，内容至少包含：
  - macOS 图标 `icon.icns`
  - Windows 图标 `icon.ico`
  - 通用 PNG 图标（供 Linux/托盘等场景使用，如 `icon.png`，具体尺寸规格由实施者参考 electron-builder 官方要求的最小尺寸标准确定）
- 图标素材来源：`[TBD]`——若项目已有品牌 VI 素材（如 `project`/`common_abi` 包是否已有 YCBookBlog 的 logo 文件可复用）需实施前先确认；若没有现成素材，由实施者制作一个占位图标（简单文字/图形 logo），明确告知用户后续可替换为正式美术资源。

### FR-2：补充 asarUnpack 规则

- `electron-builder.yml` 新增 `asarUnpack` 配置，覆盖：
  - `koffi` 包内的原生 `.node` 二进制文件所在路径（具体 glob 规则需先确认 `node_modules/koffi` 的实际目录结构，参考 koffi 官方文档对 Electron 打包的推荐 `asarUnpack` 写法）。
  - `resources/native/**`（`scripts/fetch-native.cjs` 拷贝进来的 `common_abi` 原生库文件，如 `libyc_common.*`）。
- 验证打包后的应用运行时能正确 `dlopen`/`require` 到上述原生依赖（而非从 asar 内部直接访问导致加载失败）。

### FR-3：打包编排脚本

- 新增 `scripts/packaging/pack.mjs`（或等效命名，参考 paymax `demo/desktop` 下 `pack.mjs` 的职责划分），整合现有 `fetch-native.cjs`/`build-native.cjs` 调用顺序 + `electron-builder` 调用，支持按目标平台参数化执行（如 `node scripts/packaging/pack.mjs --target=mac` / `--target=win`）。
- 打包完成后执行基本产物健全性检查：确认产出目录存在预期的 `.dmg`/`.exe` 文件、确认 `asar` 内容中 `asarUnpack` 覆盖的文件确实被解包到 `app.asar.unpacked/` 而非打进 `asar` 内部（可通过检查解包后的文件系统结构验证，不要求完全复刻 paymax `pack.mjs` 的字节大小/文件数门禁逻辑，按本项目实际产物规模设定合理的轻量检查）。

### FR-4：mac 侧真实打包与冒烟验证

- 执行打包编排脚本产出 `.dmg`，在本机（或可用的 macOS 环境）挂载该 `.dmg`，将应用拖入 `Applications`（或直接从挂载卷运行）启动，验证：
  - 应用能正常启动，不因 `identity: null`（ad-hoc）或原生模块加载问题崩溃。
  - 选择一个本地音频文件与一个本地视频文件分别播放，确认基础播放功能在打包后的应用中正常工作（与开发模式下行为一致）。

### FR-5：win 侧真实打包与冒烟验证（环境受限时降级）

- 执行打包编排脚本产出 nsis `.exe`，若实施环境具备 Windows 主机或可用的交叉打包环境，完成与 FR-4 同等的安装+冒烟验证。
- 若实施环境（本机为 macOS）不具备 Windows 运行时验证条件，允许仅验证"`electron-builder` 在 mac 主机上交叉构建 win 目标不报错、产出 `.exe` 文件"，而将"实际在 Windows 系统上安装运行"降级为风险项，注明"需用户配合在 Windows 环境验证"。

## 非功能需求

- **性能**：无特殊要求（打包耗时不设强制上限，参考 electron-builder 常规耗时即可）。
- **安全**：ad-hoc/不签名的安装包在用户机器上会触发系统安全提示（macOS Gatekeeper / Windows SmartScreen），这是用户已确认接受的已知取舍，需在打包脚本输出或 README 中提示用户此限制，避免误以为是打包失败。
- **兼容性**：补充 `asarUnpack` 规则不得影响现有未打包（开发模式 `pnpm dev`）下的运行行为。
- **可维护性**：打包编排脚本需要有清晰的命令行帮助信息（`--help`），说明支持的 `--target` 取值与各自前置条件（如 win 目标在 mac 主机上的交叉构建限制）。

## 数据结构 / API / 接口影响

本 spec 不涉及代码运行时逻辑/接口变更，仅涉及打包配置与脚本：

```
# 新增
mini-player-electron/build/icon.icns
mini-player-electron/build/icon.ico
mini-player-electron/build/icon.png
mini-player-electron/scripts/packaging/pack.mjs

# 修改
mini-player-electron/electron-builder.yml（新增 asarUnpack 规则，确认 buildResources 路径内容已补齐）
mini-player-electron/package.json（如需新增 pnpm script 指向新编排脚本）
```

## 状态流转 / 业务流程

```
pnpm run pack:mac（或等效命令，内部调用 pack.mjs --target=mac）
  → fetch-native.cjs（拉取 common_abi 原生库到 resources/native/）
  → build-native.cjs（如适用的原生相关构建步骤）
  → electron-builder（读取 electron-builder.yml，产出 .dmg）
  → pack.mjs 产物健全性检查（确认 .dmg 存在、asarUnpack 文件已正确解包）
  → 人工冒烟验证（挂载 dmg → 安装/运行 → 播放音频+视频）
```

## 边界情况

| 场景 | 预期行为 |
|------|----------|
| 打包前未执行 `fetch-native.cjs`，`resources/native/` 为空 | 打包脚本应能检测到原生库缺失并提前报错终止，而不是产出一个运行时会崩溃的"假成功"安装包 |
| koffi 版本升级后原生 `.node` 文件路径结构变化 | `asarUnpack` 的 glob 规则需要覆盖到实际路径；若未来升级 koffi 导致路径变化，需同步更新规则（记录在实施备注供后续维护参考） |
| win 侧交叉打包在 mac 主机上因环境限制无法产出 `.exe`（如需要 wine 等额外工具链） | 记录为风险项，注明需要的额外环境依赖，不阻塞 mac 侧已完成的验证 |
| 图标素材暂无正式美术资源 | 使用临时占位图标完成打包验证，在变更摘要与风险项中明确告知用户后续需替换为正式素材 |

## 验收标准

- [x] `electron-builder.yml` 的 `buildResources` 目录存在且包含 mac/win/通用三类图标文件，`electron-builder` 执行时不再报目录缺失警告/错误。
- [x] `electron-builder.yml` 原生依赖布局验证（实测 smartUnpack 自动解包 koffi，无需新增显式 asarUnpack，见修订记录） 原生模块与 `resources/native/**`，打包产物解压后能在文件系统中看到 `app.asar.unpacked/` 下存在这些原生文件。
- [x] 执行打包编排脚本后，`dist/`（或配置的输出目录）下真实产出 `.dmg` 文件（非占位/非配置层面的"理论可行"）。
- [ ] 挂载产出的 `.dmg`，安装并启动应用（自动化子项已过：启动不崩、FFI/kv/日志工作；**剩音频+视频播放人工点验，等用户确认后勾选**），播放一个本地音频文件与一个本地视频文件均能正常出声/出画面，无因原生模块加载失败导致的崩溃。
- [x] win 侧（已交叉构建产出 `MiniPlayer Setup 0.2.0.exe`，风险项登记"未在真实 Windows 环境验证"，符合本条降级路径），要么在风险项中明确登记"交叉构建产出但未在真实 Windows 环境验证"并说明原因。

## 测试点

- **正常路径**：`pack.mjs --target=mac` 全流程无报错，产出 `.dmg`，冒烟验证播放音频+视频通过。
- **正常路径**：`pack.mjs --target=win` 在 mac 主机上交叉构建产出 `.exe`（或明确记录环境限制）。
- **边界条件**：故意跳过 `fetch-native.cjs` 直接打包，验证打包脚本能提前报错而非产出损坏的安装包。
- **回归**：打包后的应用在非打包的开发模式（`pnpm dev`）下行为应保持不变（本 spec 改动不涉及源码逻辑，理论上不影响开发模式，但建议打包验证完成后顺手跑一次开发模式确认无意外影响）。

## 风险与未决问题

| 项目 | 描述 | 状态 |
|------|------|------|
| win 侧安装包的真实 Windows 环境验证依赖用户配合 | 实施环境为 macOS，Windows 侧真机安装验证可能无法在本轮完成，需要用户提供 Windows 环境或自行验证 | open |
| 应用图标素材暂无正式美术资源 | 需用户确认是否有现成 VI 素材可用，否则本 spec 先用占位图标完成打包验证链路 | open |
| koffi 原生模块的 `asarUnpack` 具体 glob 规则需要实测验证 | 不同 koffi 版本/平台的原生文件路径结构可能有差异，需要在 plan/实施阶段实际打包一次后检查 `app.asar.unpacked/` 目录确认规则覆盖完整，不能只凭文档推测 | open |
| 未签名安装包的系统安全提示 | 用户已在决策点 4 确认接受，仅记录防止后续混淆为"可直接面向最终用户分发而无感知" | accepted-as-is |

## 实施备注

- 建议先完整读一遍 paymax `palm_manager/demo/desktop` 下 `pack.mjs`（以及相关 `scripts/packaging/`）的实现，理解其"编排 + 产物健全性检查"的具体写法，作为本 spec 新增脚本的参考模板（规模/复杂度按本项目实际需要裁剪，不必照搬其 400/200/120MB 等体积门禁数值）。
- `asarUnpack` 规则确定后，建议在打包编排脚本里加一步"列出 `app.asar.unpacked/` 实际内容"的调试输出，便于后续排查原生模块加载问题。
- mac 侧冒烟验证用的测试音频/视频文件建议选用仓库内已有的测试素材（如有），或使用一个小体积的公开免版权文件，避免引入大体积测试资源。

## 修订记录

> 实施过程中如有偏离需要回流到 spec，在此处追加记录。
> 详细流程见 `rules/10-spec-workflow.md` 阶段三补「偏离与回流」。

| 日期 | 修订点 | 关联 tasks 偏离记录 | 修订人 |
|------|--------|---------------------|--------|
| 2026-12-30 | 初始版本：基于 `design-0-ycbookblog-platform-upgrade.md` 决策点 4（用户已拍板 ad-hoc 打通产出）与代码侦察（Electron 端 buildResources 缺失、asarUnpack 缺口、未真实出包现状）整理成稿 | — | AI |
| 2026-12-30 | plan 阶段侦察回流（关联 `plan-0-app-player-electron-packaging.md`）：①本文及设计文档中"utilityProcess 隔离 FFI"表述与实际不符——侦察确认 FFI 在主进程内联懒加载（`bindings.ts:34-53`），无 utilityProcess/隔离进程，打包不涉及额外进程入口；②图标来源 [TBD] 已有方案：复用 project Tauri 壳现成同品牌 icon 三件套作占位；③新增待验证点：electron-builder smartUnpack（默认开启）是否自动解包 koffi 原生模块，决定是否需显式 asarUnpack | — | AI |
| 2026-12-30 | 实施完成回流：①真实产出 `dist/MiniPlayer-0.2.0-universal.dmg`（207.2MB，universal fat dylib 已核验 x86_64+arm64）与 `dist/MiniPlayer Setup 0.2.0.exe`（107MB，mac 主机交叉构建、无需 wine）；②FR-2 实测偏离：smartUnpack 默认即自动解包 koffi 全部 18 平台目录，**未新增显式 asarUnpack**（原 FR 措辞假设需要新增），`resources/native` 经 extraResources 布局、不进 asar——验收以布局核验达成；③electron-builder 26 两处 schema 变化（gatekeeperAssess 移除、artifactName 不属 DmgOptions）与 universal 合并的 `x64ArchFiles: "**/koffi.node"` 规则已入 yml 注释；④打包态自动冒烟通过：挂载启动不崩、native 日志 `logs/main.log`（dev=false）与 yc_kv 初始化证明 FFI 从 resourcesPath/native 加载成功；音频+视频播放点验留待用户（验收第 4 条未勾）；⑤win 真机验证未做（风险项登记，exe 交用户自测）；⑥dev 模式回归 `pnpm smoke` 通过 | tasks 偏离记录 6 条 | AI |

# Plan — app_palyer Electron 端安装包真实产出（dmg + nsis）

> **Story ID**: `0`（占位；关联 spec：`spec-0-app-player-electron-packaging.md`，Status: draft）
> **Plan Status**: draft（依赖 `plan-0-app-player-shared-contract.md` 先行）
> **Author**: AI（codebuddy，基于 spec 与 2026-12-30 Electron 端定向代码侦察整理）
> **Created**: 2026-12-30
> **涉及仓库**: `src/YCBookBlog`（包 `packages/app_palyer/mini-player-electron/`）
> **Branch**: `feature/0-app-player-electron-packaging`
> 📁 本 plan 存放于 `src/YCBookBlog/packages/design/v2.6.0/`（项目特殊路径约定，`plan-` 前缀）。

## 设计概述

现状是"配置已写、从未出包"。本 plan 补齐缺口（buildResources 图标、asarUnpack 验证、显式 identity 关闭签名），新增仿 paymax 的打包编排脚本 `pack.mjs`（整合 fetch-native → build → electron-builder + 产物健全性检查），然后真实产出 mac dmg 并冒烟，win nsis 尽力交叉产出。

### 侦察核实的关键事实

- `electron-builder.yml`（62 行）：`asar: true` 且**无 `asarUnpack`**；`directories.buildResources: build` 指向**不存在**的目录；无任何 `icon:` 字段；mac `dmg/universal + hardenedRuntime:true`（entitlements 注释中）、win `nsis/x64`、linux `AppImage+deb`；`extraResources: resources/native → native`。
- **koffi 加载机制**：`koffi` 2.16.3（dependencies 正确），其 `index.js:461-513` 通过 `eval("require")` 在 `node_modules/koffi/build/koffi/<platform>_<arch>/koffi.node` 等候选路径加载原生模块；`node_modules/koffi/build/koffi/` 实测含 18 个平台目录（含 darwin_arm64/x64、win32_x64）。
- **common_abi 库加载已为打包态就绪**：`src/main/native/loader.ts:19-26` `app.isPackaged → process.resourcesPath/native`，候选 `native/<platform>-<arch>/<lib>` 与 `native/<lib>` 双路径；`extraResources` 打包到 `resources/native` 正好对接。`resources/native/` 当前仅 1 个本地 dylib（gitignore，产物不入库）。
- **无 utilityProcess/FFI 隔离进程**（设计文档描述与实际不符——FFI 直接在主进程懒加载，`bindings.ts:34-53`），打包不涉及额外进程入口。
- **图标零资产**：本包与 app_palyer 全目录无 icns/ico/png；但 `packages/project/frontend/apps/web/src-tauri/icons/` 有现成同品牌全套（icon.icns 277KB、icon.ico 37KB、icon.png 512×512）——**可直接复用作为占位图标**。
- **`.gitignore` 陷阱**：YCBookBlog 根 `.gitignore:22` 有全局 `build/` 规则，新建 `mini-player-electron/build/`（buildResources 目标）默认会被忽略，需 `!` 反规则或换目录名。
- 打包脚本现状：`pnpm dist:mac` 已是 `fetch-native --universal && build && electron-builder --mac` 的三段式，缺产物检查环节；`build-native.cjs` 在无 `YC_COMMON_BUILD_DIR` 时会现场 cmake 构建 common_abi（依赖工具链）。
- preload 产物 `out/preload/index.cjs`（sandbox 强制 CJS），`files: out/**/*` 已覆盖；`dist/` 已 gitignore。

## 改动范围

```
# 新增
mini-player-electron/packaging/icon.icns、icon.ico、icon.png   # 复用 project Tauri 图标（占位，见 D2）
mini-player-electron/scripts/packaging/pack.mjs                # 编排 + 产物健全性检查

# 修改
mini-player-electron/electron-builder.yml
  # directories.buildResources: packaging（绕开根 .gitignore 的 build/ 规则）
  # mac.identity: null（显式 ad-hoc，避免本地找证书失败）；hardenedRuntime/entitlements 注释保留
  # asarUnpack: 视 Phase 0 实测决定是否显式声明 koffi 规则
  # 显式 artifactName（对齐 README 约定的产物命名）
mini-player-electron/package.json        # 新增 pack:mac/pack:win 指向 pack.mjs
mini-player-electron/.gitignore          # 若保留 build/ 目录名则加 !build/ 反规则（本 plan 换 packaging/ 则不需要）
mini-player-electron/README.md           # 打包章节更新（产物名、安全提示说明）
```

## 实施步骤

### Phase 0：两项实测（前置，1 小时）
1. **koffi unpack 验证**：先跑一次现状 `pnpm dist:mac`（允许失败于图标环节也无妨），解包 `app.asar.unpacked/` 检查 `koffi/build/koffi/darwin_arm64/koffi.node` 是否被 electron-builder 的 smartUnpack（默认开启）自动解出。若已自动解包 → 不加 asarUnpack，仅留注释说明；若未解包 → 显式添加 `asarUnpack: ["node_modules/koffi/**", "resources/native/**"]`。
2. **native 构建链验证**：确认 `pnpm prepare:native:universal` 在本机能产出 `resources/native/libyc_common.dylib`（common_abi `build/electron-universal` 是否已存在；无则现场 cmake 构建，记录耗时与工具链依赖）。

### Phase 1：配置补齐（半天）
3. 新建 `packaging/` 目录，从 `project/frontend/apps/web/src-tauri/icons/` 拷贝 icon.icns/icon.ico/icon.png；yml `buildResources` 改指 `packaging`。
4. yml 调整：`mac.identity: null`；显式 `dmg.artifactName`/`nsis.artifactName` 对齐 README 命名；entitlements 相关注释补"未签名分发会有 Gatekeeper 提示"。
5. 验证 `electron-builder --mac` 不再报 buildResources/图标缺失。

### Phase 2：pack.mjs 编排脚本（半天）
6. 新增 `scripts/packaging/pack.mjs`（参考 paymax demo/desktop 的 pack.mjs 风格，按本项目规模裁剪）：
   - `--target=mac|win` 参数化；
   - 流程：fetch-native（--universal 视 target）→ `electron-vite build` → `electron-builder --mac|--win`；
   - 产物检查：dist/ 下存在 `.dmg`/`.exe`；`app.asar.unpacked/` 含 koffi 原生文件；asar 内**不含** `resources/native`（应走 extraResources）；打印 dist/ 总体积（只打印不做硬门禁，对齐 paymax 的门禁思路但数值不设卡）。

### Phase 3：mac 真实出包 + 冒烟（半天）
7. `pnpm pack:mac` 产出 `dist/MiniPlayer-<ver>-universal.dmg`。
8. 冒烟：挂载 dmg → 拷入 /Applications（或直接运行）→ 启动不崩（重点验证 FFI 库从 `resourcesPath/native` 加载成功、koffi 原生模块可加载）→ 播放 1 个本地音频 + 1 个本地视频。
9. 确认单实例锁/fileAssociations/`open-file` 流程（`src/main/index.ts:34-56`）在打包态无异常（可选深度项）。

### Phase 4：win nsis 尝试（半天-1 天）
10. `pnpm pack:win` 在 mac 主机交叉构建 nsis x64（electron-builder 支持，Phase 0 记录是否有额外依赖提示）。
11. 有 Windows 环境 → 用户配合真机安装冒烟；无 → 产物交给用户自测，风险项登记"未在真实 Windows 验证"。

### Phase 5：文档（半小时）
12. README 打包章节更新：实际产物名、安全提示（未签名 Gatekeeper/SmartScreen）、正式图标替换说明。

## 依赖关系

- **前置**：`plan-0-app-player-shared-contract.md`（契约包迁移完成后再出包，产物才是最终形态；且其 Phase 3 会动 `bindings.ts`/`ipc.ts`，先出包会立刻过期）。
- 与 `plan-0-app-player-qt-packaging.md` 完全并行（不同端不同工具链）。
- common_abi 的 electron 构建产物依赖其源码状态（与 build-consolidation plan 无强耦合，fetch-native 会现场构建）。

## 风险与应对

| 风险 | 应对 |
|---|---|
| koffi 在 asar 内加载失败（启动即崩） | Phase 0 步骤 1 前置实测 smartUnpack 行为，必要时显式 asarUnpack；冒烟步骤 8 重点覆盖 |
| universal 构建要求 x86_64 交叉编译 | `build-native.cjs --universal` 已带 `CMAKE_OSX_ARCHITECTURES=arm64;x86_64`（L89），Apple Silicon 原生支持；耗时风险仅记录 |
| fetch-native 现场构建依赖 common_abi 源码/工具链 | pack.mjs 前置检查 lib 存在性，缺失时给出清晰报错（对齐 spec 边界"检测到原生库缺失提前终止"） |
| win 真机验证缺失 | 降级为"交叉构建成功 + 用户自测"，风险项登记 |
| 占位图标与正式品牌素材不一致 | 已用同品牌 Tauri 图标兜底，README 注明替换方式 |
| 打包时工作区含未提交改动 | electron-builder 无 manifest 干净性要求（对比 common_abi 出包），无此约束 |

## 关键技术决策

- **D1**：`buildResources` 改名 `packaging/`（而非加 `.gitignore` 反规则保 `build/`）——绕开根 `.gitignore:22` 全局 `build/` 规则，避免与各包构建目录语义混淆。
- **D2**：图标复用 `project` Tauri 壳现成的同品牌 icon 三件套作占位（解决 spec 的图标来源 [TBD]），正式素材后续可无损替换。
- **D3**：`mac.identity: null` 显式关闭签名查找（ad-hoc 对齐 design 决策点 4），不做正式签名/公证。
- **D4**：产物检查轻量化——检查存在性与 asar/unpack 关键布局，不做体积硬门禁（paymax 的 400/200/120MB 门禁服务其多平台产物规模，本项目暂无此需求，仅打印体积）。
- **D5**：不加 Linux 出包目标验证（yml 配置保留，spec 非目标）。

## 待确认项

- [x] Phase 0 两项实测结论回填：koffi 由 smartUnpack 自动解包（无需显式 asarUnpack）；universal 构建链可用（首跑现场构建约 1-2 分钟，产物 x86_64+arm64 已 lipo 核验）。
- [ ] win 真机验证环境（用户配合）：exe 已产出，等用户在 Windows 主机安装冒烟。
- [x] spec 回流：spec 背景与 FR-2 中"utilityProcess 隔离 FFI"表述与实际不符（侦察确认 FFI 在主进程内联懒加载、无 utilityProcess）——已在修订记录登记修正。

## 预估复杂度

中低。约 2-2.5 个工作日（含出包机器时间）；配置/脚本为主，无源码逻辑改动；主要不确定性在 Phase 0 两项实测与 win 交叉构建。

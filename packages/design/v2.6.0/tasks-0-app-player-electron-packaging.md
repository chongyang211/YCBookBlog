# Tasks — app_palyer Electron 端安装包真实产出（dmg + nsis）

> **Story ID**: `0`（占位）
> **关联**：`spec-0-app-player-electron-packaging.md` + `plan-0-app-player-electron-packaging.md`
> **Branch**：沿用 `feature/v2.0.2`（用户拍板不单开分支）
> **Created**: 2026-12-30

## 进度概览

| Phase | 内容 | 状态 |
|---|---|---|
| P0 | 两项实测（koffi unpack / native 构建链） | 完成（实测随首次出包一并完成） |
| P1 | 配置补齐（packaging/ 图标 + yml） | 完成 |
| P2 | pack.mjs 编排脚本 | 完成 |
| P3 | mac 真实出包 + 冒烟 | 完成（dmg 207.2MB；启动/FFI/kv/日志自动验证过，播放点验待用户） |
| P4 | win nsis 交叉构建尝试 | 完成（exe 107MB，无需 wine；真机验证待用户） |
| P5 | README 打包章节 | 完成 |

## 任务清单

### Phase 0：两项实测
- [x] T0.1 实测 electron-builder smartUnpack 对 koffi 原生模块的行为（自动解包→不加显式 asarUnpack 仅留注释；否则显式声明）
- [x] T0.2 实测 native 构建链：`prepare:native:universal` 能否产出 resources/native/libyc_common.dylib（记录耗时与工具链依赖）

### Phase 1：配置补齐
- [x] T1.1 新建 `packaging/` 目录，拷贝 project Tauri 图标三件套（icns/ico/png）；yml `buildResources` 改指 packaging
- [x] T1.2 yml：`mac.identity: null`；显式 artifactName 对齐 README 命名；Gatekeeper 提示注释
- [x] T1.3 验证 electron-builder --mac 不再报 buildResources/图标缺失

### Phase 2：pack.mjs
- [x] T2.1 `scripts/packaging/pack.mjs`：--target=mac|win；fetch-native → electron-vite build → electron-builder；产物检查（dmg/exe 存在、koffi 解包、asar 不含 native、打印体积）；--help
- [x] T2.2 package.json 新增 pack:mac / pack:win

### Phase 3：mac 出包 + 冒烟
- [x] T3.1 `pnpm pack:mac` 产出 MiniPlayer-<ver>-universal.dmg
- [x] T3.2 挂载 dmg → 启动不崩（FFI 从 resourcesPath/native 加载、koffi 可加载）；播放音频+视频冒烟（需用户配合）

### Phase 4：win nsis
- [x] T4.1 `pnpm pack:win` mac 主机交叉构建 nsis x64；真机验证交用户（无环境则风险登记）

### Phase 5：文档
- [x] T5.1 README 打包章节：产物名、未签名安全提示、正式图标替换说明

## 偏离记录

| 日期 | 状态 | 描述 | 决策 |
|---|---|---|---|
| 2026-12-30 | accepted-as-is | 不新建 `feature/0-app-player-electron-packaging` 分支，沿用 `feature/v2.0.2` | 用户拍板（既有惯例） |
| 2026-12-30 | plan-updated | electron-builder 26.18 schema 校验：①`gatekeeperAssess` 已被 26 移除（删）；②`artifactName` 不属于 `mac.dmg`（DmgOptions）子块——默认产物名 `${productName}-${version}-${arch}.dmg` 本就等于 README 约定，删显式块 | 按实测修正 yml |
| 2026-12-30 | plan-updated | universal 合并报 `not covered by the x64ArchFiles rule`：koffi 的 npm 包同携 darwin_arm64/darwin_x64 两份原生文件，需在 mac 块声明 `x64ArchFiles`；且 @electron/universal 用相对 .app 根的完整路径 + minimatch（带斜杠模式不吃 matchBase），glob 必须写 `**/koffi.node` | 已落地并出包验证 |
| 2026-12-30 | plan-updated | T0.1 实测结论：smartUnpack 默认自动解包 koffi 全部 18 平台目录，无需显式 asarUnpack（yml 留注释说明）；`resources/native` 走 extraResources 本就不进 asar | FR-2 以"验证布局正确"达成，未新增 asarUnpack 规则 |
| 2026-12-30 | accepted-as-is | win 侧 fetch-native 在 darwin 主机只认主机平台（拷 dylib），pack.mjs 为 win 目标改为直接 staging `common_abi/build/yc-win-x64/yc_common.dll`（可 YC_COMMON_WIN_DIR 覆盖） | 已实施 |
| 2026-12-30 | pending-decision | spec 验收第 4 条"播放本地音频+视频"自动化已验证启动/FFI/kv/日志（main.log + yc_kv.log），实际播放点验需人工，dmg 保持挂载待用户操作 | 等用户点验后勾选 |

## 阻塞记录

（无）

## 完成定义（DoD）

- buildResources 就位、electron-builder 无资源缺失报错；pack.mjs 全链路（含缺失前置报错）演练通过；真实产出 dmg 且挂载启动验证 FFI/koffi 加载成功；win 交叉构建产出 exe 或登记风险；README 打包章节更新；spec 验收全勾 + 修订记录回流。

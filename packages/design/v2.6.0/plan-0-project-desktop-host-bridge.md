# Plan — project 桌面壳宿主能力桥 box_host_call（文件保存）

> **Story ID**: `0`（占位；关联 spec：`spec-0-project-desktop-host-bridge.md`，Status: draft）
> **Plan Status**: draft（待 spec 评审通过后实施）
> **Author**: AI（codebuddy，基于 spec 与 2026-12-30 Tauri 壳定向代码侦察整理）
> **Created**: 2026-12-30
> **涉及仓库**: `src/YCBookBlog`（包 `packages/project/`，Rust 壳 + box-bridge + 前端调用点）
> **Branch**: `feature/0-project-desktop-host-bridge`
> 📁 本 plan 存放于 `src/YCBookBlog/packages/design/v2.6.0/`（项目特殊路径约定，`plan-` 前缀）。

## 设计概述

Rust 侧从零壳补一个通用命令入口 + 文件保存 action；前端在 box-bridge 加统一 `saveBlob` 封装，并把**4 个核心下载 helper** 改走该封装（绝大多数调用点自动受益）；最后修正 README 的矛盾表述。Rust 工具链本机已就绪（rustc 1.100.1 ≥ 要求的 1.92，`target/debug` 有历史成功编译产物），`desktop:dev` 可直接真机验证。

### 侦察核实的关键事实

- 壳工程实际路径：`frontend/apps/web/src-tauri/`。`lib.rs` 16 行零 command 零 `invoke_handler`；依赖仅 `tauri 2.13.1 + tauri-plugin-log 2.10.2 + serde/serde_json/log`；`capabilities/default.json` 仅 `core:default`；`tauri.conf.json` 窗口默认 label `main`，`frontendDist=../dist`，devUrl 端口 5180。
- `box_host_call` 全仓**代码零实现**（仅 README L32/L77/L289/L326 与 design 文档提及）；前端**零处** `@tauri-apps/api` import（依赖 2.13.0 已装未用）。
- **spec 假设修正**：全前端**不存在任何 `showSaveFilePicker` 调用**（仅 README L454 提及"为何要壳桥"的动机）；现存全部保存/下载都是 `URL.createObjectURL + <a download>`，且**收敛于 4 个核心 helper**：
  - `media/core/download.ts:5-12` `downloadBlob(blob, filename)`
  - `media/core/zip.ts:43-51` `downloadZip(data, filename)`
  - `image-studio/tabs/common.ts:68-79` `downloadCanvas`、L81-92 `downloadBytes`
  - 散点（不经 helper，直写 `<a download>`）：`ToolResult.vue:54-61`、`SettingsView.vue:57-65`、`JsonLab.vue:189-199`、`ApiClient.vue:263-271`、`qr-studio/export.ts:97-117`。
- 前端平台探测已就绪：`apps/web/src/platform.ts:4-13`（`__TAURI_INTERNALS__`→desktop），但目前只用于能力徽标，未用于任何调用分流。
- 现有宿主桥：`frontend/packages/box-bridge/src/host-bridge.ts`（420 行，仅 3 个 `net.*` fetch 能力，未知能力抛 `NO_CAPABILITY`）；`host/registry.ts:22-27` 单例恒为 Web 实现。
- README 矛盾点：L431"尚未创建" vs L288-289/L326-327"已就位"；L454-455 引用的 `plan/03` 路径不存在（`packages/project/plan/` 目录确认不存在）。

## 改动范围

```
# 修改（Rust 壳）
frontend/apps/web/src-tauri/Cargo.toml            # + tauri-plugin-dialog、tauri-plugin-fs（版本对齐 tauri 2.13.x）
frontend/apps/web/src-tauri/src/lib.rs            # + invoke_handler + #[tauri::command] box_host_call
frontend/apps/web/src-tauri/capabilities/default.json  # + dialog/fs 最小权限

# 修改（前端桥）
frontend/packages/box-bridge/src/save-file.ts     # 新增 saveBlob(suggestedName, mime, blob)
frontend/packages/box-bridge/src/index.ts         # 导出

# 修改（核心 helper 改造，散点自动受益）
frontend/apps/web/src/media/core/download.ts      # downloadBlob 内部改走 saveBlob
frontend/apps/web/src/media/core/zip.ts           # downloadZip 内部改走 saveBlob
frontend/apps/web/src/workspaces/image-studio/tabs/common.ts  # downloadCanvas/downloadBytes 改走 saveBlob

# 视 Phase 0 实测结果决定（散点接入清单）
frontend/apps/web/src/components/ToolResult.vue、views/SettingsView.vue、workspaces/JsonLab.vue、workspaces/ApiClient.vue、workspaces/qr-studio/export.ts

# 文档
packages/project/README.md   # L431 矛盾清理、L454-455 plan/03 死链改指本 spec、L77 "B 批待办"更新状态
```

## 实施步骤

### Phase 0：技术验证（半天）
1. `cargo add tauri-plugin-dialog tauri-plugin-fs`（锁与 tauri 2.13.1 兼容版本），跑通 `npm run desktop:dev` 确认壳可启动。
2. **二进制传输方式验证**：写最小 spike 对比 ①JSON+base64（serde 直收）②Tauri 2 的 raw IPC payload（`tauri::ipc::Request`/`Response`）两种方式传输 ~10MB Blob 的耗时与内存；择优定案（倾向：≤某阈值走 base64，超过则 raw payload；阈值实测定，登记进实现注释）。
3. **WKWebView `<a download>` 支持度实测**：在桌面壳里点一次现有 `downloadBlob`，确认是否已被 Tauri 拦截/可用。结果直接决定散点清单去留（见 D3）。
4. 确认插件权限标识符（`dialog:allow-save`、`fs` 写权限 scope 的准确写法，以安装版本的官方文档为准）。

### Phase 1：Rust 端实现（1 天）
5. `lib.rs`：`#[tauri::command] async fn box_host_call(app, request: BoxHostCallRequest) -> Result<BoxHostCallResponse, String>`；`BoxHostCallRequest { action: String, payload: serde_json::Value }`；本轮仅实现 `action == "file.save"`，未知 action 返回结构化错误（为 clipboard.write 等预留）。
6. `file.save` 实现：`tauri_plugin_dialog::DialogExt` 弹原生保存对话框（`suggestedName`/过滤扩展名取自 payload）→ 用户取消返回 `ok:false + error:"cancelled"`（前端识别为静默）→ 选定路径后用 `std::fs::write` 或 fs 插件写入解码后的字节 → 返回 `ok:true`。
7. `capabilities/default.json`：追加 dialog 保存权限 + 对**用户选定路径**的 fs 写 scope（最小化，禁止任意路径）。
8. Rust 单测：payload 解析、未知 action、取消语义（dialog 部分以集成验证为主，单元测纯逻辑）。

### Phase 2：前端封装与核心 helper 接入（1 天）
9. `box-bridge/src/save-file.ts`：`saveBlob(suggestedName, mime, blob)`——`platform === 'desktop'` → `invoke('box_host_call', { request: { action:'file.save', payload:{...} } })`（`@tauri-apps/api/core` 首次启用 import）；否则走现有 `URL.createObjectURL + <a download>` 逻辑（原样搬移 downloadBlob 实现作为 web 分支）；用户取消不抛错、返回状态供调用方可选处理。
10. 三个文件的 4 个 helper 内部改调 `saveBlob`（对外签名不变，12+ 上层调用点零改动）。注意 `qr-studio/export.ts:97` 是从 `media/core/download` re-export `downloadBlob`，自动受益。
11. box-bridge 单测：saveBlob 分流逻辑（mock platform 与 invoke）。

### Phase 3：散点接入与 README（半天-1 天，视 Phase 0 步骤 3 结论）
12. 若实测 `<a download>` 在 WKWebView 下不可用/不可靠：把 ToolResult/SettingsView/JsonLab/ApiClient/qr-export 五处散点逐个改为调 `saveBlob`（机械替换）；若实测可用：散点保持不动，仅在 README 注明"散点保存走浏览器下载通道，核心媒体结果走壳桥"。
13. README 修正：L431 旧表述改写为与现状一致；L454-455 的 `plan/03` 死链改为指向 `packages/design/v2.6.0/spec-0-project-desktop-host-bridge.md`；L77 "B 批待办"标注 box_host_call 已落地。

### Phase 4：验证（半天）
14. 桌面壳（`npm run desktop:dev`）：媒体工坊导出 PNG → 弹原生对话框 → 保存成功、文件内容一致；再次触发并点"取消" → 无错误提示。
15. Web 回归：`vitest run` 全绿 + 浏览器手测下载行为不变。
16. 大文件冒烟：视频工坊导出较大文件保存，观察卡顿/内存（对应 spec 非功能 [TBD] 阈值，实测后回填注释）。

## 依赖关系

- 无前置 spec 依赖；与 `plan-0-project-media-studio-enhancement.md` 无文件冲突（其新增 Tab 的下载自动经 ResultList → downloadBlob 受益）。

## 风险与应对

| 风险 | 应对 |
|---|---|
| WKWebView 对 `<a download>` 的实际行为未知（决定散点方案） | Phase 0 步骤 3 前置实测，两套方案均已备好 |
| 大文件 base64 传输内存翻倍 | Phase 0 步骤 2 的 spike 定阈值；超限走 raw IPC 或"写临时文件再由壳移动"备选 |
| capabilities 权限配错导致运行时 deny | 以安装版本官方权限标识符为准（Phase 0 步骤 4），配置后 `desktop:dev` 立即验证 |
| fs 插件 scope 配置过宽 | 仅允许 `dialog` 返回的用户选定路径写入（Tauri 支持把 dialog 结果动态加入 fs scope），评审时人工核对 |

## 关键技术决策

- **D1**：命令形态采用 spec 建议的统一入口 `box_host_call(action, payload)`，命名风格对齐现有 HostBridge 的 `域.动作`（本轮 `file.save`），后续 `clipboard.write` 等同风格扩展。
- **D2**：保存能力收敛在 **4 个核心 helper** 层接入，而非逐调用点改造——改动面最小、散点自动受益；散点是否接入完全由 Phase 0 实测决定。
- **D3**：Web 分支行为 = 现有 `downloadBlob` 实现原样搬移，Web 端可观察行为零变化（spec 兼容性红线）。
- **D4**：文件写入路径必须来自 dialog 用户选择（spec 安全要求），不用 fs 插件开放目录列表方案。

## 待确认项

- [x] Phase 0 三项实测结论回填：传输方式定案 JSON + base64（**大文件阈值备注待用户桌面壳冒烟后回填**）；权限标识符无需（capabilities 零新增，见偏离 D2）；WKWebView `<a download>` 行为实测**待用户 GUI**（散点按默认不动）。
- [x] 散点 5 处：本轮不接入（默认分支），README 已注明壳桥现状；后续若 WKWebView 实测有问题再单独立项。
- [x] spec 回流：spec 修订记录 2026-12-31 行已登记（含 FR-2 背景修正、D2/D3/D4 偏离与实施结论）。

## 预估复杂度

中等。约 3-3.5 个工作日；Rust 侧薄（一个 command + 两个插件接入），工作量主要在 Phase 0 验证与前端回归覆盖。

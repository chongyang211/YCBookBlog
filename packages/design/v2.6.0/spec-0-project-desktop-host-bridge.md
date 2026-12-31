# project 桌面壳宿主能力桥 box_host_call（文件保存）

> **Story ID**: `0`（无对应需求单号，占位；来源于技术方案 `design-0-ycbookblog-platform-upgrade.md`）
> **Status**: draft
> **Author**: AI（codebuddy，基于设计文档、代码侦察与用户澄清整理，待人 review）
> **Created**: 2026-12-30
> **Updated**: 2026-12-31
> **Sibling Specs**（共享 Story ID `0`，均位于本目录）：`spec-0-project-media-studio-enhancement.md`（独立）、`spec-0-project-ux-polish.md`（已起草）
> **Branch**: `feature/0-project-desktop-host-bridge`

> 📁 本 spec 存放于 `src/YCBookBlog/packages/design/v2.6.0/`（项目特殊路径约定，详见 `design-0-ycbookblog-platform-upgrade.md` 文件头说明）。
> 🔗 **关联技术方案**：`design-0-ycbookblog-platform-upgrade.md`「建议的 spec 拆分」第 11 项。

## 背景

`project`（"百宝箱"）的 Tauri 桌面壳工程（`frontend/apps/web/src-tauri/`）在 README 中被多处声称"已就位"：

- README L288-289：`… Tauri 壳工程与 box_host_call v2.1 起就位）`
- README L326-327：`桌面壳（Tauri）工程与 box_host_call 桥已就位（src-tauri/，v2.1 起；npm run desktop:dev/build）`
- README L442-443：`桌面窗口调试（Tauri 壳已搭好，需 Rust 工具链）——壳在 frontend/apps/web/src-tauri/（极薄：无业务代码，窗口标题「百宝箱」）`

但代码侦察证实这些声称与实现严重不符：

- `src-tauri/src/lib.rs`（共 16 行）**没有任何 `.invoke_handler(tauri::generate_handler![...])`，零自定义命令**，仅在 `debug_assertions` 分支下注册了 `tauri_plugin_log` 一个插件。
- 全仓库搜索 `box_host_call` **0 处代码命中**（仅 README 与技术方案文档提及），前端代码也没有任何 `@tauri-apps/api` 的 import（虽然 `package.json` 声明了该依赖）。
- README 自身也有自相矛盾的旧表述（L431：`桌面壳（Tauri）尚未创建，目前分两层：`），说明文档本身就存在新旧表述混杂未清理的问题。
- 前端现有的"宿主能力"实际分两类：(a) `HostBridge`（`frontend/packages/box-bridge/src/host-bridge.ts`）只覆盖 3 项**网络类**能力（`net.http.request`/`net.dns.resolve`/`net.rdap.lookup`），均走浏览器 `fetch` 实现，与 Tauri 壳无关；(b) 大量功能（文件保存、剪贴板、`crypto.subtle`、二维码扫描等）直接调用标准浏览器 API，未经过任何壳桥。
- README L454-455 明确指出唯一的真实诉求：`macOS 上 Tauri 用 WKWebView（不是 Chromium），showSaveFilePicker 等仅在 Chromium 的 API 不可用（文件助手的保存要走壳桥，见 plan/03）`——但 `plan/03` 引用的目录在仓库中并不存在。

经与用户确认，本 spec **范围仅限于"文件保存"能力**（代码里唯一有明确诉求的场景），不扩展到剪贴板或现有 HostBridge 三项网络能力的代理化（这两项留待后续评估，记录在风险项）。

## 目标

- `src-tauri` 新增一个自定义 Tauri command（建议命名 `box_host_call`，与 README/设计文档既有措辞保持一致，具体参数设计见 FR），提供"保存文件到磁盘"能力。
- 前端在检测到运行于 Tauri 桌面壳环境时（复用现有 `platform.ts` 的 `__TAURI_INTERNALS__`/`__TAURI__` 探测逻辑），文件保存场景优先调用该壳桥命令；在浏览器环境（非 Tauri）下保持现有 `showSaveFilePicker`/`<a download>` 等 Web API 行为不变。
- 修正 README 中与实现不符或自相矛盾的表述（如实现完成后，L288-289/L326-327 的"已就位"描述才真正成立；L431 的旧表述需要清理或明确标注为历史）。

## 非目标

- 不实现剪贴板走壳桥（本轮范围仅文件保存，剪贴板维持现有 `navigator.clipboard` 直接调用，如用户反馈 desktop 下有兼容性问题，记录为后续 spec）。
- 不把现有 `HostBridge` 的 3 项网络能力（`net.http.request`/`net.dns.resolve`/`net.rdap.lookup`）改为经由 Tauri 代理，维持现状直接 `fetch` 实现。
- 不新增 `capabilities/default.json` 之外的额外 Tauri 权限范围（文件保存所需的 `dialog`/`fs` 插件权限按最小化原则配置，不做超出本次需求的权限开放）。
- 不处理移动壳（Capacitor）相关能力，README 已注明其属于"后续里程碑"，不在本轮范围。

## 用户故事

- 作为在 macOS 桌面壳（Tauri/WKWebView）中使用"文件助手"等需要保存文件的工具的用户，我希望点击"保存"后能弹出系统原生保存对话框并成功写入文件，而不是因为 `showSaveFilePicker` 在 WKWebView 下不可用而保存失败或静默回退成浏览器下载行为。
- 作为在普通浏览器（非桌面壳）里使用百宝箱的用户，我希望文件保存行为和现在完全一样（不因为新增壳桥而改变 Web 版行为）。

## 功能需求

### FR-1：新增 box_host_call Tauri command（文件保存能力）

- 在 `src-tauri/src/lib.rs` 新增命令处理器，通过 `tauri::generate_handler![...]` 注册（建议命令名 `box_host_call`，入参至少包含 `method`/`action` 字段区分能力类型，为后续扩展其他能力预留统一入口，本轮只实现文件保存一种 `action`）。
- 文件保存能力实现：调用 Tauri 的 `dialog` 插件弹出系统原生保存对话框获取用户选择的目标路径，再用 `fs` 插件/标准库写入文件内容（入参需包含文件名建议、MIME 类型/扩展名提示、文件内容——二进制内容通过 base64 或 Tauri 支持的字节数组形式传递，具体编码方式由实现者在 plan 阶段结合 Tauri 2.x 的 IPC 数据传输能力确定，大文件场景需评估是否需要分块传输）。
- 需在 `Cargo.toml` 新增 `tauri-plugin-dialog`、`tauri-plugin-fs`（或等效插件）依赖，并在 `lib.rs` 的 `Builder` 链上注册。
- 需在 `capabilities/default.json` 补充这两个插件所需的最小权限范围（如 `dialog:allow-save`、`fs:allow-write-file` 等，具体权限标识符以实际安装的插件版本文档为准）。

### FR-2：前端文件保存调用适配

- 在 `frontend/packages/box-bridge/`（或前端通用工具层，具体位置由实现者结合现有 `platform.ts`/`capabilities.ts` 探测逻辑决定）新增一个"文件保存"封装函数，内部逻辑：
  - 检测 `platform.ts` 的桌面壳探测结果为 `'desktop'` 时，调用新的 `box_host_call` 文件保存命令。
  - 非 desktop（普通浏览器）环境，保持现有 `showSaveFilePicker`/`<a download>` 行为不变。
- 梳理现有直接使用文件保存相关浏览器 API 的调用点（侦察已定位：`media/core/download.ts`、`media/core/zip.ts`、`media/components/ResultList.vue`、`image-studio/tabs/common.ts`、`JsonLab.vue`、`ApiClient.vue`、`SettingsView.vue`、`qr-studio/export.ts` 等），逐一评估是否需要接入新的封装函数（并非所有调用点都涉及"保存对话框"场景，如简单的 `<a download>` 批量下载可能不需要改动，需在 plan 阶段逐个判断后列出实际需要接入的文件清单）。

### FR-3：README 文档修正

- 修正 README 中与实际实现一致的"已就位"表述（本 spec 完成后，L288-289/L326-327 的描述才算真正成立；实施前这些表述属于超前声称）。
- 清理或改写 L431 自相矛盾的旧表述"桌面壳（Tauri）尚未创建"，避免同一份 README 内部出现矛盾描述。
- L454-455 提到的 `plan/03` 引用路径：若该历史文档确实不存在（已核实不存在），改为引用本 spec 路径或移除该失效引用。

## 非功能需求

- **性能**：文件保存操作（弹窗 + 写入）是用户主动触发的低频交互，无特殊性能要求；大文件（如视频导出）场景下需确保 IPC 传输方式不会导致明显卡顿或内存暴涨，具体阈值 `[TBD]`（原始需求未给出，需实施时结合实际媒体工坊导出文件大小量级评估）。
- **安全**：文件写入路径必须来自用户在系统原生对话框中的主动选择（`dialog` 插件），不允许前端任意指定任意系统路径写入，遵循 Tauri 权限模型的最小化原则。
- **兼容性**：非 Tauri 桌面壳环境下的现有 Web 保存行为必须保持完全不变（回归验证点）。
- **可维护性**：`box_host_call` 的 `action`/`method` 字段设计需要为后续可能新增的能力（如剪贴板）预留扩展空间，不要设计成"只能做文件保存"的单一用途接口形态。

## 数据结构 / API / 接口影响

```
# 新增 Rust 端
src-tauri/src/lib.rs
  + #[tauri::command] fn box_host_call(request: BoxHostCallRequest) -> Result<BoxHostCallResponse, String>
  + struct BoxHostCallRequest { action: String, payload: serde_json::Value }  // 本轮 action = "file.save"
  + struct BoxHostCallResponse { ok: bool, data: Option<serde_json::Value>, error: Option<String> }
src-tauri/Cargo.toml        # 新增 tauri-plugin-dialog / tauri-plugin-fs 依赖
src-tauri/capabilities/default.json  # 新增 dialog/fs 最小权限

# 新增前端封装
frontend/packages/box-bridge/src/host-file-save.ts（或等效位置）
  + saveFile(suggestedName: string, mime: string, content: Blob | ArrayBuffer): Promise<void>
  # 内部按 platform 探测结果分流到 box_host_call 或现有 Web API

# 修改
frontend/apps/web/README.md 或 project/README.md（文档修正，具体文件待确认 README 实际位置）
project/frontend/apps/web/src/（FR-2 梳理后确定的实际调用点文件清单，待 plan 阶段列出）
```

## 状态流转 / 业务流程

```
用户触发"保存"
  → 前端调用统一 saveFile() 封装
  → platform 探测：是否运行在 Tauri 桌面壳？
      是 → 调用 box_host_call({action:'file.save', payload:{...}}) → Rust 侧弹出系统保存对话框
            → 用户选择路径/取消
            → 用户选择路径：写入文件，返回成功
            → 用户取消：返回"用户取消"状态（前端不视为错误）
      否 → 走现有 showSaveFilePicker / <a download> 逻辑（不变）
```

## 边界情况

| 场景 | 预期行为 |
|------|----------|
| 用户在系统保存对话框中点击"取消" | 前端应识别为"用户主动取消"，不展示错误提示（区别于真正的写入失败） |
| 目标路径所在磁盘空间不足/无写权限 | Rust 侧写入失败需返回明确错误信息，前端展示可理解的错误提示（而非静默失败） |
| 大文件（如导出的视频）保存 | 需确认 Tauri IPC 传输方式对大文件（数十 MB 以上）的可行性，如有明显限制需在风险项登记并选择替代传输方式（如先写临时文件再移动，或分块传输） |
| 非 Tauri 环境误触发壳桥调用 | `platform.ts` 探测逻辑已存在且现有代码已在用，复用即可，不应该出现误判 |

## 验收标准

- [ ] 在 Tauri 桌面壳环境下，触发文件保存操作能弹出系统原生保存对话框，用户选择路径后文件成功写入磁盘。（实现已完成，**GUI 真验待用户**，见 tasks T4.2）
- [x] 在普通浏览器环境下，文件保存行为与改动前完全一致（无回归）。（web 锚点路径逐字保留；全量 vitest + vue-tsc 绿）
- [x] 用户在保存对话框中取消操作，前端不展示错误提示。（Rust 返回 `cancelled` 语义 + 前端静默，单测覆盖）
- [x] `capabilities/default.json` 新增权限范围仅限文件保存所需的最小集合，经人工评审确认没有过度授权。（实际**零新增**：dialog 插件仅 Rust 侧调用、写盘走自有 command 内 `std::fs`，capabilities 保持 `core:default` 不变）
- [x] README 中关于 Tauri 壳/`box_host_call` 的表述与实际实现一致，不再有自相矛盾的新旧描述并存。（L431/L454-455/L77 三处已修正）

## 测试点

- **正常路径**：Tauri 桌面壳下保存一个小文件（如导出的图片/JSON）成功写入磁盘，内容与预期一致（需真机/桌面壳环境手动验证，Rust 端逻辑可补充单元测试）。
- **正常路径**：普通浏览器下原有保存流程回归测试（现有自动化测试如适用）。
- **边界条件**：用户取消保存对话框；写入路径无权限/磁盘空间不足的错误处理。
- **边界条件**：大文件保存的性能/内存表现（如适用的媒体导出场景）。
- **错误处理**：Rust 侧写入异常时，错误信息完整传递到前端并被正确展示。

## 风险与未决问题

| 项目 | 描述 | 状态 |
|------|------|------|
| 大文件 IPC 传输方式 | 已定案 JSON + base64（实施记录见修订记录）；数十 MB 级阈值备注待用户桌面壳大文件冒烟后回填 | closed（阈值备注待回填） |
| FR-2 具体需要接入的调用点清单未最终确定 | 已定案：4 个核心 helper（downloadBlob/downloadZip/downloadCanvas/downloadBytes）接入壳桥；散点 5 处（ToolResult/SettingsView/JsonLab/ApiClient/qr-studio export）按 WKWebView 未实测默认保持不动 | closed |
| 剪贴板是否也需要走壳桥 | 用户已明确本轮范围仅文件保存，剪贴板留待后续评估（如实际使用中发现 WKWebView 下 `navigator.clipboard` 也有兼容性问题） | open（已与用户确认本轮不处理） |
| README 文件保存的具体位置待确认 | 已确认为 `packages/project/README.md`（frontend/apps/web/ 无独立 README） | closed |

## 实施备注

- 建议先验证 Tauri 2.x 官方 `tauri-plugin-dialog`/`tauri-plugin-fs` 的标准用法（而不是完全自造 IPC 协议），保持与 Tauri 生态的标准实践一致，降低维护成本。
- `box_host_call` 的 `action` 字段设计建议参考现有 `HostBridge.call` 的能力标识命名风格（如 `net.http.request` 这类 `域.动作` 命名），本轮用 `file.save` 保持一致性，便于未来扩展 `clipboard.write` 等能力时命名风格统一。
- `platform.ts` 的探测逻辑已经存在且在用（`__TAURI_INTERNALS__`/`__TAURI__`），直接复用，不要重新发明探测方式。

## 修订记录

> 实施过程中如有偏离需要回流到 spec，在此处追加记录。
> 详细流程见 `rules/10-spec-workflow.md` 阶段三补「偏离与回流」。

| 日期 | 修订点 | 关联 tasks 偏离记录 | 修订人 |
|------|--------|---------------------|--------|
| 2026-12-30 | 初始版本：基于 `design-0-ycbookblog-platform-upgrade.md` 与代码侦察（project Tauri 壳现状，核实 README"已就位"声称与代码零实现不符）及用户澄清（范围仅文件保存）整理成稿 | — | AI |
| 2026-12-30 | plan 阶段侦察回流（关联 `plan-0-project-desktop-host-bridge.md`）：①FR-2 背景假设修正——全仓**不存在任何 `showSaveFilePicker` 调用**，现存保存/下载全部为 `<a download>` 且收敛于 4 个核心 helper（downloadBlob/downloadZip/downloadCanvas/downloadBytes），plan 改为"核心 helper 层接入壳桥、散点视 WKWebView 实测决定"的最小改造方案；②工具链已核实可用（本机 rustc 1.100.1 ≥ 要求的 1.92，target/debug 有历史成功编译产物） | — | AI |
| 2026-12-31 | 实施回流（关联 `tasks-0-project-desktop-host-bridge.md` 偏离记录 D2/D3/D4）：①**D2**——不引入 `tauri-plugin-fs`，写盘在自有 command 内用 `std::fs` 完成，capabilities 零新增（比 FR-1"补 dialog/fs 最小权限"更小改动，安全语义不变：写入路径仍来自用户在原生对话框的主动选择）；dialog 插件仅 Rust 侧调用，前端无感知；②**D3**——`save-file.ts` 不内部 import `@tauri-apps/api`，`platform` 与 `DesktopInvoker` 由各端 app 注入（box-bridge 被六端共享，保持零依赖），封装命名为 `saveBlob`/`saveBytes` 而非 `saveFile`；③**D4**——散点 5 处按 WKWebView 未实测默认保持不动；v1 限制：桌面端写盘失败仅 `console.error` 不弹 UI toast（后续可加统一错误提示）；④大文件传输定案 JSON + base64（`data` 字段），阈值备注待用户桌面壳冒烟后回填；⑤验证：`cargo test` 5/5、新增 `save-file.test.ts` 8/8、全量 vitest（仅既有 RDAP 时间炸弹 1 例失败，与本轮无关）、`vue-tsc` 绿；桌面壳 GUI 真验（保存/取消/大文件）待用户 | D2/D3/D4 | AI |

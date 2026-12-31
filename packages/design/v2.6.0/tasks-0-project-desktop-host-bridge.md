# Tasks — project 桌面壳宿主能力桥 box_host_call（文件保存）

> **Story ID**: `0`（占位）
> **关联**：`spec-0-project-desktop-host-bridge.md` + `plan-0-project-desktop-host-bridge.md`
> **Branch**：沿用 `feature/v2.0.2`（用户拍板不单开分支）
> **Created**: 2026-12-31

## 进度概览

| Phase | 内容 | 状态 |
|---|---|---|
| 0 | 技术验证（依赖/传输方式/WKWebView download/权限标识） | 完成（T0.3 待用户 GUI） |
| 1 | Rust 端 box_host_call + file.save + capabilities + 单测 | 完成 |
| 2 | 前端 saveBlob 封装 + 4 个核心 helper 接入 + 单测 | 完成 |
| 3 | 散点决策 + README 修正 | 完成（散点按默认不动） |
| 4 | 验证（cargo/web 回归；桌面壳点验待用户） | T4.1 完成；T4.2 待用户；T4.3 完成 |

## 任务清单

### Phase 0：技术验证
- [x] T0.1 `cargo add tauri-plugin-dialog`（tauri-plugin-fs 未引入，见偏离记录 D2）+ `cargo check` 过
- [x] T0.2 二进制传输方式定案：JSON + base64（无自动化 spike 条件，阈值备注留待用户大文件冒烟后回填）
- [ ] T0.3 WKWebView `<a download>` 行为实测（**待用户 GUI**；散点按默认"保持不动"处置）
- [x] T0.4 权限标识确认：写盘走自有 command 内 `std::fs`，capabilities 无需新增权限（见偏离记录 D1）

### Phase 1：Rust 端
- [x] T1.1 `lib.rs`：`box_host_call(app, request)` 统一入口，未知 action 结构化错误（`ok:false + error:"unknown action: X"`）
- [x] T1.2 `file.save`：dialog 原生保存框（`blocking_save_file`，async command 跑在 tokio 池不阻塞主线程）+ `std::fs::write`；取消返回 `ok:false + data.cancelled:true + error:"cancelled"`
- [x] T1.3 capabilities：零新增（D1，dialog 插件仅 Rust 侧调用）
- [x] T1.4 Rust 单测 5 例（payload 解析×3 / 未知 action 形态 / 取消形态）+ `cargo test` 5/5 绿

### Phase 2：前端封装
- [x] T2.1 `box-bridge/src/save-file.ts`：`saveBlob(platform, suggestedName, mime, blob, invoke?)` + `saveBytes` 便捷版（偏离记录 D3：依赖注入而非内部 import）
- [x] T2.2 `index.ts` 导出；`download.ts`/`zip.ts`/`image-studio common.ts` 4 helper 改调 saveBlob/saveBytes（签名不变，fire-and-forget，错误 console.error）；`platform.ts` 增 `desktopInvoke` 懒加载注入
- [x] T2.3 单测 `tests/unit/save-file.test.ts` 8 例（web 锚点/宿主成功·取消·失败/payload 形态/空 mime 省略/saveBytes 封装/invoke 拒绝）

### Phase 3：散点与文档
- [x] T3.1 散点 5 处（ToolResult.vue / SettingsView.vue / JsonLab.vue / ApiClient.vue / qr-studio/export.ts）保持不动（T0.3 未实测，默认口径），README 已注明壳桥现状
- [x] T3.2 README 修正：L431「尚未创建」矛盾、L454-455 `plan/03` 死链 → 指向 `packages/design/v2.6.0/plan-0-project-desktop-host-bridge.md`、L77 B 批状态（box_host_call 已实施，其余另行立项）

### Phase 4：验证
- [x] T4.1 `cargo test` 5/5 绿（含 dialog 插件链全量编译）+ 全量 `vitest run` + `vue-tsc --noEmit` 绿
- [ ] T4.2 桌面壳真验：保存成功/取消静默/大文件冒烟（**待用户 GUI 配合**；大文件阈值备注随之回填）
- [x] T4.3 spec 验收勾选 + 修订记录回流 + 变更摘要

## 偏离记录

| 日期 | 状态 | 描述 | 决策 |
|---|---|---|---|
| 2026-12-31 | accepted-as-is | D1：不新建 `feature/0-project-desktop-host-bridge` 分支，沿用 `feature/v2.0.2` | 用户拍板（既有惯例） |
| 2026-12-31 | accepted-as-is | D2：不引入 tauri-plugin-fs，写盘在自有 command 内用 `std::fs`（capabilities 零新增，比 plan 更小改动）；dialog 插件仅 Rust 侧调用 | AI 决策（最小改动），spec 修订记录已登记 |
| 2026-12-31 | accepted-as-is | D3：`save-file.ts` 不内部 import `@tauri-apps/api`，platform 与 DesktopInvoker 由调用方注入（box-bridge 被六端共享，保持零依赖） | AI 决策，spec 修订记录已登记 |
| 2026-12-31 | accepted-as-is | D4：散点 5 处暂不改（T0.3 无 GUI 无法实测）；桌面端写盘失败仅 console.error 不弹 UI（v1 限制，登记 spec） | AI 决策，spec 修订记录已登记 |

## 阻塞记录

| 日期 | 描述 | 状态 |
|---|---|---|
| 2026-12-31 | T0.3 WKWebView `<a download>` 实测与 T4.2 桌面壳保存/取消/大文件点验需 GUI 交互 | 待用户 |

## 完成定义（DoD）

- Rust command + capabilities 最小权限 + cargo test 绿；前端 saveBlob 分流 + 4 helper 接入 + 单测绿；Web 行为零变化。
- README 三处修正；散点按实测结论处置（默认不动）。
- 桌面壳保存/取消/大文件点验待用户；spec 验收勾选 + 修订记录回流 + 变更摘要输出。

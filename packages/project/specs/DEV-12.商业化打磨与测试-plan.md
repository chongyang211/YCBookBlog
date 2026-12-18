# DEV-12-A 实施计划（商业化打磨与测试 · Web 批）

> 状态：`done`（A 批 2026-12-18 完成；B 批 e2e/桌面兼容待 Playwright 与桌面壳就绪另行立项）｜日期：2026-12-18｜依据：`specs/DEV-12.商业化打磨与测试.md`（approved，§8 七项按建议口径拍板；A 批范围见 spec §1）
> 约束：不触碰核心（无 C++/wasm 改动，不改 C ABI）；不引入新外部依赖（Playwright 不做）；不 commit/push。

## 1. 设计概述

- **设置页**：`/settings` 路由 + `SettingsView.vue` 三分区（外观/数据/关于）；`settings/data-keys.ts` 集中登记 7 个 `tb.*` key 与全量导出（version 1 整包）/导入（按 key 整体覆盖）/清除（二次确认）；AppShell 桌面左栏与移动 Tab 增入口。
- **a11y**：box-ui `Input/Textarea/Select` 外部 aria 属性直达内部控件（拆分 attrs 转发）、`Button` 补 `aria-busy`、`JsonViewer/RawViewer` `<pre>` 包 region 语义；四个工作台原生 textarea/select 补 label；tokens 对比度一次性审计（结果写 spec 修订记录）。
- **响应式**：修 `AppShell.vue:88` 底部 Tab「搜索」开抽屉的 bug → 打开命令面板；七工作台 <768px 通查。
- **性能**：`JsonViewer` 高亮阈值 512KB 降级；`JsonTree` 预构建节点上限 20000。
- **快捷键**：`useHotkeys` 重构为注册/注销配对；`?` 打开帮助 Modal。
- **测试**：settings 单测、box-ui 组件 mount 测试、阈值/快捷键单测；全量 vitest + build 门禁。

## 2. 改动范围

仅 `packages/project/frontend/`：

| 文件 | 动作 |
|---|---|
| `apps/web/src/settings/data-keys.ts` | ★ 新增：DATA_KEYS + exportAll/importAll/clearAll/counts |
| `apps/web/src/views/SettingsView.vue` | ★ 新增：设置页三分区 |
| `apps/web/src/router.ts` | 增 `/settings` |
| `apps/web/src/components/AppShell.vue` | 设置入口（左栏+移动 Tab）+ 底部 Tab 搜索 bug |
| `apps/web/src/composables/useHotkeys.ts` | 重构注册/注销配对 |
| `apps/web/src/components/HelpHost.vue`（或并入 PaletteHost） | ★ 新增：`?` 快捷键帮助 Modal |
| `apps/web/src/workspaces/{QrStudio,SecurityLab,ApiClient,DnsLab}.vue` | 原生控件 aria-label 补齐 |
| `packages/box-ui/src/components/{Input,Textarea,Select}.vue` | attrs 透传修正 |
| `packages/box-ui/src/components/Button.vue` | aria-busy |
| `packages/box-ui/src/components/{JsonViewer,RawViewer}.vue` | region 语义 + 高亮阈值 |
| `packages/box-ui/src/components/json-tree.ts` | 预构建上限 |
| `apps/web/tests/unit/settings.test.ts` 等组件测试 | ★ 新增 |

## 3. 实施步骤

1. **T1 设置页与数据管理**：data-keys.ts → SettingsView.vue → 路由 → AppShell 入口与底部 Tab bug → settings 单测
2. **T2 a11y**：box-ui 三控件透传 → Button → JsonViewer/RawViewer → 工作台补齐 → 对比度脚本跑一轮
3. **T3 性能**：JsonViewer 阈值 → JsonTree 上限 → 阈值单测
4. **T4 快捷键**：useHotkeys 重构 → 帮助 Modal → 单测
5. **T5 验证**：全量 vitest + vue-tsc + build 门禁；冒烟清单（浏览器侧留用户）
6. **T6 文档**：README / plan/01 §9 / spec 修订记录（含对比度审计结果）/ plan done / 记忆 / 摘要

## 4. 关键实现口径

- 导出 `{version: 1, exported_at, data: {"tb.xxx": 原值}}`；导入校验 version===1，逐 key 整体覆盖写入；`tb.theme` 清除后回默认 auto（主题切换经 theme.ts，不直写）。
- 敏感警告：`tb.api.collections`/`tb.api.environments` 非空时导出前 Modal 提示。
- box-ui 控件透传：组件显式声明 `ariaLabel?: string`（或 useAttrs 拆分，plan 实施时以测试驱动定型，约束=外部 aria-* 必须落在内部控件元素上）。
- JsonViewer 阈值常量 `HIGHLIGHT_LIMIT = 512 * 1024` 导出；JsonTree `NODE_LIMIT = 20000` 导出。

## 5. 风险与应对

| 风险 | 应对 |
|---|---|
| attrs 转发改动可能影响既有用法（class/style 落点变化） | class/style 保留落根元素；仅 aria-*/data-*/title/name 等转发内部控件；mount 测试锁定 |
| 工作台样式修补引发回归 | 最小改动：只补 aria-label，不动布局；<768px 问题仅修溢出级 |
| 清除全部误删 | Modal 二次确认 + 列出 key 与条目数 |

## 6. 完成定义（DoD）

1. spec 全部 FR 落地、AC-1..7 可验证（AC-4/AC-5 浏览器侧部分留用户手测清单）
2. vitest 全绿、build 门禁全绿（入口不回涨）
3. 对比度审计结果记入 spec 修订记录
4. 文档四处同步 + 记忆 + 摘要
5. 不 commit/push

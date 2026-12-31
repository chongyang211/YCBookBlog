# Tasks — project 视觉一致性打磨（box-ui 组件复用 + 设计令牌统一）

> **Story ID**: `0`（占位）
> **关联**：`spec-0-project-ux-polish.md` + `plan-0-project-ux-polish.md`
> **Branch**：沿用 `feature/v2.0.2`（用户拍板不单开分支）
> **Created**: 2026-12-31

## 进度概览

| Phase | 内容 | 状态 |
|---|---|---|
| 1 | token 修复（30 处未定义 + 25 处兜底漂移，脚本化） | 完成（55 处 / 21 文件，复验归零） |
| 2 | UiGallery 演示页 + DEV-only 路由 | 完成 |
| 3 | 标签页迁移（内容 tab → Tabs/Segmented） | 完成（4 文件 5 处；side-tabs 判定导航类不迁） |
| 4 | 硬编码收口（ApiClient/QrStudio Top2） | 完成（精确吻合收口 + TODO 留档） |
| 5 | 回归与收尾 | 完成（435/436 + typecheck 绿） |

## 任务清单

### Phase 1：token 修复（脚本化，逐处 assert）
- [x] T1.1 未定义 token 替换：`--bg-surface`×23→`--surface`；`--primary`×3→`--accent`；`--bg-hover`×2、`--bg-secondary`×2→`--surface-2`
- [x] T1.2 兜底值漂移修正 ~25 处（`--radius-sm, 8px`→6px、`--border, #e5e7eb`→#e4e7ec、语义漂移类删兜底等）
- [x] T1.3 复验：四类未定义 token 全仓 grep 归零

### Phase 2：演示页
- [x] T2.1 新增 `src/dev/UiGallery.vue`（Tabs/Segmented 多状态 + Button/Input/Select + tokens 色板）
- [x] T2.2 `router.ts` DEV-only 路由 `/dev/ui`（仿 /dev/bench 先例）

### Phase 3：标签页迁移（内容 tab，导航类不动）
- [x] T3.1 QrStudio SECTIONS pill → Tabs
- [x] T3.2 ApiClient req-tabs → Tabs；side-tabs 布局归属判定
- [x] T3.3 JsonLab / SecurityLab Button 模拟 → Tabs
- [x] T3.4 BeforeAfterStage → Segmented
- [x] T3.5 逐文件验证：默认选中不变、面板切换正确

### Phase 4：硬编码收口（Top2，精确吻合才替换）
- [x] T4.1 QrStudio 字面量收口（gap 12/8/4 等）
- [x] T4.2 ApiClient 字面量收口
- [x] T4.3 非档位值保留 + TODO-token 留档

### Phase 5：回归
- [x] T5.1 全量 `vitest run` + `vue-tsc --noEmit` 绿
- [x] T5.2 spec 验收勾选 + 修订记录回流 + 变更摘要

## 偏离记录

| 日期 | 状态 | 描述 | 决策 |
|---|---|---|---|
| 2026-12-31 | accepted-as-is | 不新建 `feature/0-project-ux-polish` 分支，沿用 `feature/v2.0.2` | 用户拍板（既有惯例） |
| 2026-12-31 | plan-updated | Phase 0 两决策按 plan 建议落地：①4 个未定义 token 全部替换引用（--bg-surface→--surface ×23、--primary→--accent ×3、--bg-hover/--bg-secondary→--surface-2 ×4）；②内容 tab 统一 Tabs/Segmented，QrStudio（pill→下划线）与 ApiClient（文字色→强调色下划线）外观变化为一致性目标本身，待用户验收 | plan 既有建议，待评审确认 |
| 2026-12-31 | plan-updated | ApiClient `side-tabs` 实测为竖排侧栏切换器（历史/集合/环境）→ 归导航类不迁移；其激活色已随 Phase 1 统一为 --accent | 按 plan Phase 0.3 授权 |
| 2026-12-31 | plan-updated | BeforeAfterStage 迁移 Segmented 后同步修订 `media-workbench.test.ts`（原断言绑定 .mode 手搓类名 → .seg .opt），组件行为断言（模式切换/aria）全保留 | 回流 spec 修订记录 |
| 2026-12-31 | plan-updated | Tabs/Segmented 行为冒烟单测（plan 可选项）未新增——组件已有业务级断言覆盖（media-workbench 14 用例），避免重复 | 待用户确认是否补 |
| 2026-12-31 | accepted-as-is | 深浅主题人工核对无法自动化：grep 复验 + vitest + typecheck 已自动化兜底，视觉抽查待用户（tasks 阻塞记录） | 待用户 |

## 阻塞记录

| 日期 | 描述 | 状态 |
|---|---|---|
| 2026-12-31 | 深浅主题人工视觉核对（Phase 1/3/5）无法自动化，待用户浏览器抽查 | 待用户 |

## 完成定义（DoD）

- 四类未定义 token 归零 + 兜底漂移清零；标签页 6 处迁移完成且行为不变；演示页 DEV-only 可访问。
- Top2 字面量精确收口 + 遗留 TODO 留档；vitest + typecheck 全绿。
- spec 验收勾选（视觉项标注待人工）+ 修订记录回流 + 变更摘要输出。

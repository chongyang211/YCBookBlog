# Plan — project 视觉一致性打磨（box-ui 组件复用 + 设计令牌统一）

> **Story ID**: `0`（占位；关联 spec：`spec-0-project-ux-polish.md`，Status: draft）
> **Plan Status**: draft（建议在 media-studio plan 之后实施）
> **Author**: AI（codebuddy，基于 spec 与 2026-12-30 box-ui/工作区定向代码侦察整理）
> **Created**: 2026-12-30
> **涉及仓库**: `src/YCBookBlog`（包 `packages/project/`，前端 `frontend/`）
> **Branch**: `feature/0-project-ux-polish`
> 📁 本 plan 存放于 `src/YCBookBlog/packages/design/v2.6.0/`（项目特殊路径约定，`plan-` 前缀）。

## 设计概述

按"先修 token、再立标杆（演示页）、后迁组件、最后收口字面量"的顺序推进。侦察把缺口扩大并精确化了：**未定义 token 实为 4 个共 30 处**（不止 spec 发现的 `--bg-surface` 23 处），**兜底值漂移约 25 处**，**手搓标签页 7 处共 3 种写法**。全部修复点已锁定到文件+行号，token 修复可脚本化批量执行。

### 侦察核实的关键事实

- **tokens.css**（58 行，32 个变量）：无 `--bg-surface`、无 `--primary`、无 `--bg-hover`、无 `--bg-secondary`；圆角 6/10/14px、间距 4/8/12/16/24/32px、深色主题覆盖背景/文字/语义色。`--surface`（#ffffff/#171a21）与 `--surface-2`（#f1f3f6/#1f2430）已存在。
- **未定义 token 引用清单**：
  - `--bg-surface` 23 处 / 8 文件（ApiClient×7、DnsLab×4、SecurityLab×3、CodecLab×3、QrStudio×2、DomainLab×2、JsonLab×1、CategoryView×1），全部为 `background: var(--bg-surface);` **无兜底** → 声明失效渲染透明（spec 写 7 文件，实为 8）；
  - `--primary` 3 处（ApiClient:557/638/706，兜底 `var(--text)`，当前激活态下划线呈文字色而非强调色）；
  - `--bg-hover` 2 处（ApiClient:596/642，兜底黑 5% 深色下不可见）；`--bg-secondary` 2 处（QrStudio:638/656，兜底固定浅色深色下错误）。
- **兜底值漂移**（~25 处）：`--radius-sm, 8px`×8（实际 6px）、`--border, #e5e7eb`×3（实际 #e4e7ec）、`--success-text, #16a34a`×2、`--danger-text, #dc2626`×2、`--warning, #b8860b`×2、`--danger, #c0392b`×2 + `#d33`×1、`--accent, #6366f1`×1、`--surface-2, #fff`×1、语义漂移类（`--accent-fg, #fff`/`--surface, #fff` 在深色下错误）×2。
- **手搓标签页 7 处 3 种写法**：QrStudio（pill 实心 active）、ApiClient side-tabs+req-tabs（`.on` 下划线 + `--primary` 兜底）、JsonLab/SecurityLab（用 `<Button variant="primary/ghost">` 模拟 tab）、BeforeAfterStage（`.active` 实心 + 999px 圆角 + 混乱 aria）、StudioShell/WorkbenchNav（侧栏导航项）。**box-ui `Tabs.vue`/`Segmented.vue` 零使用**；两者 API 相同：`v-model:string` + `items: {value,label}[]`，无 slot、无 size 变体。
- **硬编码重灾区**：ApiClient 45 处 px、QrStudio 42 处（gap 13/13 全字面量、样式区单行多属性紧凑写法）；正面对照：DomainLab 间距/圆角已 100% 用 token。
- **基建事实**：无任何样式断言测试（拦截靠人工）；路由 `router.ts:16-19` 有 DEV-only 懒加载先例（`/dev/bench` → `src/dev/MediaBench.vue`）；box-ui 经 npm workspaces 软链 + `exports` 子路径导入；`theme.test.ts`/`a11y.test.ts` 存在可作为回归参照。

## 改动范围

```
# 修改（token 修复，可脚本化）
frontend/apps/web/src/workspaces/{ApiClient,DnsLab,SecurityLab,CodecLab,QrStudio,DomainLab,JsonLab}.vue
frontend/apps/web/src/views/CategoryView.vue                # --bg-surface→--surface 等 4 类未定义 token 替换
frontend/apps/web/src/media/components/{FileSlot,PresetBar}.vue、workbench/{PreviewStage,ResultStrip,BeforeAfterStage,MediaWorkbench,WorkbenchNav,QueuePanel}.vue
frontend/apps/web/src/workspaces/{AudioStudio,ImageStudio,VideoStudio}.vue、audio-studio/WaveformCanvas.vue、image-studio/CropOverlay.vue
                                                            # 兜底值漂移修正（~25 处）

# 修改（标签页迁移，6 处内容标签页）
workspaces/QrStudio.vue（SECTIONS pill → Tabs）
workspaces/ApiClient.vue（req-tabs → Tabs；side-tabs 实施时判断布局归属）
workspaces/JsonLab.vue、SecurityLab.vue（Button 模拟 → Tabs）
media/components/workbench/BeforeAfterStage.vue（→ Segmented）

# 修改（硬编码收口，Top2）
workspaces/ApiClient.vue、QrStudio.vue                       # 与 token 档位精确吻合的字面量替换

# 新增（演示页）
apps/web/src/dev/UiGallery.vue + router.ts DEV-only 路由 /dev/ui
```

## 实施步骤

### Phase 0：口径定版（前置决策，本 plan 已给出建议）
1. **4 个未定义 token 全部以"替换引用"方式解决，不在 tokens.css 新增变量**：
   - `--bg-surface` → `--surface`（语义吻合：面板/卡面，深浅主题均已定义）；
   - `--primary` → `--accent`（激活强调语义）；
   - `--bg-hover` / `--bg-secondary` → `--surface-2`（次级背景/悬停面）。
2. **标签页统一采用 box-ui 风格**：内容标签页（可切换面板）→ `Tabs`（下划线风）；模式分段 → `Segmented`。**导航类不迁移**（StudioShell/WorkbenchNav 侧栏项、AppShell 底部路由 tab 语义不同，保留现状）。⚠️ 迁移会改变 QrStudio（pill→下划线）与 ApiClient（文字色→强调色下划线）的现有外观——这正是"一致性"目标，需用户知悉确认。
3. ApiClient `side-tabs`（L305-309）实施时判断：竖排侧栏列表则归入"导航类"不迁移，水平标签则迁 `Tabs`。

### Phase 1：token 修复（半天，脚本化）
4. 按 Phase 0 映射写批量替换脚本（每处替换前 assert 出现次数，防错杀），一次执行 30 处未定义 token 替换 + ~25 处兜底值修正（`--radius-sm, 8px`→`6px` 等，语义漂移类如 `--accent-fg, #fff` 直接删除兜底）。
5. 复验：全仓 grep `--bg-surface|--primary|--bg-hover|--bg-secondary` 归零；`grep -c "var(--"` 前后差值与预期一致。
6. 深浅主题人工过一遍 8 个受影响文件（深色下透明 vs surface 的差异最明显处：ApiClient/DnsLab 面板背景恢复）。

### Phase 2：组件演示页（半天）
7. 新增 `src/dev/UiGallery.vue` + `router.ts` DEV-only 路由 `/dev/ui`（仿 MediaBench 先例，生产不打包）；展示 Tabs/Segmented（多状态）、Button/Input/Select/StatusBadge 等核心组件与 tokens 色板对照。
8. 用作 Phase 3 迁移的视觉对照基准。

### Phase 3：标签页迁移（1 天）
9. 逐文件迁移 6 处（Phase 0 口径）：`v-model` + `items` 接现有状态变量（`section`/`requestTab`/`resultTab` 等均为 string，直接适配）；删除各自手写样式块。
10. 迁移后逐文件验证功能行为不变（切换面板正确、默认选中项不变）+ 深浅主题视觉。
11. （可选增强）为 Tabs/Segmented 补 2 个行为冒烟单测（aria-selected/emit），挂入现有 vitest。

### Phase 4：硬编码收口（1 天，限 Top2 文件）
12. 范围：ApiClient（45 处）与 QrStudio（42 处）样式区中，**与 token 档位精确吻合**的 padding/margin/gap/border-radius 字面量（如 QrStudio 的 12px/8px/4px gap 13 处大部分可替换）。
13. 不吻合的（10px 间距、6px/14px 组合 padding、2px 微调、字号、min-width 等）**保留原值**并加 `/* TODO-token */` 注释留档，不做就近凑数（避免视觉漂移不可控，对齐 spec 边界情况的取舍原则）。

### Phase 5：回归与收尾（半天）
14. `vitest run` 全绿；`/dev/ui` 演示页与 8 个受影响工作区深浅主题截图留档对比；spec 验收标准逐条勾选。

## 依赖关系

- 建议在 `plan-0-project-media-studio-enhancement.md` 之后（其新增 GridCollageTab 的标签/控件样式直接按修复后的 token 基线写，避免二次返工）；两者文件冲突面小（媒体工坊组件在 Phase 1 兜底修正清单中有 2 处）。

## 风险与应对

| 风险 | 应对 |
|---|---|
| 无样式自动化测试兜底，视觉回归靠人工 | Phase 5 截图对比 + 深浅主题逐文件核对；受影响文件清单已锁定（改动全是机械替换） |
| Tab 外观变化引起用户不适（QrStudio pill→下划线） | Phase 0 步骤 2 作为决策点请用户确认；演示页先行可预览统一后效果 |
| 批量替换误伤（同名变量局部重定义等） | 脚本逐处 assert 计数 + Phase 1 步骤 5 的 grep 复验双保险 |
| Tabs/Segmented 能力缺口（无 slot/size 变体，徽标类内容放不进） | 侦察未发现 6 处迁移点有徽标需求；实施中若发现，登记风险项并评估小组件扩展（超出 spec 则升级决策） |
| Phase 4 字面量收口量大易疲劳出错 | 限定 Top2 文件 + 仅精确吻合档位；`TODO-token` 注释保证遗留可见可续 |

## 关键技术决策

- **D1**：4 个未定义 token 全部"替换引用"而非"tokens.css 新增定义"——`--surface`/`--surface-2`/`--accent` 已覆盖全部语义，新增别名只会扩大 token 表面积（纠正 spec FR-3 的"新增定义或复用已有变量二选一"为明确后者）。
- **D2**：标签页统一 box-ui `Tabs`/`Segmented`；导航类（侧栏项、底部路由 tab）不迁移。
- **D3**：兜底值漂移修正采用"对齐 tokens.css 实际值"；深色语义漂移类（`#fff` 兜底）直接删除兜底（引用处必经 tokens 加载，兜底无存在价值）。
- **D4**：字面量收口"精确吻合才替换"，其余 TODO 注释留档——不做就近凑数。
- **D5**：演示页走 DEV-only 路由（零生产体积影响），不做 Storybook。

## 待确认项

- [ ] Phase 0 两项决策请确认（token 替换映射 / Tab 统一外观变化接受度）。
- [ ] ApiClient `side-tabs` 的布局归属（Phase 0 步骤 3 实施时定）。
- [ ] Tabs/Segmented 行为冒烟单测是否纳入（可选增强）。
- [ ] spec 回流：①`--bg-surface` 实为 23 处 / **8** 文件（spec 写 7）；②未定义 token 实为 4 个共 30 处（spec 仅发现 1 个）；③兜底值漂移实测 ~25 处（spec 抽样 2 例）；④`Tabs`/`Segmented` 零使用但 API 无 slot/size 变体的能力边界——均已按实测更新到本 plan，spec 措辞待修订记录同步。

## 预估复杂度

中低。约 3-3.5 个工作日；改动全部是机械替换与组件换用，无逻辑风险；工作量在覆盖面（~20 文件）与人工视觉核对，脚本化与清单化已把不确定性压到最低。

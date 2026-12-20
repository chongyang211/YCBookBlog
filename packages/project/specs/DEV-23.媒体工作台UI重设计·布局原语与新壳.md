# 百宝箱 · DEV-23 媒体工作台 UI 重设计·布局原语与新壳 Spec

> 状态：`implemented`（draft → approved → implemented，2026-12-20 同日）｜阶段：V4-C（plan/05 Phase 1 第一步）｜预估：3–4 天
> 上游：`plan/05.多媒体处理改造设计方案.md`（approved）§4.6 UI 重设计方案 / §5 决策 6（画布优先三栏 + 双轨渐进迁移、不动 box-ui 令牌）/ §8 DEV-23 行（依赖 DEV-21 ✅）。
> 性质：新增 UI 布局原语与新壳 + 双轨切换；**不新增处理能力、不改任何工具的参数与运行逻辑**；核心零改动。
> 约束：不动 box-ui 令牌与通用组件；新原语留在懒加载的工作台 chunk（入口仅余 2.8KB，MediaWorkbench 只被三个 Studio 工作台组件引用，不进入口静态依赖）；本地优先四条红线不变；零新依赖。

---

## 1. 目标与非目标

### 1.1 目标

| # | 目标 | 验收口径 |
|---|---|---|
| G1 | **七原语落地**：`MediaWorkbench`/`WorkbenchNav`/`PreviewStage`/`BeforeAfterStage`/`ParamPanel`/`ResultStrip`/`QueuePanel`（`media/components/workbench/`） | 各原语单测覆盖职责 |
| G2 | **新壳 MediaWorkbench**：三栏（左导航 / 中舞台+结果 / 右参数检查器）+ 响应式降级（≤1199px 导航收窄、参数落舞台下方；<768px 单列 + 导航横排） | 布局类与断言测试 |
| G3 | **双轨兼容（关键设计）**：`StudioShell` 增补可选 `#stage`/`#params` 槽位并与新壳共享同一槽位契约；三个 Studio 以 `<component :is>` 动态切壳，**槽位内容单源、零复制** | 切壳后全部 40 工具可用（内联面板走 stage/params，懒加载 Tab 以旧单栏卡片嵌在主栏） |
| G4 | **试点验证**：plan §4.6 步骤 1 的代表工具在新壳下走完「舞台/参数/对比/队列」模型——图片压缩（BeforeAfterStage 对比 + QueuePanel 逐项状态 + ResultStrip 指标带）；音频裁剪/视频画面裁剪等内联工具经共享槽位天然获得舞台/参数分栏 | 试点单测 + 真机留冒烟 |
| G5 | **开关**：`useWorkbenchFlag()`（localStorage `tb.workbench`），新壳顶栏可一键切回旧版 | 单测 + 手测 |
| G6 | **工程门禁**：vitest 全绿、vue-tsc、build 门禁（入口 ≤300KB 且不因新壳增长） | 同左 |

### 1.2 非目标

- 18 个懒加载 Tab 组件的舞台/参数拆分迁移（DEV-24）；
- 键盘全流程与可访问性全面审计（DEV-24/27；本轮新原语带基础 aria 属性）；
- `StudioShell` 退场（DEV-24 收尾）；缩放工具条（适应窗口/1:1）的图像级实现（DEV-24 随 PreviewStage 增强）；
- 队列失败重试按钮的工坊侧接线（QueuePanel 已暴露 `retry` 事件与 `retryable` 门控，本轮试点不开启，DEV-24 迁移时统一接）；
- 核心层任何改动；新依赖。

---

## 2. 现状与差距（2026-12-20 代码实况）

| 现状 | 证据 | DEV-23 动作 |
|---|---|---|
| 壳为单主栏两段式（导航 + 主栏），舞台/参数/结果纵向堆叠 | `StudioShell.vue`：nav + main(FileSlot→tool→ResultList) | 三栏 workbench 布局 |
| 内联工具的面板自带「预览 + 参数」两段，但包在工具区里，无法独立成舞台 | 三 Studio 的 `<div class="body"><section class="preview">…<aside class="params">…` | 把两段提升为壳级槽位契约 |
| 无对比体验、无队列视图、无前后指标带 | 压缩结果只有 `note` 文本与「共节省」 | BeforeAfterStage / QueuePanel / ResultStrip |
| 无新旧界面并行能力 | 壳硬编码于三个 Studio | 动态切壳 + 持久开关 |

---

## 3. 总体设计

### 3.1 目录（★ 新增 / ✎ 修改）

```text
frontend/apps/web/src/
├─ media/core/workbench-flag.ts      # ★ useWorkbenchFlag / setWorkbench（localStorage tb.workbench）
├─ media/components/workbench/
│  ├─ MediaWorkbench.vue             # ★ 新壳：顶栏 + 三栏 grid + 响应式；slots: examples/stage/params
│  ├─ WorkbenchNav.vue               # ★ 槽位分组导航（分组可折叠 + 最近使用）
│  ├─ PreviewStage.vue               # ★ 舞台容器：工具条插槽 + 进度/取消叠加
│  ├─ BeforeAfterStage.vue           # ★ 对比：滑块 / 并排 / 按住看原图
│  ├─ ParamPanel.vue                 # ★ 右参数检查器容器（含 PresetBar 集成）
│  ├─ ResultStrip.vue                # ★ 结果对比带：最新结果的 原→后 指标
│  └─ QueuePanel.vue                 # ★ 批量队列视图：ctx.files 逐项状态（retry 事件预留）
├─ media/components/StudioShell.vue  # ✎ 增补 #stage/#params 槽位与 .tool-body 两栏（默认槽位行为不变）
└─ workspaces/{Image,Audio,Video}Studio.vue  # ✎ 模板手术：body 两段拆入 #stage/#params；动态切壳
tests/unit/media-workbench.test.ts   # ★ 原语与新壳用例
```

### 3.2 槽位契约（双轨核心）

- 两壳共享：`#stage`（舞台内容）、`#params`（参数面板内容）、`#examples`（示例素材）。选择规则一致：懒加载工具（`tool.load` 存在）→ 渲染懒组件（新壳中嵌 `.tool-card` 旧单栏卡片）；否则 → 有 stage/params 槽位则走舞台/参数分栏，无则回落默认槽位。
- 三个 Studio 的模板手术为**单源重构**：原 `<div class="body">` 的 preview 段移入 `#stage`、params 段移入 `#params`；`.body/.preview/.params` 三个布局类的样式随之移入两壳（Studio 保留 `.panel/.run/.meta/.b64` 等内容类，scoped 样式对槽位内容继续生效）。
- `MediaWorkbench` 额外消费 `QueuePanel`（数据来自 `ctx.files` 的 `MediaFileItem.status/message`，逐项状态已在批量引擎中维护，零引擎改动）与 `ResultStrip`（`ctx.results[0]` 对比 `ctx.current`）。

### 3.3 布局与响应式（plan §4.6 口径的落地裁剪）

| 断点 | 布局 |
|---|---|
| ≥1200px | 三栏 grid：nav 220 / 舞台+结果带+队列+结果列表 / params 320 |
| 960–1199px | nav 收窄为图标列（悬停见标题），params 移到舞台下方（折叠抽屉态，默认展开） |
| <768px | 单列：导航横排 chips → 文件槽 → 舞台 → 参数 → 队列/结果；触控热区沿用既有组件 |

断点常量在 `MediaWorkbench` 与 `WorkbenchNav` 内用同一组媒体查询实现（1199/767，两处一致，spec 登记）。与 plan 原文 960–1200 档的差异：以现有全局 960 窄屏惯例为下沿，避免与 StudioShell 断点漂移。

### 3.4 对比与队列

- `BeforeAfterStage`：props `beforeSrc/afterSrc`；无 afterSrc 时退化为单图预览；三模式：滑块（range input 遮罩）、并排、按住看原图（pointerdown/up）。
- `QueuePanel`：props `items: {name,status,message?}[]`（由 `ctx.files` 映射）、`progress`、`retryable`（默认 false）；`retry(index)` 事件预留。仅当多文件或存在非 pending 状态时渲染。
- 图片压缩试点接线：运行产生最新结果后，`#stage` 用 `BeforeAfterStage`（before = 当前文件预览 URL，after = 最新结果 object URL），`QueuePanel` 逐项展示 `ctx.files` 状态，`ResultStrip` 显示原→后体积与节省百分比。

### 3.5 开关

`useWorkbenchFlag()`：读 localStorage `tb.workbench`（'1'/'0'，默认 '0' = 旧版）；`setWorkbench(v)` 写入并通知所有订阅者（模块级 ref 单例）。新壳顶栏放「切回旧版界面」按钮；旧壳入口：URL 查询参数 `?wb=1`（在 Studio setup 里检测并写入）后刷新生效。

---

## 4. 功能需求（FR）

| # | 需求 | 验收 |
|---|---|---|
| FR-1 | 七原语组件按 §3.3/§3.4 职责实现 | 单测 |
| FR-2 | MediaWorkbench 三栏 + 响应式降级 + 顶栏（工坊说明/当前工具/切回按钮） | 单测（布局类与结构断言） |
| FR-3 | StudioShell 增补 stage/params 槽位，默认行为不变 | 既有测试零回退 + 新增回落断言 |
| FR-4 | 三 Studio 动态切壳，槽位内容单源 | vitest 挂载三工坊（既有模式）+ 手测 |
| FR-5 | 图片压缩试点：对比/队列/指标带接线 | 单测（BeforeAfter/Queue/Strip 独立断言）+ 真机冒烟 |
| FR-6 | useWorkbenchFlag 持久化 + 双向切换 | 单测 |

## 5. 测试点

1. WorkbenchNav：分组按槽位序、active 高亮、分组折叠、最近使用记录与上限；
2. PreviewStage：进度文案、取消按钮 emit、无进度时不渲染叠加；
3. BeforeAfterStage：无 afterSrc 退化单图；模式切换三态渲染；
4. ParamPanel：标题/PresetBar 集成/默认插槽渲染；
5. ResultStrip：有 current+result 时显示原→后字节与节省 %；缺一不渲染；
6. QueuePanel：多文件才渲染；五种状态徽标；retryable=false 不出重试钮，true 时点击 emit retry(i)；
7. MediaWorkbench：groupTools 槽位导航、懒加载工具嵌 .tool-card、切回按钮写 flag；
8. StudioShell：提供 stage/params 时渲染两栏、未提供时默认槽位（回归）；
9. 既有 355 例零回退。

## 6. 验收标准（AC）

- [x] AC-1 vitest 全绿 **369/369**（355 + 新增 media-workbench 14 例）
- [x] AC-2 vue-tsc + build 门禁全绿；入口 **297.3KB / 300KB**（+0.1KB 来自 router 槽位化改动；新壳代码实测在工作台懒加载 chunk `context-*.js`，入口 index chunk 零污染）
- [x] AC-3 ctest **229/229** 不回退（核心零改动，未触发重编）
- [x] AC-4 三工坊双壳挂载测试通过；真机全工具切换冒烟留用户（`?wb=1` 进新壳，顶栏「旧版界面」切回）

## 7. 风险与对策

| 风险 | 对策 |
|---|---|
| 模板手术破坏三个 Studio 的既有行为 | 手术为纯结构搬移（wrapper 上移到壳），内容逐字保留；既有挂载/manifest 测试守护 |
| 新原语被入口静态引用破门禁 | MediaWorkbench 仅被三个工作台组件引用（懒加载 chunk）；build 后对比入口体积 |
| 双壳断点漂移 | 断点常量两文件一致并在 spec 登记 |
| 对比 URL 泄漏 | 沿用 `trackObjectUrl`/`registerMediaContext` 既有回收机制 |

## 8. 拍板结论与实施记录

### 8.1 拍板（2026-12-20，plan/05 §10 Q4/Q6 建议口径）

见 plan/05 §10。本 spec 为 Phase 1 第一步；DEV-24 完成三族迁移与 StudioShell 退场。

### 8.2 实施记录（2026-12-20）

| 项 | 结果 |
|---|---|
| 原语 | `workbench/` 七组件全部落地：MediaWorkbench（三栏+降级+顶栏切回钮）/ WorkbenchNav（槽位分组+折叠+最近使用 `tb.media.recent` 上限 5）/ PreviewStage（工具条插槽+进度取消叠加）/ BeforeAfterStage（滑块/并排/按住三模式，无后图退化单图）/ ParamPanel（标题+PresetBar+默认插槽）/ ResultStrip（原→后字节与节省%，缺一不渲染）/ QueuePanel（ctx.files 五态徽标+汇总+retry 事件 retryable 门控） |
| 开关 | `media/core/workbench-flag.ts`：localStorage `tb.workbench` + `?wb=1/0` 查询参数 + 顶栏切回按钮 |
| 槽位契约 | StudioShell 增补 `#stage/#params`（v-else-if 链：懒组件 → 两栏 → 默认槽位），`.tool-body` 两栏 grid 与 960 断点入壳；`.preview/.params` wrapper 与样式保留在各 Studio 槽位内容中（scoped 样式对槽位内容继续生效，样式零迁移） |
| 三工坊手术 | `<template v-if="isInline"><div class="body">` 结构等价改写为 `#stage`/`#params` 双槽位；壳改为 `<component :is="shell">` 动态切换（`useWorkbenchFlag`）；Studio 保留 `.panel/.run/.meta/.preview img` 等内容类样式，删除已上移的 `.body` 规则 |
| 试点接线 | 图片压缩：`compareAfterUrl`（最新结果属于当前压缩工具时生成 object URL）→ `BeforeAfterStage` 三模式对比；全工坊 `QueuePanel` 绑定 `ctx.files` 逐项状态、`ResultStrip` 展示最新结果指标 |
| 测试 | `tests/unit/media-workbench.test.ts` 14 例（导航折叠/最近使用、舞台进度取消、对比三模式、参数面板、指标带、队列徽标与重试门控、新壳槽位与切回、旧壳兼容回落、flag 持久化与查询参数） |
| 验证 | vitest **369/369**、vue-tsc 通过、build 门禁全绿（入口 297.3KB）、新壳 chunk 归位懒加载（grep `wb-nav` 仅在 context-*.js） |

### 8.3 偏离记录

| # | 偏离 | 严重度 | 处置 |
|---|---|---|---|
| 1 | 试点范围扩大：因「槽位契约单源」设计，三族全部内联工具（非懒加载 Tab）在新壳下即获得舞台/参数分栏，不止四个代表工具 | 🟢 小 | spec-updated：§1.1 G4 已按实际口径表述；DEV-24 的迁移对象相应收敛为 18 个懒加载 Tab |
| 2 | 断点采用 1199/767 而非 plan 原文 960–1200/768 三档 | 🟢 小 | accepted-as-is：以既有 960 窄屏惯例为下沿，spec §3.3 已登记 |
| 3 | ParamPanel 可折叠分组、sticky 主操作条、PreviewStage 缩放工具条、QueuePanel 重试接线未做 | 🟢 小 | 留 DEV-24（组件已预留 retry 事件与 retryable 门控） |

---

## 9. 评审记录

| 日期 | 评审人 | 结论 | 意见 |
|---|---|---|---|
| 2026-12-20 | 用户 | approved（draft → approved） | 「继续」＝按 plan/05 §9 建议口径拍板（Q4 双轨渐进、不动 box-ui） |

## 修订记录

| 日期 | 修订点 | 修订人 |
|---|---|---|
| 2026-12-20 | 初始起草（draft），同轮评审通过并实施 | AI 起草/实施 |

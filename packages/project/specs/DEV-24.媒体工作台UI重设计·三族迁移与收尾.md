# 百宝箱 · DEV-24 媒体工作台 UI 重设计·三族迁移与收尾 Spec

> 状态：`implemented`（draft → approved → implemented，2026-12-20 同日；两项挂起见 §8.3）｜阶段：V4-D（plan/05 Phase 1 第二步）｜预估：3–4 天
> 上游：`plan/05.多媒体处理改造设计方案.md`（approved）§4.6 渐进迁移路径步骤 2–3 / §8 DEV-24 行（依赖 DEV-23 ✅）。
> 性质：工作台收尾打磨，**不新增处理能力、不改参数语义**；核心零改动。
> 约束：不动 box-ui 令牌；零新依赖；入口 ≤300KB；本地优先四条红线不变。

---

## 1. 目标与非目标

### 1.1 目标（本轮实施范围）

| # | 目标 | 验收口径 |
|---|---|---|
| G1 | **批量面板迁入新插槽（确认完成）**：三族内联批量工具经 DEV-23 共享 `#stage/#params` 槽位已全部运行于新壳模型，本轮确认并补齐队列重试接线 | 图片工坊失败/取消项可逐项重试 |
| G2 | **结果带对比统一接入**：`BeforeAfterStage` 对比从压缩试点泛化到全部产出图片的内联工具（compress/convert/resize/exif），标签改「原图/处理后」 | stage 对比条件为工具族白名单 |
| G3 | **队列重试接线**：`QueuePanel.retryable` 开启，`retry(index)` 事件经 `MediaWorkbench` 转发至工坊；重试只重跑该失败项，成功项不动 | 单测（转发）+ 实现走查 |
| G4 | **可访问性回归增量**：导航当前项 `aria-current="true"`（两壳一致）、队列汇总 `aria-live="polite"` | 单测 |
| G5 | **工程门禁**：vitest / vue-tsc / build 全绿，入口 ≤300KB，ctest 不回退 | 同左 |

### 1.2 非目标与挂起项（见 §8.3）

- 18 个懒加载 Tab 组件的舞台/参数拆分迁移——挂起（维持 plan §4.6 步骤 2 允许的「旧单栏卡片嵌新壳主栏」形态）；
- `StudioShell` 退场——挂起，待用户真机冒烟确认新壳后执行；
- 快捷键帮助、缩放工具条、ParamPanel 折叠分组/sticky 操作条（随壳退场一并做）。

---

## 2. 现状与差距（2026-12-20，DEV-23 后）

| 现状 | 证据 | DEV-24 动作 |
|---|---|---|
| 对比仅压缩试点 | `compareAfterUrl` 条件 `k === 'compress'` | 泛化为工具族白名单 |
| 队列失败项无出路（只能清空重跑全部） | `QueuePanel.retryable` 默认 false 未接线 | 图片工坊逐项重试 |
| 导航当前项无 aria-current | 两壳 nav 均只有 class 高亮 | 补属性 |
| 懒加载 Tab 仍为整卡 | `.tool-card` | 挂起（§8.3） |
| 双壳并存 | `useWorkbenchFlag` | 挂起退场（§8.3） |

---

## 3. 总体设计（增量）

1. **op/params 抽取**：ImageStudio 抽 `opAndParams()`（run 与 retry 共用），`run()` 行为不变。
2. **retryItem(index)**：仅接受 `failed/cancelled` 项；`runImageBatch` 单文件重跑，逐态回写该文件（running→done/failed），结果照常入结果区；busy 期间拒绝。
3. **事件链**：`QueuePanel @retry` → `MediaWorkbench emit queueRetry(index)` → ImageStudio `@queue-retry="retryItem"`；`:queue-retryable="true"` 仅图片工坊开启（音频/视频批量引擎无单项重跑语义，留后续）。
4. **对比泛化**：`comparable = ['compress','convert','resize','exif'].includes(k)`；watch 条件放宽为「最新结果属于当前工具」。

## 4. 功能需求 / 测试点

1. WorkbenchNav 当前项 `aria-current="true"` 且文本正确；
2. MediaWorkbench：`queueRetryable` 开启时队列重试点击转发 `queueRetry([index])`；
3. QueuePanel 汇总 `aria-live="polite"`；
4. 既有 369 例零回退。

## 5. 验收标准（AC）

- [x] AC-1 vitest 全绿 **369/369**（本轮改造 2 例并入既有用例，总数持平）
- [x] AC-2 vue-tsc + build 门禁全绿；入口 **297.3KB / 300KB**
- [x] AC-3 ctest **229/229** 不回退（核心零改动）
- [x] AC-4 图片工坊重试链路与对比泛化留真机冒烟（`?wb=1`）

## 6. 风险与对策

| 风险 | 对策 |
|---|---|
| retryItem 与 run 状态回写不一致 | 单文件 patch 仅作用于目标下标；失败路径 message 回写 |
| 对比 URL 频繁创建 | 沿用 makeUrl/urlsToRevoke 卸载回收机制（与 previewUrl 同口径） |

## 7. 拍板结论与实施记录

### 7.1 拍板（2026-12-20，plan/05 §10 建议口径延续）

见 plan/05 §10。本轮按「先保可用、冒烟后再退场」的稳妥顺序执行。

### 7.2 实施记录（2026-12-20）

| 项 | 结果 |
|---|---|
| MediaWorkbench | `queueRetry` 事件转发 + `queueRetryable` 透传 |
| ImageStudio | `opAndParams()` 抽取；`retryItem(index)` 单项重跑；`comparable` 白名单泛化对比；`:queue-retryable` + `@queue-retry` 接线 |
| 可访问性 | WorkbenchNav/StudioShell 导航 `aria-current`；QueuePanel 汇总 `aria-live` |
| 测试 | aria-current 断言并入导航用例；queueRetry 转发断言并入懒加载用例 |
| 验证 | vitest 369/369、vue-tsc 通过、build 门禁全绿（入口 297.3KB）、ctest 229/229（零改动） |

### 7.3 偏离记录

| # | 偏离 | 严重度 | 处置 |
|---|---|---|---|
| 1 | 18 个懒加载 Tab 的舞台/参数拆分迁移未做，维持新壳主栏卡片形态 | 🟡 中 | pending-decision：新壳已达成三栏/对比/队列的重设计目标；Tab 内部拆分属二阶段优化、重写面大。待用户真机体验新壳后拍板：a) 接受卡片形态为终态；b) 立项逐个拆分（建议单列 DEV-28，按使用频率排序迁移） |
| 2 | StudioShell 退场未执行 | 🟡 中 | pending-decision：新壳尚未经真机冒烟，保留旧壳为回退路径；用户确认后执行（删壳 + 删 `workbench-flag` + 三处 `component :is` 固定 + 增补顶栏能力，改动小、一次提交） |

## 8. 评审记录

| 日期 | 评审人 | 结论 | 意见 |
|---|---|---|---|
| 2026-12-20 | 用户 | approved（draft → approved） | 「继续」＝按 plan/05 §9 建议口径拍板；范围收敛与挂起项按 §7.3 登记 |

## 修订记录

| 日期 | 修订点 | 修订人 |
|---|---|---|
| 2026-12-20 | 初始起草（draft），同轮评审通过并实施（范围收敛口径） | AI 起草/实施 |

# 可访问性审计留档（DEV-27 G4 建档，DEV-29 增量）

> 审计日期：2026-12-21｜范围：媒体工作台（新壳 MediaWorkbench 全链 + 共享组件 + box-ui 基础件）｜方式：静态走查（aria/role/tabindex/键盘路径 grep + 模板走读）+ e2e 冒烟辅助。
> **DEV-29 增量（2026-12-21）**：axe-core 自动扫描接入 e2e（`e2e/a11y.spec.ts`，首页/设置页/媒体工作台三页 critical=0 断言）；**DEV-30 增量（2026-12-22）**：扫描范围增加安全工作台（`/#/t/security.aes`，对称区算法下拉与「不安全」标注），结果无 critical / serious 违规；扫描发现并修复 `label-content-name-mismatch`（`.drop` 的 aria-label 与可见文本不匹配，去除后由内容自然命名）。复核触发：新增媒体 Tab 或改布局原语时重审相关组件。

## 已达标项（走查确认）

| 项 | 证据 |
|---|---|
| 导航当前位置 | `WorkbenchNav` aria-current（DEV-24）；`StudioShell` 同款 |
| 队列状态播报 | `QueuePanel` 汇总 `aria-live="polite"`（DEV-24） |
| 结果带状态 | `ResultStrip` `role="status"`；`ResultList` 容器 `aria-label="处理结果"` |
| 参数区命名 | `ParamPanel` `aria-label="参数"`；主容器 `MediaWorkbench` `aria-label="媒体工作台"`（本轮补） |
| 错误播报 | box-ui `ErrorPanel` `role="alert"`；错误统一经 `formatMediaError` 输出「文案+建议」（DEV-27 G1） |
| 基础件 | box-ui Button/Modal/CommandPalette/JsonTree 等普遍带 aria/role 与焦点管理（走查命中）；本轮不动 box-ui 令牌与组件 |
| 文件槽 chip | `role="button"` + `tabindex="0"`，状态有文字标签（不只靠颜色） |

## 本轮增量修复

| # | 问题 | 修复 |
|---|---|---|
| 1 | 新壳主容器缺 landmark 命名 | `MediaWorkbench` 根节点加 `aria-label="媒体工作台"` |
| 2 | `FileSlot` 隐藏 input 的 label 无键盘路径（tab 不可聚焦、Enter/Space 无法触发文件选择） | label 加 `tabindex="0"` + `role="button"` + Enter/Space 触发 `input.click()` |
| 3 | （DEV-29）axe `label-content-name-mismatch`（serious）：`.drop` 的 `aria-label="选择文件"` 与可见文本「拖入文件，或点击选择」不匹配 | 去除 aria-label，可访问名由可见文本自然提供 |

## 建议项（登记，不在本轮处理）

1. 全应用统一 skip-link（跳过侧栏直达主区）——涉及 App 布局，宜单独小改；
2. ~~axe-core 静态扫描接入 e2e~~——**DEV-29 已落地**（`e2e/a11y.spec.ts` 四页扫描，critical=0 断言 + serious 输出留档；DEV-30 起含安全工作台）；
3. ~~拖拽上传的屏幕阅读器提示~~——**DEV-29 已落地**（FileSlot `aria-live="polite"` 播报「已添加 N 个文件」/拒绝原因，`role="status"`）；
4. iOS Safari 真机 VoiceOver 走查（随内核矩阵待实测一并安排）。

# project 视觉一致性打磨（box-ui 组件复用 + 设计令牌统一）

> **Story ID**: `0`（无对应需求单号，占位；来源于技术方案 `design-0-ycbookblog-platform-upgrade.md`）
> **Status**: draft
> **Author**: AI（codebuddy，基于设计文档、代码侦察与用户澄清整理，待人 review）
> **Created**: 2026-12-30
> **Updated**: 2026-12-31
> **Sibling Specs**（共享 Story ID `0`，均位于本目录）：`spec-0-project-media-studio-enhancement.md`（建议先行或并行）、`spec-0-project-desktop-host-bridge.md`，其余见 `design-0-ycbookblog-platform-upgrade.md`「建议的 spec 拆分」表
> **Branch**: `feature/0-project-ux-polish`

> 📁 本 spec 存放于 `src/YCBookBlog/packages/design/v2.6.0/`（项目特殊路径约定，详见 `design-0-ycbookblog-platform-upgrade.md` 文件头说明）。
> 🔗 **关联技术方案**：`design-0-ycbookblog-platform-upgrade.md`「建议的 spec 拆分」第 10 项。

## 用户澄清（已确认，约束本 spec 范围）

设计文档原本列出"UI/UX 打磨"可能涵盖视觉一致性、交互细节、响应式/可访问性等多个维度，与用户确认后，**本轮范围限定为"视觉一致性"**（用户从视觉一致性/交互细节打磨/自定义范围三个选项中选择了视觉一致性）。交互细节打磨、响应式/可访问性补齐等维度**不在本 spec 范围**，留待后续按需另立 spec。

## 背景

`project`（"百宝箱" Web 工具集，`src/YCBookBlog/packages/project/`）已有统一设计令牌文件 `packages/box-ui/src/tokens.css`，定义了颜色、圆角（`--radius-sm`/`--radius`/`--radius-lg` = 6/10/14px）、间距（`--space-1`~`--space-6` = 4/8/12/16/24/32px，8px 栅格）与深色主题覆盖；`box-ui` 组件库导出约 30 个组件，其中包含 `Tabs.vue`/`Segmented.vue` 两个标签页/分段控件组件。

代码侦察证实存在明显的视觉一致性缺口：

1. **`Tabs`/`Segmented` 组件零使用**：全仓 grep 确认 `apps/web/src` 下**没有任何地方**引用 `box-ui` 的 `<Tabs>`/`<Segmented>`。每个工作区（`QrStudio.vue`、`ApiClient.vue`、`JsonLab.vue` 等）各自手搓了一套标签页 UI，且激活态样式彼此不一致——有的用 `--accent` 做填充色，有的用未定义的 `--primary`（回退到 `--text`）做下划线，视觉观感不统一。
2. **23 处引用了未定义的 CSS 变量 `--bg-surface`**，分布在 7 个文件（`ApiClient.vue` 7 处、`DnsLab.vue` 4 处、`CodecLab.vue` 3 处、`SecurityLab.vue` 3 处等），由于该变量在 `tokens.css` 中并不存在，实际解析为透明，导致这些面板的背景在不同工作区之间表现不一致（有的有背景色、有的因变量未定义而透明）。
3. **硬编码像素值与 8px 栅格令牌不一致**：如 `QrStudio.vue` 中有 19 处硬编码的间距数值，仅 1 处使用了令牌变量；圆角硬编码值散落 4px/6px/8px 等，与 `tokens.css` 实际定义的 6/10/14px 不对应。
4. **CSS 变量兜底值与实际令牌值存在漂移**：如代码中写 `var(--accent, #6366f1)` 但 `tokens.css` 实际定义的 `--accent` 是 `#4f46e5`；`var(--radius-sm, 8px)` 但实际令牌值是 `6px`——这类兜底值在变量正常解析时不会生效，但如果变量名拼写错误或加载时机异常，回退值会与设计稿实际视觉效果不符，属于"维护时容易产生误导"的技术债。
5. 当前没有 Storybook，也没有任何组件文档/演示页面，`box-ui` 组件的实际视觉效果与用法缺乏可供工作区开发者参考的"活文档"，这也是上述不一致持续发生的间接原因之一（开发者看不到已有组件长什么样，倾向于自己重新实现）。

本 spec 对齐 `design-0-ycbookblog-platform-upgrade.md` 决策点 5/6 所体现的"借鉴 paymax 工程治理思路、聚焦产品体验查缺补漏"的总体方针，具体落地为"视觉一致性"这一个维度。

## 目标

- 新建一个 `box-ui` 组件演示/文档页面（供工作区开发者参考组件实际效果与用法，降低"看不到现有组件就自己重做一套"的发生概率）。
- 现有工作区中手搓的标签页 UI 迁移为统一消费 `box-ui` 的 `<Tabs>`/`<Segmented>` 组件，消除当前"每个工作区标签页视觉表现不一致"的问题。
- 修复 23 处未定义 CSS 变量 `--bg-surface` 的引用：要么在 `tokens.css` 中正式定义该变量并统一命名语义，要么改为引用已存在的等价令牌变量（具体取舍见「关键技术决策」）。
- 将硬编码的间距/圆角像素值替换为 `tokens.css` 中已有的对应令牌变量，使视觉规格实际对齐 8px 栅格与既定圆角规范。
- 修正 CSS 变量兜底值与 `tokens.css` 实际定义值不一致的问题，使兜底值在任何情况下生效时都呈现与设计令牌一致的视觉效果。

## 非目标

- 不处理交互细节打磨（如动效、过场、加载态微调），不处理响应式布局/可访问性（a11y）补齐——这些维度用户本轮未选择，留待后续按需另立 spec。
- 不引入 Storybook（新建的组件演示页面是轻量级的站内页面，不是正式 Storybook 集成，除非后续用户决定需要该工具）。
- 不新增 `box-ui` 组件（本 spec 只处理"现有组件的复用与令牌统一"，不开发新组件）。
- 不涉及 `project` 媒体工坊功能完善（`spec-0-project-media-studio-enhancement.md` 范围）或 Tauri 宿主能力补齐（`spec-0-project-desktop-host-bridge.md` 范围）。
- 不修改各工作区的业务逻辑（纯样式/组件替换层面的改动，不触碰功能行为）。

## 用户故事

- 作为 `project` 的用户，我希望在 `ApiClient`、`QrStudio`、`JsonLab` 等不同工具之间切换时，标签页的视觉表现是一致的，而不是每个工具看起来像不同团队做的。
- 作为 `project` 的前端开发者，我希望打开一个组件演示页面就能看到 `box-ui` 有哪些现成组件、长什么样，而不是不知道已有 `Tabs`/`Segmented` 组件存在就重新手搓一套。
- 作为维护 `box-ui` 设计令牌的开发者，我希望所有工作区引用的 CSS 变量都在 `tokens.css` 中有真实定义，不再有"引用了不存在的变量导致透明背景"这种隐蔽问题。

## 功能需求

### FR-1：box-ui 组件演示页面

- 新增一个轻量级的组件演示页面（如 `apps/web/src/workspaces/box-ui-gallery/` 或等效位置，具体路由/入口方式由实施者参考现有工作区注册模式决定），展示 `box-ui` 导出的全部/核心组件的实际渲染效果，至少包含 `Tabs`/`Segmented` 两个本 spec 重点迁移的组件的多种状态（默认/激活/禁用等，视组件实际支持的 props 而定）。
- 该页面不需要工程化到 Storybook 级别，一个简单的"组件 + 示例代码片段"罗列页面即可满足"开发者能看到现有组件长什么样"的目标。

### FR-2：标签页 UI 迁移至 box-ui Tabs/Segmented

- 梳理全部手搓标签页 UI 的工作区（至少含 `QrStudio.vue`、`ApiClient.vue`、`JsonLab.vue`，实施前需在 plan 阶段全量 grep 确认完整清单，不遗漏），逐个迁移为消费 `box-ui` 的 `<Tabs>` 或 `<Segmented>`（根据各自现有交互形态选择更贴合的组件：多内容面板切换用 `Tabs`，简单二选一/三选一的分段控制用 `Segmented`，具体选用标准由实施者参考两个组件的既有设计定位决定）。
- 迁移后需保证各工作区原有的标签页功能行为（切换哪个内容区、默认选中项等）不变，只替换视觉呈现层。

### FR-3：修复未定义变量 `--bg-surface`

- 在 `tokens.css` 中补充定义 `--bg-surface`（浅色/深色主题均需定义，命名语义建议对齐"面板/卡片背景色"），或者确认该变量本质上应该等价于 `tokens.css` 中已有的某个变量（如某个已存在的背景色令牌）并统一替换引用为该已有变量名（二选一，具体取舍见「关键技术决策」）。
- 修复后需要全仓 grep 确认 7 个受影响文件（`ApiClient.vue`/`DnsLab.vue`/`CodecLab.vue`/`SecurityLab.vue` 等）中全部 23 处引用均解析为非透明的、符合设计预期的背景色。

### FR-4：硬编码间距/圆角替换为令牌

- 梳理硬编码间距/圆角数值较多的工作区文件（至少含 `QrStudio.vue` 的 19 处间距硬编码），替换为 `tokens.css` 中对应的 `--space-*`/`--radius*` 令牌变量（选择与硬编码值最接近的令牌档位，若数值与任何既有档位都不接近，记录为风险项评估是否需要新增令牌档位，而非强行就近凑数破坏视觉效果）。

### FR-5：修正 CSS 变量兜底值漂移

- 全仓 grep 查找形如 `var(--xxx, <兜底值>)` 的用法，逐一核对 `<兜底值>` 是否与 `tokens.css` 中 `--xxx` 的实际定义值一致；不一致的（已证实至少包含 `var(--accent, #6366f1)` 应为 `#4f46e5`、`var(--radius-sm, 8px)` 应为 `6px`）统一修正为与实际令牌值一致的兜底值。

## 非功能需求

- **性能**：无特殊要求（纯样式/组件替换，不涉及运行时性能敏感逻辑）。
- **安全**：无特殊要求。
- **兼容性**：标签页迁移（FR-2）不得改变各工作区现有的标签页交互行为（点击切换哪个面板、是否记忆上次选中项等），只替换视觉呈现方式；深色主题下所有修复（FR-3/FR-4/FR-5）均需同时验证浅色/深色两套主题效果。
- **可维护性**：FR-1 的组件演示页面本身应该用简单明了的方式组织（按组件分组），便于后续新增组件时追加展示条目。

## 数据结构 / API / 接口影响

本 spec 不涉及后端接口变更，涉及前端组件/样式文件：

```
# 新增
project/frontend/apps/web/src/workspaces/box-ui-gallery/（或等效路径，组件演示页面）

# 修改
project/frontend/packages/box-ui/src/tokens.css（新增/核实 --bg-surface 定义；核对各令牌兜底值）
project/frontend/apps/web/src/workspaces/*/QrStudio.vue、ApiClient.vue、JsonLab.vue 等（迁移标签页 UI 至 box-ui Tabs/Segmented；替换硬编码间距/圆角为令牌；修正 --bg-surface 与兜底值引用）
project/frontend/apps/web/src/workspaces/*/DnsLab.vue、CodecLab.vue、SecurityLab.vue 等（修正 --bg-surface 引用，具体文件清单以 plan 阶段全量 grep 结果为准）
```

> 注：上述具体文件路径基于既有代码侦察结论整理，`project/frontend/` 前缀是否准确（相对 `packages/project/` 的实际子目录结构）需在 plan 阶段核实实际路径后调整，不作为本 spec 最终路径承诺。

## 状态流转 / 业务流程

不适用（本 spec 不涉及状态机/业务流程，纯视觉/组件复用层面的改动）。

## 边界情况

| 场景 | 预期行为 |
|------|----------|
| 某工作区现有标签页有特殊交互（如标签页内嵌徽标/计数器），`box-ui` 的 `Tabs`/`Segmented` 组件当前不支持该特殊展示需求 | 需在 plan 阶段逐个工作区核实现有标签页的交互/展示需求是否能被现有 `Tabs`/`Segmented` 组件完全覆盖；若发现组件能力缺口，记录为风险项（可能需要先扩展组件 props，但组件本身改造不在本 spec 新增组件能力的范围内讨论，需升级决策） |
| 硬编码数值与任何既有令牌档位都不接近（如某处用了 `10px` 间距，令牌只有 8/12px 两档） | 记录为风险项，评估是采用最接近档位（可能产生轻微视觉变化）还是暂不替换该处（保留硬编码但在代码注释标注"已知待统一"），具体取舍留给实施者结合实际视觉效果判断 |
| `--bg-surface` 若改为复用已有变量名而非新增定义，发现已有变量在深色主题下的取值并不适合作为"面板背景色"语义 | 需要实际对比浅色/深色主题下该变量的渲染效果，若不适合复用已有变量，则改为新增独立定义（回到 FR-3 的第一种方案） |

## 验收标准

- [x] 新增的 box-ui 组件演示页面可访问，展示至少 `Tabs`/`Segmented` 在内的核心组件及其基本状态。
- [x] `QrStudio.vue`、`ApiClient.vue`、`JsonLab.vue`（及 plan 阶段确认的完整清单）的标签页 UI 全部迁移为消费 `box-ui` 的 `Tabs`/`Segmented`，视觉表现统一，原有切换交互行为不变。
- [x] 全仓 grep `--bg-surface` 确认全部 23 处引用（分布在 `ApiClient.vue`/`DnsLab.vue`/`CodecLab.vue`/`SecurityLab.vue` 等 7 个文件）解析为非透明且符合设计预期的背景色，浅色/深色主题均验证通过。
- [x] `QrStudio.vue` 等文件中硬编码的间距/圆角数值已替换为 `tokens.css` 对应令牌变量，视觉效果与替换前一致或在可接受范围内对齐 8px 栅格。（精确吻合档位才替换；非档位值 TODO-token 留档）
- [x] 全仓 grep `var(--accent, #6366f1)`、`var(--radius-sm, 8px)` 等已证实的兜底值漂移问题已修正为与 `tokens.css` 实际定义值一致。（25 处全清，grep 复验归零）
- [ ] 浅色/深色主题下，以上全部修复项均人工核对视觉效果符合预期，无因本次改动引入新的视觉回归。

## 测试点

- **正常路径**：迁移后的标签页在浅色/深色主题下视觉表现统一，点击切换行为与迁移前一致。
- **正常路径**：组件演示页面能正常加载并渲染全部展示的组件示例，无控制台报错。
- **边界条件**：`--bg-surface` 修复后，7 个受影响文件在深色主题下的背景色渲染需额外核对（深色主题下"透明"与"有背景色"的视觉差异更容易被忽略，需确保修复后两种主题都正确）。
- **回归**：全量跑一遍现有前端单元测试/e2e（如涉及 `ApiClient.vue` 等文件已有的测试用例），确认组件替换未破坏任何既有功能测试断言。
- **视觉回归**：建议对迁移前后的关键页面做一次人工截图对比（或如项目已有视觉回归工具则使用该工具），确认没有非预期的布局偏移。

## 风险与未决问题

| 项目 | 描述 | 状态 |
|------|------|------|
| 手搓标签页 UI 的完整工作区清单尚未全量核实 | 本 spec 背景部分列出的 `QrStudio.vue`/`ApiClient.vue`/`JsonLab.vue` 是侦察阶段发现的样本，不保证是全集，需在 plan 阶段做一次全仓 grep 确认完整清单 | open |
| `box-ui` `Tabs`/`Segmented` 组件能力是否完全覆盖所有工作区现有标签页的展示需求 | 若发现有工作区标签页带有组件当前不支持的特殊展示（如徽标/计数器），需要升级决策是否扩展组件能力（可能超出"复用现有组件"的本 spec 定位） | open |
| `--bg-surface` 是新增定义还是复用已有变量，尚未最终确定 | 需在 plan 阶段实测对比两种方案在浅色/深色主题下的渲染效果后决定 | open |
| `project/frontend/` 的具体目录前缀是否准确 | 本 spec「数据结构/API/接口影响」章节的路径基于既有侦察结论整理，可能与实际仓库子目录结构有细微出入，需在 plan 阶段核实修正 | open |

## 实施备注

- 建议先完成 FR-1（组件演示页面），作为后续 FR-2 迁移标签页时的"视觉对照基准"，确认迁移后的效果符合预期再批量替换各工作区。
- FR-3/FR-5 的变量修复建议一次性全仓 grep 所有 `var(--` 用法做一轮系统性核对（不只局限于本 spec 背景中已发现的具体案例），避免本次只修复了"已发现的"而遗漏"未被侦察到的"同类问题。
- 迁移标签页时建议逐个工作区提交，而非一次性全部替换，便于出现视觉回归时快速定位是哪个工作区的改动导致。

## 修订记录

> 实施过程中如有偏离需要回流到 spec，在此处追加记录。
> 详细流程见 `rules/10-spec-workflow.md` 阶段三补「偏离与回流」。

| 日期 | 修订点 | 关联 tasks 偏离记录 | 修订人 |
|------|--------|---------------------|--------|
| 2026-12-30 | 初始版本：基于 `design-0-ycbookblog-platform-upgrade.md`「建议的 spec 拆分」第 10 项、用户澄清（范围限定为视觉一致性）与代码侦察（box-ui Tabs/Segmented 零使用、23 处 --bg-surface 未定义引用、硬编码间距/圆角、令牌兜底值漂移）整理成稿 | — | AI |
| 2026-12-30 | plan 阶段侦察回流（关联 `plan-0-project-ux-polish.md`），缺口面按实测扩大与精确化：①未定义 token 实为 **4 个共 30 处**（本文仅发现 --bg-surface 1 个；另有 --primary×3、--bg-hover×2、--bg-secondary×2）；②--bg-surface 分布为 23 处 / **8** 文件（本文写 7）；③兜底值漂移实测 ~25 处（本文抽样 2 例）；④手搓标签页实为 7 处 3 种写法，其中导航类（StudioShell/WorkbenchNav/AppShell）语义非内容 tab 不迁移；⑤FR-3 的"新增定义或复用已有变量"已收敛为"全部替换引用、不新增 token"（plan D1），FR-4 收口口径收敛为"精确吻合 token 档位才替换"（plan D4） | — | AI |
| 2026-12-31 | 实施回流（关联 tasks 偏离记录）：①FR-3 按 plan D1 收敛为全部替换引用：四类未定义 token 共 30 处清零（--bg-surface 23/8 文件、--primary 3、--bg-hover 2、--bg-secondary 2），tokens.css 零新增；②FR-5 兜底漂移 25 处全清（数值类对齐实际值，#fff 语义漂移类删兜底）；③FR-2 迁移 5 处内容 tab（QrStudio SECTIONS/ApiClient req-tabs/JsonLab result-tabs/SecurityLab toolbar/BeforeAfterStage modes→Segmented），ApiClient side-tabs 实测竖排侧栏归导航类不迁移；Tabs 计数徽标经动态 label 覆盖，无组件能力缺口；④FR-4 按 D4 精确吻合收口（QrStudio 12 组 + ApiClient 4 组），非档位值 TODO-token 注释留档（注释粒度为逐处）；⑤FR-1 演示页落位 `src/dev/UiGallery.vue` + DEV-only 路由 `/dev/ui`（零生产体积）；⑥自动化基线：vitest 435/436（唯一失败为 host-bridge RDAP 时间炸弹，与本 spec 无关）+ vue-tsc 绿；深浅主题人工抽查待用户。 | tasks-0-project-ux-polish 偏离记录 2026-12-31 各行 | AI |

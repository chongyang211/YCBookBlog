# project 媒体工坊功能完善（九宫格拼图 + 切图能力补齐）

> **Story ID**: `0`（无对应需求单号，占位；来源于技术方案 `design-0-ycbookblog-platform-upgrade.md`）
> **Status**: draft
> **Author**: AI（codebuddy，基于设计文档与代码侦察整理，待人 review）
> **Created**: 2026-12-30
> **Updated**: 2026-12-31
> **Sibling Specs**（共享 Story ID `0`，均位于本目录）：`spec-0-project-ux-polish.md`（已起草，建议在本 spec 之后或并行）、`spec-0-project-desktop-host-bridge.md`（独立）
> **Branch**: `feature/0-project-media-studio-enhancement`

> 📁 本 spec 存放于 `src/YCBookBlog/packages/design/v2.6.0/`（项目特殊路径约定，详见 `design-0-ycbookblog-platform-upgrade.md` 文件头说明）。
> 🔗 **关联技术方案**：`design-0-ycbookblog-platform-upgrade.md`「建议的 spec 拆分」第 9 项 + 决策点 5。

## 背景

`project`（"百宝箱" Web 工具集，`src/YCBookBlog/packages/project/`）的图片工坊（image-studio）已有两类相关但不同的功能：

- **`media.image.split`「九宫格切图」**（`frontend/apps/web/src/workspaces/image-studio/tabs/SplitTab.vue` + `engine/split.ts`）：**是"一张图切成 N×M 份"**，当前支持自定义列数/行数（默认 3×3）与"每块边距内缩 px"（`inset` 参数），上限 `SPLIT_MAX_EDGE=10000`/`SPLIT_MAX_CELLS=100`，输出文件名 `原名_行_列.png`，支持单张下载/全部下载/打包 zip。
- **`media.image.collage`「拼图长图」**（`tabs/CollageTab.vue` + `engine/collage.ts`）：**是"多张图拼接成一张长图"**，当前只支持 `horizontal`/`vertical` 两种横向/纵向拼接，没有网格布局。

代码侦察证实，**全仓库没有任何"3×3 拼图玩法"（多张图拼成一张九宫格大图）的痕迹**（`collage.ts` 无网格布局分支，`tools.ts` 无预留入口，也没有 TODO/占位注释）——这是一个需要从零设计实现的新功能，不是"把已有代码接个口"。

另外，切图功能（`SplitTab.vue`/`split.ts`）经逐项核实，**完全不支持**以下四项能力：

| 能力 | 现状 |
|------|------|
| 切图间隙（块与块之间留缝） | 无——`inset` 参数语义是"每块四边向内裁掉 px"，不是块间留缝 |
| 白边（border，裁切后加边框） | 无——仅原像素裁切，无描边/扩边/背景填充 |
| 圆角（border-radius） | 无——`roundedClip` 只存在于拼图长图模块，切图完全没有 |
| 编号预览（预览区每块显示序号 1..9） | 无——预览只画红色网格线，序号只体现在输出文件名，预览格内不显示 |

本 spec 范围覆盖这两类缺口：新增九宫格拼图玩法 + 补齐切图的 gap/border/圆角/编号预览四项能力。对齐 `design-0-ycbookblog-platform-upgrade.md` 决策点 5（project 聚焦产品/功能体验，不引入 CI/合规/上架相关工作）。

## 目标

- 新增"九宫格拼图"工具（多张图合成一张 N×N 网格大图，支持用户上传不足 9 张时的占位/留白处理），作为图片工坊的新工具项或 `CollageTab` 的新布局模式（二者选一，见「风险与未决问题」，建议作为独立工具项，与"拼图长图"区分定位）。
- 切图功能补齐四项缺失能力：间隙（gap）、白边（border）、圆角（border-radius）、编号预览。
- 以上新增能力均需在 `tools.ts` 注册清晰的工具说明文案，并有对应单元测试覆盖纯函数逻辑（对齐 `project` 现有"核心逻辑抽成纯函数 + 单测覆盖"的既有模式，如 `splitGrid`/`checkSplitCap` 的测试方式）。

## 非目标

- 不改动已有的"拼图长图"（横向/纵向拼接）现有行为，只新增网格拼图作为新能力（除非决定将其实现为 `CollageTab` 的新模式，此时仍需保证横向/纵向两种既有模式行为不变）。
- 不引入新的图片处理依赖/第三方库（沿用现有纯 `<canvas>` 实现方式，对齐 `splitGrid`/`collage.ts` 现有技术栈）。
- 不处理 UI/UX 视觉打磨（配色、交互细节），那是 `spec-0-project-ux-polish.md` 的范围；本 spec 只做功能完整性。
- 不涉及 Tauri 桌面壳宿主能力（`spec-0-project-desktop-host-bridge.md` 的范围），本 spec 所有新能力均在纯 Web（浏览器 Canvas）层面实现。

## 用户故事

- 作为需要发朋友圈九宫格的用户，我希望上传 9 张照片后一键合成一张九宫格拼图大图，以便不用再用其他工具手动拼接。
- 作为需要切图做九宫格头像/海报的用户，我希望切图时能设置块间留白、加白边、加圆角，以便切出来的效果能直接用，不用再导入其他软件二次加工。
- 作为切图用户，我希望切图预览区每一块上能看到编号，以便我确认输出文件名和画面位置的对应关系，不用切完下载后才发现对不上。

## 功能需求

### FR-1：新增九宫格拼图工具

- 在图片工坊新增工具项 `media.image.grid-collage`「九宫格拼图」（或命名为更贴合中文习惯的名称，具体文案由实现者/评审确定），注册到 `image-studio/tools.ts`。
- 支持用户选择/拖拽最多 9 张图片，按 3×3 网格顺序填充（左上到右下，用户可调整顺序，交互方式参考现有 `FileSlot.vue`/`ResultList.vue` 多文件处理模式）。
- 当上传图片少于 9 张时，剩余格子的处理方式：`[TBD]` ——需要产品侧确认是"留白（纯色背景）"还是"不生成该格（输出非正方形网格）"还是"禁止提交直到补满 9 张"，AI 建议默认"留白+可配置背景色"，待评审确认。
- 支持网格行列数可配置（默认 3×3，允许扩展为 2×2/4×4 等，复用 `splitGrid` 已有的 `SPLIT_MAX_CELLS` 类似上限思路做校验），每张输入图裁切为正方形（居中裁切，参考常见九宫格拼图工具的默认行为）后填入对应格子。
- 输出一张合成后的大图（PNG），支持下载；输出前需有预览（网格实时预览合成效果）。

### FR-2：切图支持间隙（gap）

- `splitGrid` 增加 `gap` 参数（单位 px，块与块之间的留白宽度），切图结果每块之间按 `gap` 留出对应背景色间距（背景色默认白色，可配置）。
- `SplitTab.vue` 新增 gap 输入控件，预览区网格线需反映间隙效果。

### FR-3：切图支持白边（border）

- `splitGrid` 增加 `border`（宽度 px）与 `borderColor` 参数，每块裁切结果四周加指定宽度/颜色的边框。
- `SplitTab.vue` 新增 border 宽度与颜色输入控件。

### FR-4：切图支持圆角（border-radius）

- `splitGrid` 增加 `borderRadius` 参数（单位 px），每块裁切结果四角按指定半径做圆角裁剪（可参考 `collage.ts` 现有 `roundedClip` 的实现方式复用/移植）。
- `SplitTab.vue` 新增圆角输入控件。

### FR-5：切图编号预览

- 预览区域（当前只画红色网格线的 `drawGrid()`）在每个格子内叠加显示序号（建议显示"行-列"或从 1 开始的序号，具体格式与输出文件名 `原名_行_列.png` 的"行_列"对齐，便于用户对照）。
- 序号文字样式需保证在各种背景图片上可读（如加描边或半透明背景块）。

## 非功能需求

- **性能**：九宫格拼图最多处理 9 张图片的 canvas 合成，需保证在常见图片分辨率（如 4000×3000 以内）下合成耗时在用户可接受范围内（参考现有 `SPLIT_MAX_EDGE`/`SPLIT_MAX_CELLS` 的上限保护思路，为拼图功能也设置合理的输入图片尺寸/数量上限）。
- **安全**：无特殊要求（纯前端 Canvas 处理，不涉及服务端）。
- **兼容性**：新增参数（gap/border/borderRadius）需保证默认值等价于现状行为（gap=0、border=0、borderRadius=0 时切图结果与改动前完全一致），不破坏现有用户习惯的默认切图效果。
- **可维护性**：新增纯函数逻辑（如网格拼图的合成函数、`splitGrid` 的参数扩展）需有对应单元测试，覆盖默认值回归（新参数为 0/默认时行为不变）与新参数生效两种场景，对齐 `tests/unit/image-p1.test.ts` 现有测试组织方式。

## 数据结构 / API / 接口影响

```
# 新增
project/frontend/apps/web/src/workspaces/image-studio/engine/gridCollage.ts   # 九宫格拼图合成纯函数
project/frontend/apps/web/src/workspaces/image-studio/tabs/GridCollageTab.vue # 九宫格拼图 UI

# 修改
project/frontend/apps/web/src/workspaces/image-studio/engine/split.ts
  # splitGrid 签名扩展：
  # splitGrid(srcW, srcH, cols, rows, inset, baseName, options?: {
  #   gap?: number; border?: number; borderColor?: string; borderRadius?: number;
  # })
project/frontend/apps/web/src/workspaces/image-studio/tabs/SplitTab.vue       # 新增 gap/border/圆角输入控件 + 预览编号
project/frontend/apps/web/src/workspaces/image-studio/tools.ts                # 注册新工具项 media.image.grid-collage
```

## 状态流转 / 业务流程

```
九宫格拼图：选择最多 9 张图 → （不足 9 张时按 [TBD] 策略处理空格）→ 按网格顺序预览合成效果 → 确认 → 导出合成大图（PNG）

切图新增能力：选择 1 张图 → 设置列数/行数/inset（原有）+ gap/border/borderRadius（新增）→ 预览区显示网格线 + 每格编号 → 切图 → 结果区下载/打包 zip（原有流程不变）
```

## 边界情况

| 场景 | 预期行为 |
|------|----------|
| 九宫格拼图上传图片少于 9 张 | 按 `[TBD]` 策略处理（见 FR-1），需评审确认后在 plan 阶段落实 |
| 九宫格拼图上传图片多于 9 张 | 拒绝多余图片或提示用户只取前 9 张，具体交互由实现者参考现有多文件上传组件的错误提示模式 |
| gap/border/borderRadius 组合导致单块有效内容尺寸为负或过小（如 border 设置过大） | 前端校验拒绝提交并提示，参考现有 `checkSplitCap` 的校验与提示模式 |
| 圆角半径大于格子宽高的一半 | 限制圆角半径最大值为格子短边的一半，超出时前端自动钳制或提示 |
| 行列数/格子数超过现有 `SPLIT_MAX_EDGE`/`SPLIT_MAX_CELLS` 上限 | 复用现有上限校验逻辑，行为与改动前一致 |

## 验收标准

- [x] 图片工坊新增"九宫格拼图"工具，上传 9 张图片可合成并下载一张 3×3 网格大图。（`media.image.grid-collage` 已注册；9 图布局有单测，合成/下载走 emitResults 既有链路）
- [x] 九宫格拼图在上传图片不足 9 张时，按评审确认的策略处理（留白/禁止提交等），不崩溃不报错。（落地"留白+可配置底色"策略，3 图/超额用例绿；策略本身待评审确认）
- [x] 切图新增 gap 参数，设置后输出结果块间可见留白，默认值 0 时与改动前输出完全一致（像素级对比或哈希对比）。（语义=每块外扩 ⌈gap/2⌉ 补白；默认零参走原始直切路径，默认回归用例逐字段断言绿）
- [x] 切图新增 border 参数，设置后每块结果有指定宽度/颜色边框，默认值 0 时与改动前一致。
- [x] 切图新增 borderRadius 参数，设置后每块结果四角圆角，默认值 0 时与改动前一致。（钳制到块短边一半）
- [x] 切图预览区每格显示编号，编号与输出文件名的"行_列"对应一致。（drawGrid 用 splitGrid 真实边界 + 底块描边编号）
- [x] 新增纯函数逻辑（`gridCollage.ts`、`splitGrid` 扩展部分）均有单元测试覆盖，测试文件归入 `tests/unit/`。（image-p1.test.ts 新增 11 用例，40/40 绿）

## 测试点

- **正常路径**：九宫格拼图 9 张图合成结果尺寸/布局符合预期（网格顺序与用户排列顺序一致）。
- **正常路径**：切图 gap/border/borderRadius 分别单独设置、组合设置时输出结果符合预期。
- **边界条件**：九宫格拼图图片数量不足/超出 9 张；切图新参数取极端值（如 borderRadius 等于格子边长一半）。
- **回归**：所有新参数默认值（0）时，切图/拼图长图输出与改动前完全一致（复用 `tests/unit/image-p1.test.ts` 现有用例作为回归基线）。
- **错误处理**：九宫格拼图上传非图片文件、超大分辨率图片时的错误提示。

## 风险与未决问题

| 项目 | 描述 | 状态 |
|------|------|------|
| 九宫格拼图不足 9 张时的处理策略未确定 | 标记 `[TBD]`，AI 建议"留白+可配置背景色"，需产品/评审侧确认 | open |
| 九宫格拼图是新建独立工具项还是 CollageTab 新增模式 | 本 spec 建议独立工具项（定位与"拼图长图"区分更清晰），但最终方式留给 plan 阶段结合现有 `CollageTab.vue` 代码结构评估后决定 | open |
| 圆角裁剪实现是否可直接复用 `collage.ts` 的 `roundedClip` | 需 plan 阶段确认该函数是否可以直接抽取为共享工具函数，还是需要针对切图场景重新实现 | open |

## 实施备注

- 切图四项新能力的参数扩展建议保持 `splitGrid` 函数签名向后兼容（新增可选参数，不改变现有必填参数顺序），确保现有调用方 `SplitTab.vue` 的既有调用不需要大改。
- 九宫格拼图的合成逻辑建议参考现有 `collage.ts` 的 canvas 操作风格（新建 canvas、`drawImage`、导出 `toBlob`/`toDataURL`）保持代码风格一致。
- 编号预览可以参考 `WatermarkTab.vue`/`watermark.ts` 中已有的"在 canvas 上叠加文字"实现方式（如果有类似逻辑可复用）。

## 修订记录

> 实施过程中如有偏离需要回流到 spec，在此处追加记录。
> 详细流程见 `rules/10-spec-workflow.md` 阶段三补「偏离与回流」。

| 日期 | 修订点 | 关联 tasks 偏离记录 | 修订人 |
|------|--------|---------------------|--------|
| 2026-12-30 | 初始版本：基于 `design-0-ycbookblog-platform-upgrade.md` 决策点 5 与代码侦察（project 图片工坊现状，核实九宫格拼图玩法不存在、切图四项能力缺失属实）整理成稿 | — | AI |
| 2026-12-30 | plan 阶段侦察回流（关联 `plan-0-project-media-studio-enhancement.md`）：①路径前缀更正——实际为 `frontend/apps/web/src/workspaces/image-studio/`（本文"数据结构"章节 `project/frontend/...` 前缀有偏差）；②风险项"roundedClip 可否复用"resolved（`collage.ts:67-76` 已是独立导出纯函数，直接复用）；③新增事实：切图预览 `drawGrid()` 现用近似坐标画线（未用 splitGrid 真实边界），plan 已列入顺手修复 | — | AI |
| 2026-12-31 | 实施回流（关联 tasks 偏离记录）：①gap 语义落地为"每块外扩 ⌈gap/2⌉ 补白"（输出为逐块 PNG，拼回网格时块间正好 gap 缝隙）；border 加在内容四周不裁内容，故"组合导致内容为负"场景不存在，上限校验改为单块输出尺寸超限拒绝（FR-2/3 语义注记）。②SplitCell 接口未扩展（现有 toEqual 精确断言），装饰几何走新增纯函数 `splitTileGeometry`/`isSplitDecorateNeutral`（数据结构章节相应补充）。③九宫格拼图落地为独立工具项（FR-1 建议采纳）：不足格"留白+可配置底色"、超额取前 N 并提示、统一边长=输入裁方尺寸中位数（plan 倾向方案，待评审确认）、预览为生成后预览（与拼图长图一致）。④自动化基线：image-p1 40/40（含默认零参回归硬红线）、全量 435/436（唯一失败为 host-bridge RDAP 时间炸弹，与本 spec 无关）、vue-tsc 绿。 | tasks-0-project-media-studio-enhancement 偏离记录 2026-12-31 各行 | AI |

# Plan — project 媒体工坊功能完善（九宫格拼图 + 切图能力补齐）

> **Story ID**: `0`（占位；关联 spec：`spec-0-project-media-studio-enhancement.md`，Status: draft）
> **Plan Status**: draft（待 spec 评审通过后实施）
> **Author**: AI（codebuddy，基于 spec 与 2026-12-30 图片工坊定向代码侦察整理）
> **Created**: 2026-12-30
> **涉及仓库**: `src/YCBookBlog`（包 `packages/project/`，前端 `frontend/apps/web/`）
> **Branch**: `feature/0-project-media-studio-enhancement`
> 📁 本 plan 存放于 `src/YCBookBlog/packages/design/v2.6.0/`（项目特殊路径约定，`plan-` 前缀）。

## 设计概述

engine 层先行（纯函数 + 单测），UI 层随后，最后注册工具与联动既有断言测试。两个功能块（九宫格拼图、切图四项能力）共享 engine 层改造。侦察确认 `roundedClip`（collage.ts L67-76）已是独立导出纯函数，**可直接复用，无需移植**。

### 侦察核实的关键事实

- 实际路径前缀：`frontend/apps/web/src/workspaces/image-studio/`（spec 数据结构章节的 `project/frontend/...` 前缀有偏差，以本 plan 为准）。
- `engine/split.ts`（88 行）：`splitGrid(srcW, srcH, cols, rows, inset, baseName): SplitCell[]`（L32-39，SplitCell 含 x/y/width/height/row/col/name，row/col 从 1 起）；`splitCellName(base,row,col)` = `${base}_${row}_${col}.png`（L25-27，**输出文件名的唯一来源**）；`SPLIT_MAX_EDGE=10000`（L20）、`SPLIT_MAX_CELLS=100`（L22）；`checkSplitCap`（L81-88）返回错误文案或 null。
- `engine/collage.ts`（76 行）：`collageLayout(orientation, items, gap, align)`（L27-32）、`COLLAGE_MAX_PIXELS=80_000_000`（L21）、`COLLAGE_MAX_ITEMS=50`（L24）、`roundedClip(ctx,x,y,w,h,r)`（L67-76，钳制半径至短边一半，只建路径，当前唯一调用方 CollageTab.vue L62）。
- `tabs/SplitTab.vue`（166 行）：控件 colsStr/rowsStr/insetStr（L15-17）；`drawGrid()`（L40-67）**用 `base.width/cols` 近似画线，不使用 splitGrid 吸收余数后的真实边界**（顺手修复点）；无 inset 预览、无编号；`generate()`（L75-108）→ checkSplitCap → splitGrid → 逐格 canvas 裁剪 → `media.emitResults(..., true)`；下载/zip 由 `ResultList.vue` 统一处理（本工坊无需自己写下载）。
- `tools.ts`（30 行）：`MediaTool{id,title,subtitle,icon,group,load?}`，group ∈ `basic|beautify|info|generate`；新增工具 = 数组加一条 + `load: () => import('./tabs/XxxTab.vue')`。
- **联动断言测试（必改）**：`tests/unit/image-studio.test.ts` L72 `media.length===30` 与 L84-103 图片工具 id 有序列表；`tests/unit/media-studio-shell.test.ts` L61-92（工具 id 无重复、group 槽位断言）。
- canvas 文字叠加参考：`engine/watermark.ts` `drawWatermark`（L129-165，含 strokeText 描边）、私有 `drawOne`（L107）——编号预览建议新写轻量函数（watermark 的 anchor 定位是整图坐标，不适合逐格循环复用）。
- 多图源模式：`CollageTab.vue` L14 直接把 `media.files` 整槽当素材按加入顺序处理——九宫格拼图沿用此模式。
- 测试基建：根 `vitest.config.ts`（jsdom，`tests/**/*.test.ts`）；split 用例样板在 `image-p1.test.ts` L214-242。

## 改动范围

```
# 新增
frontend/apps/web/src/workspaces/image-studio/engine/gridCollage.ts   # 九宫格拼图布局纯函数
frontend/apps/web/src/workspaces/image-studio/tabs/GridCollageTab.vue
frontend/apps/web/src/workspaces/image-studio/engine/cellDecorate.ts  # （可选）gap/border/圆角/编号的统一绘制辅助，若逻辑超出 split.ts 承载则独立成文件

# 修改
frontend/apps/web/src/workspaces/image-studio/engine/split.ts
  # splitGrid 追加第 7 参 options?: { gap?; border?; borderColor?; borderRadius? }（可选，向后兼容）
  # cell 输出增加装饰后尺寸/偏移信息（或由渲染层按 options 二次计算，实施时择一）
frontend/apps/web/src/workspaces/image-studio/tabs/SplitTab.vue
  # 新增 4 个输入控件；drawGrid 重写（真实边界 + 间隙线 + 每格编号）；generate() 按装饰参数合成输出
frontend/apps/web/src/workspaces/image-studio/tools.ts               # 注册 media.image.grid-collage
tests/unit/image-p1.test.ts                                          # split options 用例 + gridCollage 用例
tests/unit/image-studio.test.ts                                      # L72 数量 30→31、L84-103 id 列表
tests/unit/media-studio-shell.test.ts                                # 新工具槽位断言
```

## 实施步骤

### Phase 1：engine 层（1 天）
1. `splitGrid` 扩展：追加可选 `options`（gap=块间留白 px、border/borderColor=每块描边、borderRadius=圆角 px）。默认值全零时**输出与现状完全一致**（回归红线）。实现取向：`SplitCell` 保持几何信息不变，新增 `padX/padY`（gap+border 形成的输出画布外扩量）等推导字段，由渲染层使用——具体数据形态实施时定，原则是不破坏现有 6 个断言字段。
2. `checkSplitCap` 同步感知新参数（gap/border 过大导致有效内容为负时返回错误文案）。
3. 新增 `gridCollage.ts`：`gridCollageLayout(sizes, cols, rows, gap): { cellSize, positions }` 纯函数（格子边长 = min(各图裁方后最小边) 或统一目标尺寸，实施时定）+ `checkGridCollageCap(totalW, totalH)`（对齐 `COLLAGE_MAX_PIXELS=80M` 口径）；居中裁方逻辑独立成可测纯函数。
4. 单测先行：`image-p1.test.ts` 新增 describe——split 默认值回归（新参数缺省时逐字段对照现状断言）、gap/border/borderRadius 各自生效用例、gridCollageLayout 9 图/不足 9 图/超额用例。

### Phase 2：SplitTab 增强（1 天）
5. 新增 gap/border/borderColor/borderRadius 四个输入控件（沿用 `<Input type="number">` 模式，L132-135）。
6. `drawGrid()` 重写：改用 `splitGrid(...)` 真实 cell 边界画线（修复现行近似坐标），绘制 gap 间隙与每格编号（编号格式 `行_列`，与 `splitCellName` 的 `name` 字段直接对应；文字带半透明底块或 strokeText 描边保证可读）。
7. `generate()` 输出合成：每格 canvas 先按 `borderRadius` 做 `roundedClip(ctx, 0, 0, w, h, r)` + `clip()`，再按 border 描边、按 gap 扩展画布留背景色；导出仍走 `emitResults` → ResultList 下载/zip（零新增下载代码）。

### Phase 3：九宫格拼图工具（1-1.5 天）
8. `GridCollageTab.vue`：素材 = 整个文件槽（`media.files`，CollageTab 模式）；控制项：行列数（默认 3×3，允许 2×2/3×4 等并校验 cells ≤ 上限）、gap、背景色、（圆角可后续加，非 spec 硬性）；实时预览 canvas；导出单张 PNG 走 emitResults。
9. 不足 9 张策略：**默认"留白 + 可配置背景色"**（spec 的 [TBD] 建议项）；多于格子数时提示仅取前 N 张（参考现有多文件 chip 交互）。
10. `tools.ts` 注册：`{ id: 'media.image.grid-collage', title: '九宫格拼图', subtitle: ..., icon: '🧩', group: 'generate', load: () => import('./tabs/GridCollageTab.vue') }`，插在 split 条目之后。

### Phase 4：测试联动与回归（半天）
11. 更新 `image-studio.test.ts` L72（30→31）与 L84-103 id 有序列表；`media-studio-shell.test.ts` 槽位断言加新条目。
12. 全量 `vitest run` + 手动冒烟（切图默认参数输出与改动前像素一致抽查一张、拼图 9 图/6 图各出一张）。

## 依赖关系

- 无前置 spec 依赖；与 `plan-0-project-ux-polish.md` 弱关联（其标签页迁移若涉及本工坊 Tab 结构，建议本 plan 先行，ux-polish 只动样式层）。

## 风险与应对

| 风险 | 应对 |
|---|---|
| 工具数量/id 断言测试三处联动漏改 | 已在改动范围显式列出三个文件行号；Phase 4 全量 vitest 兜底 |
| 新参数默认值破坏现有输出 | Phase 1 步骤 4 的默认值回归用例为硬性先行项，红不过不进 UI |
| 大图（4000×3000×9）拼图内存 | 沿用 collage 的 80M 像素上限口径做 `checkGridCollageCap`；预览用 `loadToCanvas(file, 1200)` 代理（WatermarkTab L74 先例），导出才用原分辨率 |
| gap/border 语义与 inset 混淆 | 文案明确：inset=每块四边内缩裁切（已有），gap=块间留白、border=块描边（新增）；三者正交可组合 |

## 关键技术决策

- **D1**：`roundedClip` 直接复用 `collage.ts` 导出函数，不复制（spec 风险项就此关闭）。
- **D2**：切图四项能力通过 `splitGrid` 可选 options 扩展（向后兼容），不新增平行函数。
- **D3**：九宫格拼图注册为**独立工具项**（spec 建议采纳），不复用 CollageTab 模式切换。
- **D4**：编号预览新写轻量绘制辅助（watermark 的 anchor 定位模型不适配逐格场景），不复用 `drawWatermark`。

## 待确认项

- [ ] 不足 9 张的"留白+背景色"默认策略请评审确认（spec [TBD]）——已按此策略落地，待拍板。
- [x] gridCollage 格子边长策略：已落地"统一目标尺寸=输入裁方尺寸中位数"（plan 倾向方案），待评审确认。
- [x] spec 回流：数据结构路径前缀已按本 plan 更正；"roundedClip 可否复用"resolved（已直接复用）。
- [x] spec 回流：gap/border 语义与上限校验取向（每块外扩补白 / 加边不裁内容 / 单块尺寸上限）已回流 spec 修订记录。

## 预估复杂度

中等。约 3.5-4 个工作日；纯前端 canvas 逻辑，无外部依赖新增；测试联动点已全部锁定。

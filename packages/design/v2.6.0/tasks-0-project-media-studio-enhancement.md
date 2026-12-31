# Tasks — project 媒体工坊功能完善（九宫格拼图 + 切图能力补齐）

> **Story ID**: `0`（占位）
> **关联**：`spec-0-project-media-studio-enhancement.md` + `plan-0-project-media-studio-enhancement.md`
> **Branch**：沿用 `feature/v2.0.2`（用户拍板不单开分支）
> **Created**: 2026-12-31

## 进度概览

| Phase | 内容 | 状态 |
|---|---|---|
| 1 | engine 层（splitGrid options + gridCollage 纯函数）+ 单测先行 | 完成（image-p1 40/40 绿） |
| 2 | SplitTab 增强（四控件 + drawGrid 重写 + generate 合成） | 完成（typecheck 绿） |
| 3 | GridCollageTab 新工具 + tools.ts 注册 | 完成 |
| 4 | 测试联动（image-studio/shell 断言）+ 全量回归 | 完成（435/436，唯一失败为无关时间炸弹） |

## 任务清单

### Phase 1：engine 层（单测先行）
- [x] T1.1 `splitGrid` 追加可选第 7 参 `options`（负参校验）+ 新增 `splitTileGeometry`/`isSplitDecorateNeutral` 纯函数（SplitCell 六字段不动，现有 toEqual 断言不破）
- [x] T1.2 装饰上限校验并入 `splitTileGeometry`（单块输出超 SPLIT_MAX_EDGE×8 拒绝）
- [x] T1.3 新增 `engine/gridCollage.ts`：`centerCropRect` + `medianSize` + `gridCollageLayout`（统一边长=中位数）+ `checkGridCollageCap`（80M 口径）
- [x] T1.4 `image-p1.test.ts` 新增 11 用例：默认零参回归（硬红线）+ gap/border/radius 各自与组合生效 + gridCollage 9 图/不足/超额/上限

### Phase 2：SplitTab 增强
- [x] T2.1 新增 gap/border/borderColor/borderRadius/补白底色 五输入控件
- [x] T2.2 `drawGrid()` 重写：splitGrid 真实 cell 边界画框（修近似坐标）+ 装饰外沿黄虚线 + 每格编号（行_列，底块+描边）
- [x] T2.3 `generate()` 合成：零参走原始直切路径（像素级回归）；装饰路径 roundedClip 圆角裁整块 + 底色 + 描边环 + gap 外扩补白

### Phase 3：九宫格拼图
- [x] T3.1 `GridCollageTab.vue`：素材=整文件槽；行列可配（默认 3×3，≤100 格）、间距、留白底色/透明；生成后预览（与 CollageTab 同模式）；导出 PNG 走 emitResults
- [x] T3.2 不足：其余格留白；超出：toast 提示仅取前 N
- [x] T3.3 `tools.ts` 注册 `media.image.grid-collage`（group: generate，插在 split 后）

### Phase 4：测试联动与回归
- [x] T4.1 `image-studio.test.ts` 30→31 + id 列表插位；`media-studio-shell.test.ts` 槽位断言
- [x] T4.2 `vitest run` 435/436（唯一失败 host-bridge RDAP 到期倒计时=时间炸弹，与本轮无关，见偏离记录）+ `vue-tsc --noEmit` 绿

## 偏离记录

| 日期 | 状态 | 描述 | 决策 |
|---|---|---|---|
| 2026-12-31 | accepted-as-is | 不新建 `feature/0-project-media-studio-enhancement` 分支，沿用 `feature/v2.0.2` | 用户拍板（既有惯例） |
| 2026-12-31 | plan-updated | gap 语义落地为"每块外扩 ⌈gap/2⌉ 补白"（输出是逐块 PNG，拼回网格时块间正好 gap 缝隙），而非 plan 设想的"整图外扩画布"——输出文件形态决定的必然取向；border 相应为"加在内容四周"（不裁内容），故不存在 plan 所述"有效内容为负"，上限校验改为单块输出尺寸超限拒绝 | 回流 spec 修订记录 |
| 2026-12-31 | plan-updated | SplitCell 未加任何字段（plan 允许加 padX/padY）：现有测试用 `toEqual` 精确断言六字段，加字段即破坏；装饰几何走新增纯函数 `splitTileGeometry`（逐块算，天然支持末行末列不等宽） | 实施取向，回流 spec |
| 2026-12-31 | plan-updated | gridCollage 格子边长取"输入裁方尺寸中位数"（plan 待确认项倾向方案落地，待评审确认）；预览为生成后预览（与 CollageTab 同模式），非实时 canvas 预览 | 待评审确认，回流 spec |
| 2026-12-31 | accepted-as-is | 全量 vitest 435/436：唯一失败 `host-bridge.test.ts` RDAP 用例为时间炸弹（固定过期日 2027-01-01，2026-12-31 起不足整天 floor=0），本轮零改动该模块（git diff 佐证）；建议后续单独修（过期日改相对未来日期） | 登记建议，不在本轮处理 |

## 阻塞记录

（无）

## 完成定义（DoD）

- splitGrid 默认零值回归用例绿（输出与现状一致）；gap/border/borderRadius 各自生效有单测。
- 九宫格拼图可合成/预览/下载，不足 9 张留白策略落地。
- tools 注册 + 三处断言测试联动 + 全量 vitest 绿。
- spec 验收勾选 + 修订记录回流 + 变更摘要输出。

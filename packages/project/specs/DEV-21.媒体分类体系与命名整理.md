# 百宝箱 · DEV-21 媒体分类体系与命名整理 Spec

> 状态：`implemented`（draft → approved → implemented，2026-12-20 同日）｜阶段：V4-A（多媒体改造第一期，plan/05 Phase 0）｜预估：0.5–1 天（实际同日完成）
> 上游：`plan/05.多媒体处理改造设计方案.md`（approved）§4.3 分类体系设计 / §8 DEV-21 行 / §10 评审记录（Q1–Q8 按建议口径拍板）。
> 性质：纯前端信息架构与文案整理，**不新增处理能力、不改任何工具行为**；核心零改动。
> 约束：不改 C ABI；零新依赖；不改三族 `tools.ts` 注册顺序（manifest 顺序断言与深链不受影响）；入口 JS ≤300KB；本地优先四条红线不变。

---

## 1. 目标与非目标

### 1.1 目标（plan/05 §10 Q1 拍板口径）

| # | 目标 | 验收口径 |
|---|---|---|
| G1 | **四槽位分类落地**：`media/core/registry.ts` 引入 `MediaSlot = basic \| beautify \| info \| generate` 联合类型，`MediaTool.group` 收紧为槽位类型，三族共用、每工具只归属一个槽位 | 类型约束下三族注册表编译通过；三族每个工具的 `group` 均属于 `MEDIA_SLOT_ORDER`（测试断言） |
| G2 | **槽位固定组序**：导航分组按 `basic → beautify → info → generate` 固定顺序聚合，与注册顺序无关；空槽位不出现；组内保持注册顺序 | `groupTools` 乱序输入仍按槽位序输出；视频 info 槽空缺不出现 |
| G3 | **槽位展示名可覆盖**：默认名（基础处理/美化/信息与数据/生成与拆分）+ 族内 `*_SLOT_LABELS` 覆盖（图片/音频/视频 beautify = 画质与美化 / 音质与效果 / 画面与美化） | `StudioShell` 渲染组名取覆盖值；测试断言三族展示名数组 |
| G4 | **归属映射对齐 plan/05 §4.3**：图片 17 / 音频 10 / 视频 13 逐工具归属与映射表一致（含 exif→info、silence→generate、speed→basic 三处移动已在 DEV-19 后实况中就位，本轮以类型与测试固化） | 归属断言测试全绿 |
| G5 | **命名去歧义（仅标题/文案，id 不变）**：视频 `trim`→「时长裁剪」、`crop`→「画面裁剪」；音频 `merge`→「合并」；图片 `resize`→「缩放裁剪」；三张工坊入口卡 subtitle 同步 | 标题断言测试全绿；深链 `/t/<id>`、历史记录、预设不受影响（按 toolId 存储） |
| G6 | **工程门禁**：vitest 全绿、vue-tsc 通过、build 门禁全绿（入口 ≤300KB）；ctest 227/227 不回退（核心零改动） | 同左 |

### 1.2 非目标

- 槽位可配置 / 用户自定义分组（plan/05 §9 Q1 明确不做）；
- 「视频信息 / 音频信息」新工具（随 DEV-26/27 排期，plan/05 Q7）；
- UI 布局重设计（DEV-23/24，`StudioShell` 布局本轮不动，仅消费新分组结构）；
- manifest 结构变化（`ui.group:'工坊'` 语义与槽位无关，保持不变）；
- 核心层任何改动；新依赖。

---

## 2. 现状与差距（2026-12-20 代码实况）

| 现状问题 | 证据 | DEV-21 动作 |
|---|---|---|
| 分组名是自由字符串，三族各自发明 | `MediaTool.group: string`；图片「基础处理/画质与美化/信息与数据/生成与拆分」、音频「转换与剪辑/音量与音效/标签与导出」、视频「基础处理/画面/动图与图片/时间与分段」三套口径 | 四槽位联合类型 + 固定组序 |
| 组序 = 注册顺序，跨族不一致 | `groupTools` 按首次出现顺序聚合 | 按 `MEDIA_SLOT_ORDER` 固定序聚合 |
| 跨族命名冲突/歧义 | 视频「裁剪」（时长）vs「裁剪旋转」（画面）；音频「拼接」vs 视频「合并」；图片「调整」语义宽泛 | 四个标题去歧义 |
| 入口卡 subtitle 与工具标题脱节 | `host/registry.ts` 仍写「调整 / 拼接 / 裁剪 / 画面」 | 三张入口卡 subtitle 同步新口径 |

---

## 3. 总体设计

### 3.1 改动文件（✎ 全部为修改，无新增文件）

```text
frontend/apps/web/src/
├─ media/core/registry.ts            # ✎ MediaSlot / MEDIA_SLOT_ORDER / MEDIA_SLOT_LABELS / MediaToolGroup{slot,label} / groupTools 按槽位聚合
├─ media/components/StudioShell.vue  # ✎ props 增 slotLabels?: Partial<Record<MediaSlot, string>>；模板按 g.slot 渲染
├─ workspaces/image-studio/tools.ts  # ✎ group 改槽位值 + IMAGE_SLOT_LABELS + resize 标题「缩放裁剪」
├─ workspaces/audio-studio/tools.ts  # ✎ group 改槽位值 + AUDIO_SLOT_LABELS + merge 标题/副标题「合并」
├─ workspaces/video-studio/tools.ts  # ✎ group 改槽位值 + VIDEO_SLOT_LABELS + trim「时长裁剪」/ crop「画面裁剪」
├─ workspaces/ImageStudio.vue        # ✎ 传 :slot-labels="IMAGE_SLOT_LABELS"
├─ workspaces/AudioStudio.vue        # ✎ 传 :slot-labels="AUDIO_SLOT_LABELS"
├─ workspaces/VideoStudio.vue        # ✎ 传 :slot-labels="VIDEO_SLOT_LABELS"
└─ host/registry.ts                  # ✎ 三张工坊入口卡 subtitle 用词同步
tests/unit/media-studio-shell.test.ts # ✎ groupTools 用例改槽位口径 + 新增 DEV-21 用例
```

### 3.2 槽位与展示名（实现口径，plan/05 §4.3 表的对齐说明）

- 四槽位：`basic`（把输入变成同构的另一规格）/ `beautify`（不改形态改观感听感画面）/ `info`（只读·元数据·检测比对）/ `generate`（一对多·多对一·派生新形态）。
- 组序固定 `basic → beautify → info → generate`；空槽位不渲染；组内保持注册顺序。
- 默认展示名：基础处理 / 美化 / 信息与数据 / 生成与拆分；beautify 按族覆盖为 画质与美化 / 音质与效果 / 画面与美化。
- 与 plan/05 §4.3 表的差异说明：该表列出的是各槽位工具集合（按语义罗列），实现组内顺序 = 注册顺序，故图片 info 槽渲染顺序为 exif→info→palette→base64→similar→diff（注册序），与表中罗列顺序略异——**语义归属一致，仅罗列顺序不同**，属实现口径正常现象。

### 3.3 兼容性

- 工具 id 全部不变 → 深链 `/t/<id>`、`tb.*.history` 历史条目、预设按 toolId 存储，零迁移；
- `groupTools` 返回结构 `group → slot/label` 为 breaking change，但全仓消费方仅 `StudioShell.vue` 与本测试文件（grep 实证），随本轮同步；
- `host/registry.ts` 的 manifest 工具条目生成机制不变（仍由注册表生成、`ui.hidden:true`），仅入口卡 subtitle 文案变化。

---

## 4. 功能需求（FR）

| # | 需求 | 验收 |
|---|---|---|
| FR-1 | `MediaSlot` 联合类型 + `MEDIA_SLOT_ORDER` + `MEDIA_SLOT_LABELS` 导出 | 类型/常量存在且被三族使用 |
| FR-2 | `groupTools(tools, slotLabels?)` 按槽位固定序聚合，空槽位不出现，slotLabels 覆盖展示名 | 测试 FR-2 用例 |
| FR-3 | 三族 `tools.ts` 全部工具 group 为槽位值，映射对齐 §3.2 | 归属断言用例 |
| FR-4 | 四个去歧义标题 + 三张入口卡 subtitle 同步 | 标题断言用例 |
| FR-5 | 三个 Studio 壳传入各自 `*_SLOT_LABELS` | vue-tsc + 渲染冒烟 |

## 5. 测试点

1. 三族 id 唯一 + 默认工具存在（既有，保持）；
2. `groupTools` 槽位固定序 / 空槽位不出现 / 组内保持输入顺序 / slotLabels 覆盖与默认回落；
3. 三族每工具 `group ∈ MEDIA_SLOT_ORDER`；三族展示名数组（视频 info 空缺断言）；
4. 关键归属断言（image.compress/resize/filter/watermark/exif/info/palette/similar/diff/favicon/collage/split/animate；audio.convert/trim/merge/volume/mix/tag/silence/ringtone；video.convert/trim/speed/crop/resize/watermark/gif/frame）；
5. 标题断言：image.resize=缩放裁剪、audio.merge=合并、video.trim=时长裁剪、video.crop=画面裁剪；
6. 既有 manifest 顺序断言（image 17 / audio 10 / video 13 id 顺序）不回退。

## 6. 验收标准（AC）

- [x] AC-1 vitest 全量通过（实测 **349/349**，较基线 346 净增 3 例）
- [x] AC-2 `vue-tsc --noEmit` 通过（exit 0）
- [x] AC-3 build 门禁全绿，入口 **297.2KB / 300KB**（与改动前 297.3KB 持平，本轮零入口增量）
- [x] AC-4 核心 ctest **227/227** 不回退（核心零改动，未触发重编）

## 7. 风险与对策

| 风险 | 对策 |
|---|---|
| `groupTools` 返回结构 breaking | grep 实证消费方仅 StudioShell + 测试，随本轮同步；`MediaToolGroup.group` 更名 `slot` |
| 注册顺序变化引发 manifest 断言失败 | 明确不动三族注册顺序 |
| 入口体积逼近门禁 | 本轮改动全部为既有 chunk 内的类型/常量/文案，实测 297.2KB 持平 |

## 8. 拍板结论与实施记录

### 8.1 拍板（2026-12-20，plan/05 §10 Q1–Q8 按建议口径）

四槽位统一分类 + 去歧义标题全部采纳；图片「调整」改「缩放裁剪」（§4.3 标注可选，采纳建议口径）；视频 info 槽暂空缺；不改 C ABI、零新依赖、不动注册顺序。

### 8.2 实施记录（2026-12-20）

| 项 | 结果 |
|---|---|
| registry.ts | `MediaSlot`/`MEDIA_SLOT_ORDER`/`MEDIA_SLOT_LABELS`/`MediaToolGroup{slot,label}`/`groupTools` 槽位聚合 |
| 三族 tools.ts | 槽位归属 40 工具 + 三个 `*_SLOT_LABELS` + 四处标题 |
| 三壳 + StudioShell | `slotLabels` prop 透传 |
| host/registry.ts | 三张入口卡 subtitle：图片「调整」→「缩放裁剪」；音频「拼接」→「合并」；视频「裁剪」→「时长裁剪」、「画面」→「画面裁剪」 |
| 测试 | `media-studio-shell.test.ts` 10→14 例（groupTools 槽位口径重写 + 新增槽位校验/归属与标题 3 例） |
| 验证 | vitest **349/349**、vue-tsc 通过、build 门禁全绿（入口 297.2KB）、ctest 227/227（核心零改动） |

### 8.3 偏离记录

无偏离。唯一口径说明见 §3.2（组内顺序 = 注册顺序，与映射表罗列顺序的差异属实现口径，非偏离）。

---

## 9. 评审记录

| 日期 | 评审人 | 结论 | 意见 |
|---|---|---|---|
| 2026-12-20 | 用户 | approved（draft → approved） | 「按照你的建议继续」＝按 plan/05 §9 Q1–Q8 建议口径拍板（含 Q1 四槽位与去歧义标题） |

## 修订记录

| 日期 | 修订点 | 修订人 |
|---|---|---|
| 2026-12-20 | 初始起草（draft） | AI 起草 |
| 2026-12-20 | 评审通过（approved）→ 实施（implemented）：§8.2 实施记录与 §6 验证实测数据回填 | AI 实施 |

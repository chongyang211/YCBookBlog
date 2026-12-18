# 百宝箱 · DEV-19 媒体工坊信息架构与架构重构 Spec

> 状态：`implemented`（draft → approved → implemented，2026-12-18 同日）｜阶段：V3-E（多媒体第六期）｜预估：3 天
> 上游：`plan/04.多媒体处理设计方案.md`（approved）§6.2 工作台布局 / §6.8 组件清单 / §7.1 模块元数据 / §10（重编 DEV-19）；DEV-13/14/16/17/18 均已 implemented。
> 编号说明：plan/04 §10 原编 DEV-18「媒体 P2 与商业化打磨」，被视频工坊 P1 占用链推移；本 spec 取 **DEV-19**，原「媒体 P2 与商业化打磨」顺延为 **DEV-20**（plan/04 §10 已改）。
> 性质：纯前端架构重构 + 信息架构调整，**不新增处理能力**（步骤 5「功能补齐」不在范围）。
> 约束：不改 C ABI；核心零改动（ctest 227/227 不回退）；零新依赖；懒加载不进入口（入口 JS ≤300KB）；本地优先四条红线不变。

---

## 1. 目标与非目标

### 1.1 目标（用户 2026-12-18 拍板：方案 A + 步骤 1–4 一次做）

| # | 目标 | 验收口径 |
|---|---|---|
| G1 | **深链 + 分类页收敛**：media 分类页只保留「图片工坊 / 音频工坊 / 视频工坊」三张入口卡；工具卡不再铺卡片，但命令面板可搜到并直达对应工具 | `/c/media` 仅 3 张卡 + 核心模块 `media.image.inspect`；命令面板搜「滤镜」直达 `/t/media.image.filter` 并激活图片工坊·滤镜 |
| G2 | **三族共享层**：下载/打包/格式化/历史/文件上下文/工具注册表/工作台壳抽到 `apps/web/src/media/`，三族复用、禁止跨工坊相对引用 | 图片/音频/视频不再各自持有 `downloadBlob`/`zipFiles`/`fmtSize`/历史 store 的副本；跨工坊 import 仅保留引擎内核复用（水印绘制、波形画布） |
| G3 | **工具注册表驱动 + 三个 Studio 壳重写**：每族一份 `tools.ts` 作为导航与 manifest 的单一事实来源；壳改为「左侧分组导航 + 文件槽 + 工具区 + 结果区」 | 左侧导航按任务分组；manifest 工具条目由注册表生成；新增一个工具只改 `tools.ts` 一处 |
| G4 | **统一文件上下文**：工具共用文件槽（选一次文件，切换工具不丢）；结果进统一结果区，可下载/打包/「继续处理」 | 在滤镜导出后点「继续处理」，结果成为文件槽当前文件，切到水印工具直接可用 |
| G5 | **工程门禁**：vitest 全绿、ctest 227/227、vue-tsc、build 门禁（入口 ≤300KB、无重库进入口） | 同左 |

### 1.2 非目标

- 功能补齐（步骤 5）：动图拆合、相似图检测、音频标签写回、视频拼接剪辑等——不做；
- `box-media` 独立包——不建，共享层先放 `apps/web/src/media/`；
- 核心层任何改动；新依赖。

---

## 2. 现状与差距（2026-12-18 代码实况）

| 现状问题 | 证据 | DEV-19 动作 |
|---|---|---|
| 分类页 36 张媒体卡平铺，无主次 | `media.image.*` 13 + `media.audio.*` 10 + `media.video.*` 12 + 核心 `media.image.inspect` | 工具条目 `ui.hidden=true`，新增三张工坊入口卡 |
| tab 行拥挤，二级收纳靠「更多▾」 | ImageStudio 10 tab、VideoStudio 11 tab；`MoreTab` 三处为子导航壳 | 左侧分组导航；「更多」拆平为独立工具 |
| 深链只能到工坊，落不到工具 | `ToolView` 已传 `:module`，但 Studio 不读 `module.id` | Studio 监听 `props.module.id` 激活工具；导航用 `router.replace('/t/<id>')` |
| 三族各自实现下载/打包/体积格式化/历史 | `qr-studio/export.ts#downloadBlob` 被三族引用；`audio-studio/store.ts` 与 `video-studio/store.ts` 仅 6 行差异；`fmtSize` 三份 | 抽共享层，原路径保留 re-export 兼容 |
| 18 个工具组件各自带文件选择器并直接触发下载 | `tabs/*.vue` 均有 `onPick` + `a.click()` | 统一文件槽 + 统一结果区 |

---

## 3. 总体设计

### 3.1 目录结构（新增标 ★，改动标 ✎）

```text
frontend/apps/web/src/
├─ media/                         # ★ 三族共享层（纯 TS 内核 + 通用组件）
│  ├─ core/
│  │  ├─ registry.ts              #   MediaTool 类型 / groupTools / resolveTool
│  │  ├─ context.ts               #   MediaContext（文件槽 + 结果区 + 跳转）/ createMediaContext / useMediaContext
│  │  ├─ download.ts              #   downloadBlob / baseName / outName
│  │  ├─ zip.ts                   #   ZipItem / zipFiles / downloadZip / unzipToMap（自 image-studio/export-zip 迁入）
│  │  ├─ format.ts                #   fmtBytes
│  │  └─ history.ts               #   createHistoryStore（音频/视频历史 store 的共同实现）
│  └─ components/
│     ├─ StudioShell.vue          #   左侧分组导航 + 文件槽 + 工具区 + 结果区；provide MediaContext
│     ├─ FileSlot.vue             #   拖入/选择 + 文件 chips（状态徽标）+ 清空 + 示例素材插槽
│     └─ ResultList.vue           #   结果列表：下载 / 全部下载 / 打包 zip / 继续处理 / 清空
├─ workspaces/
│  ├─ ImageStudio.vue / AudioStudio.vue / VideoStudio.vue   # ✎ 改为 StudioShell + 内联工具面板 + 批量运行
│  ├─ image-studio/tools.ts       # ★ 图片工具注册表
│  ├─ audio-studio/tools.ts       # ★ 音频工具注册表
│  └─ video-studio/tools.ts       # ★ 视频工具注册表
└─ host/registry.ts               # ✎ 媒体 manifest 条目由三份注册表生成 + 三张工坊入口卡
```

### 3.2 关键口径

- **工具注册表（单一事实来源）**：`MediaTool { id, title, subtitle, icon, group, load? }`。`id` = manifest 模块 id；`load` 为懒加载工具组件，缺省表示该工具是工作台内联面板（P0 批量类）。导航分组、manifest 条目、深链解析都从注册表读。
- **manifest**：工具条目由注册表生成并置 `ui.hidden: true`（分类页/首页计数不铺卡片）；新增 `media.image.studio` / `media.audio.studio` / `media.video.studio` 三张入口卡（`ui.workspace` 指向对应工作台）。`media.video.mute`（去音轨）此前无 manifest id，本 spec 补一条隐藏条目，使全部工具可被搜索直达。
- **命令面板**：`buildModuleCommands` 调整为「`ui.hidden` 且无 `ui.workspace` 才排除」——隐藏的工作台工具是可直达目的地，应可搜索；纯隐藏模块行为不变。`BoxUi.hidden` 注释同步修订。
- **深链**：`ToolView` 已把 `module` 传给工作台组件；Studio 用 `resolveTool(tools, props.module.id, defaultId)` 得到当前工具，入口卡 id 回落到默认工具。左侧导航点击 `router.replace('/t/<id>')`，工作台组件实例复用，文件槽不丢。
- **文件上下文**：`StudioShell` 持有并 provide `MediaContext`——`files`（文件槽，带 pending/running/done/failed/cancelled 状态）、`current`（当前文件，单文件工具读它）、`results`（结果区）、`addFiles`（按 `filter` 校验类型）、`emitResults`、`useAsInput`（结果 → 文件槽当前文件）、`openTool`。工具组件 `inject` 后 `watch(current)`，不再自带选择器。
- **结果区**：工具组件产出统一为 `MediaResultItem { name, blob, note? }` 交给 `emitResults`；下载/全部下载/打包 zip 由 `ResultList` 统一提供。工具自身保留与结果强绑定的预览（音频试听、切图缩略图）。
- **分层约束**：`media/core/*` 为纯 TS（不依赖 Vue 组件、不触达 DOM 之外的环境），可被 vitest 直接测试；跨工坊只允许引用 `media/*` 与引擎内核（`image-studio/engine/watermark`、`audio-studio/WaveformCanvas`），禁止引用另一工坊的工具组件或 UI。
- **拆平的「更多」**：图片 `MoreTab`（拼图/切图/取色/SVG）、音频 `MoreTab`（标签/铃声）、视频 `MoreTab`（雪碧图/分段切割）删除，子工具直接注册；视频 `PictureTab`（裁剪+分辨率合并）拆为 `CropTab` 与 `ResizeTab`，分别对应 `media.video.crop` / `media.video.resize`。

### 3.3 导航分组（任务导向）

| 工坊 | 分组 → 工具 |
|---|---|
| 图片工坊 | 基础处理：压缩 / 转换 / 调整 / EXIF 清除；画质与美化：滤镜 / 水印；信息与数据：信息 / 主色提取 / Base64；生成与拆分：图标 / 拼图长图 / 九宫格切图 / SVG 转 PNG |
| 音频工坊 | 转换与剪辑：转换 / 提取音频 / 裁剪 / 拼接；音量与音效：音量 / 变速 / 混音 / 静音切分；标签与导出：标签 / 铃声 |
| 视频工坊 | 基础处理：转换 / 去音轨 / 压缩 / 合并；画面：裁剪旋转 / 分辨率与竖屏 / 水印 / 截帧；动图与图片：转 GIF / 雪碧图；时间与分段：裁剪 / 变速 / 分段切割 |

---

## 4. 功能需求（FR）

| FR | 需求 | 关联 |
|---|---|---|
| FR-1 | 三张工坊入口卡 + 工具条目隐藏；`media.video.mute` 补隐藏条目；manifest 媒体宿主条目 35 → 39 = 36 条工具（图片 13 / 音频 10 / 视频 13）+ 3 条入口 | G1 |
| FR-2 | 命令面板可搜到隐藏的工作台工具并直达；非工作台的隐藏模块仍被排除 | G1 |
| FR-3 | Studio 按 `props.module.id` 激活工具，入口卡 id 回落默认工具；左侧导航 `router.replace` 深链 | G1/G3 |
| FR-4 | 共享层 `media/core/{registry,context,download,zip,format,history}.ts` 落地；原 `image-studio/export-zip.ts` 与 `qr-studio/export.ts#downloadBlob` 保留 re-export；音频/视频历史 store 改为 `createHistoryStore` 薄封装（KEY 不变） | G2 |
| FR-5 | `StudioShell` / `FileSlot` / `ResultList` 三个通用组件；三族 Studio 壳重写，P0 批量类工具保留内联面板与批量运行/取消/失败隔离 | G3 |
| FR-6 | 全部 18 个工具组件接入统一文件槽（无自带选择器）与统一结果区；结果可下载/全部下载/打包 zip/继续处理 | G4 |
| FR-7 | 「更多」三处拆平；视频画面工具拆为裁剪与分辨率两个 | G3 |
| FR-8 | 单测：注册表/分组/深链解析、上下文（文件槽过滤、结果、继续处理）、命令面板口径、manifest 条目数与 hidden 标记；门禁全绿 | G5 |

---

## 5. 测试点（Vitest）

- `media/core/registry`：`groupTools` 保持注册顺序并按组聚合；`resolveTool` 对入口卡 id / 未知 id 回落默认工具。
- `media/core/context`：`addFiles` 按 filter 过滤并返回接收数；`current` 取首个文件；`useAsInput` 把结果转成 `File` 进入文件槽并成为当前文件；`emitResults` 的 replace/追加语义。
- `media/core/history`：`createHistoryStore` 上限 20、ts 单调、损坏数据降级为空。
- `commands`：`ui.hidden` + `ui.workspace` 的模块进入命令面板；仅 `ui.hidden` 的仍被排除。
- `host/registry`：图片 13 / 音频 10 / 视频 13 条工具均 `hidden` 且 `workspace` 正确；三张入口卡可见；`hostInvoke` 引导口径覆盖 `media.video.mute`。
- 回归：既有 299 用例不回退；ctest 227/227；build 门禁入口 ≤300KB。

---

## 6. 验收标准（AC）

| # | 标准 | 对应 |
|---|---|---|
| AC-1 | `/c/media` 只显示三张工坊卡（+ 核心 `media.image.inspect`）；首页「媒体」计数不含工具条目 | G1 |
| AC-2 | 命令面板搜任一媒体工具名可直达，落地后左侧导航高亮且对应工具已就绪 | G1/FR-3 |
| AC-3 | 在同一工坊内切换工具，文件槽内容保持；工具组件内不再出现文件选择框 | G4 |
| AC-4 | 任一工具产出的结果可在结果区下载、打包、继续处理；继续处理后文件槽出现该结果并成为当前文件 | G4 |
| AC-5 | vitest 全绿（299 + 新增 = 310）+ ctest 227/227 + vue-tsc + build 门禁全绿 | G5 |
| AC-6 | 文档同步：README、plan/04 §10/§14、本 spec 修订记录 | — |

---

## 7. 风险与对策

| 风险 | 对策 |
|---|---|
| Studio 壳重写面大，回归风险 | P0 批量运行逻辑原地保留，只替换导航/文件队列/结果区的 UI 归属；引擎零改动 |
| 工具组件懒加载切换时文件未就绪 | `watch(current, …, { immediate: true })`，并在脚本末尾注册以避开 TDZ |
| 入口体积增长 | 共享层仅被工作台 chunk 引用；`StudioShell` 随 Studio 懒加载 |
| `router.replace` 触发 ToolView 重置 | ToolView 仅重置通用表单态，不触碰工作台实例（实测复用同一实例） |
| 历史数据兼容 | KEY 与条目结构不变，仅实现收敛到工厂函数 |

---

## 8. 拍板结论（2026-12-18）

- 信息架构 = **方案 A**：分类页只保留三张工坊入口卡，工具卡隐藏但命令面板可搜到并直达。
- 范围 = **步骤 1–4 一次实施**（深链与分类页收敛、共享层、注册表驱动与壳重写、统一文件上下文）；步骤 5「功能补齐」不做。
- 导航按任务分组（§3.3）；不建 `box-media` 独立包；分层 = 纯 TS 内核 / 编排 / Vue。

## 8.1 实施记录（2026-12-18，一次实施完成）

- **共享层 `apps/web/src/media/`**：`core/{registry,context,download,zip,format,history}.ts`（纯 TS）+ `components/{StudioShell,FileSlot,ResultList}.vue` 与 `context-key.ts`。`image-studio/export-zip.ts` 与 `qr-studio/export.ts#downloadBlob` 改为兼容再导出；音频/视频历史 store 改为 `createHistoryStore` 薄封装（KEY 与条目结构不变）。
- **注册表驱动**：三族 `tools.ts` 为单一事实来源；`host/registry.ts` 由注册表生成工具条目（`ui.hidden: true`）+ 三张工坊入口卡（`ui.group: '工坊'`）；`media.video.mute` 补隐藏条目。`commands.ts` 口径改为「`ui.hidden` 且无 `ui.workspace` 才排除」，`BoxUi.hidden` 注释同步。
- **三个 Studio 壳重写**：统一为 `StudioShell`（左侧分组导航 + 文件槽 + 工具区 + 结果区）；P0 批量类工具保留内联面板与批量运行/取消/失败隔离，运行按钮移入参数区；当前工具由 `resolveTool(props.module.id)` 解析，导航 `router.replace('/t/<id>')`。
- **18 个工具组件接入统一文件槽**：删除各自的选择器与直下载，`inject` 文件上下文并 `watch(current, …, { immediate: true })`；产出统一 `emitResults`。三处「更多」拆平删除；视频 `PictureTab` 拆为 `CropTab` / `ResizeTab`，`MoreTab` 拆为 `ThumbnailsTab` / `SplitTab`。混音保留每轨独立选择器（多轨语义，不属于文件槽）。
- **验证**：vitest **310/310**（+11：`media-studio-shell.test.ts`，覆盖注册表分组/深链回落/上下文过滤与继续处理/历史工厂/命名与格式化；既有三处计数断言按注册表顺序更新，`commands.test.ts` 增隐藏工作台工具可搜用例）；vue-tsc 全绿；build 门禁全绿（入口 294.4KB ≤300KB，+3.9KB 来自入口内的三份注册表与 manifest 条目）；ctest **227/227**（核心零改动）。
- **浏览器冒烟（vite dev + IDE 内置浏览器）**：`/c/media` 仅三张工坊卡 + 核心「图片信息解析」；`/t/media.image.filter` 深链落地且左侧「滤镜」高亮；导航点击切换 URL 与工具；文件槽加入 `smoke.png` 后水印工具出预览画布；导出后结果区出现「下载 / 继续处理」；点「继续处理」结果成为当前文件，切到滤镜工具自动加载预览；视频 8 个工具、音频 4 个工具逐一切换无控制台告警；三张入口卡 id 均回落默认工具。
- **偏离与修正**：①冒烟发现窄屏（单列）下 `sticky` 导航会盖住工具区按钮 → 改为仅宽屏吸附；②入口体积由 290.5KB 升至 294.4KB（距上限 5.6KB），后续入口内新增元数据需先评估；③`buildModuleCommands` 的 `ui.hidden` 语义由「分类页与命令面板都不铺」收窄为「分类页不铺、带工作台的可搜」，属有意变更并已改注释与单测。
- **遗留（手测留用户）**：真实音视频文件的全链路处理（GIF/变速/分段切割等重编码路径）本次只做了 UI 切换冒烟；桌面壳 `desktop:dev` 未回归。

---

## 9. 评审记录与修订

| 日期 | 修订 | 说明 |
|---|---|---|
| 2026-12-18 | 初稿 → approved | 用户就信息架构与重构范围拍板（方案 A + 步骤 1–4），按既有分析结论起草；代码实况核对自 2026-12-18 工作区（HEAD `2971f0a9`） |
| 2026-12-18 | approved → implemented | 共享层 + 注册表驱动 + 壳重写 + 统一文件上下文一次实施完成（§8.1）；vitest 310/310、ctest 227/227、vue-tsc 与 build 门禁全绿（入口 294.4KB）；计数口径勘误：媒体宿主条目 35→39（工具 36 + 入口 3），初稿「32 条工具 / 图片 14」为笔误 |

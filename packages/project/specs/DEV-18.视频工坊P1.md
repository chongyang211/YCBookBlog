# 百宝箱 · DEV-18 视频工坊 P1 Spec

> 状态：`implemented`｜日期：2026-12-18｜阶段：V3-E（多媒体第五期）｜预估：2 周
> 上游：`plan/04.多媒体处理设计方案.md`（approved）§5.3 视频 P1 行 / §9 M5 / §10（重编 DEV-18）/ §13 Q3/Q4/Q7；DEV-16 已实施的 mediabunny 管线。
> 编号说明：plan/04 §10 原编 DEV-17，已被「图片与音频工坊 P1 重编 DEV-17」占用链推移；按「以排期时 specs/ 实际空缺为准」本 spec 取 **DEV-18**。
> 前置：DEV-13/14/16/17 均 implemented；mediabunny 1.66.8 已入库（懒加载 chunk 800.8KB）；audio-studio 已有 speed/pcm 引擎可复用。
> 约束：不改 C ABI；核心零改动（ctest 227/227 不回退）；懒加载不进入口；主 wasm ≤ 2MB；入口 JS ≤ 300KB；本地优先四条红线。

---

## 1. 目标与非目标

### 1.1 目标（业务口径来自 plan/04 §5.3 P1 行，不新增臆造）

| # | 目标 | 验收口径 |
|---|---|---|
| G1 | 画面裁剪/旋转/翻转：裁剪框（16:9/9:16/1:1/4:3/自由）+ 旋转 90°/180°/270° + 水平/垂直翻转；显示输出分辨率；重编码执行 | 输出分辨率 = 裁剪与旋转换算结果；预览与输出一致 |
| G2 | 分辨率/竖屏适配：缩放分辨率；「横转竖」三模式（模糊背景填充/纯色填充/裁切填满）；显示目标尺寸 | 三模式视觉正确；输出尺寸 = 目标设置 |
| G3 | 视频转 GIF：片段 + 帧率 5–25fps + 宽 ≤800 + 循环次数；显示预估体积并警告过大；输出 GIF | GIF 可正常播放；体积预估与实际偏差显示 |
| G4 | 视频变速：0.25×–4×，视频时间戳重排 + 音频同步变速（变调口径 UI 明示）；输出时长预估 | 2× 时输出时长减半、音画同步 |
| G5 | 视频水印：文字/图片水印（位置/大小/透明度/旋转），基于帧绘制；显示时间段 P2 不做 | 水印在每帧一致呈现；预览即所得 |
| G6 | 缩略图/雪碧图：按数量或时间间隔抽帧生成网格/雪碧图（JPEG/WebP/PNG），可选叠加时间戳；输出单图或 zip | 网格行列正确；时间戳与帧时刻一致 |
| G7 | 分段切割：按时长等分或按数量切分；同参数时优先关键帧重封装；批量导出 zip | 段数与时长正确；优先走极速（重封装）路径 |
| G8 | 工程门禁：vitest 全绿、ctest 227/227 不回退、build 门禁全绿（入口 ≤300KB、无重库进入口） | 同左 |

### 1.2 非目标（不在 DEV-18 实现）

- 片段拼接剪辑（简单多轨剪辑工作流）——P2；
- 动态 WebP 输出——P2；
- 水印显示时间段——P2；
- AVIF 视频编码、HEVC——不做（专利与体积）；
- 精确缩放 WASM 引擎、媒体 P2 项（动图拆合/相似图检测等）——重编 DEV-19；
- 核心层任何改动。

---

## 2. 现状与差距（2026-12-18 代码实况）

| 模块/层 | 现状 | DEV-18 动作 |
|---|---|---|
| video-studio engine | `engine/{types,capabilities,media-engine,probe,operations,filmstrip,frame-export,apeaks}.ts` + workers/media.worker | 新增 `transform.ts`（帧变换管线）/`gif.ts`/`spritesheet.ts`/`segments.ts`；`operations.ts` 增变速编排 |
| 工作台 | VideoStudio 六 tab（转换/裁剪/合并/压缩/截帧/去音轨） | 增「画面/GIF/变速/水印/更多」五 tab（Q 布局拍板），P1 交互为单文件交互 → 独立子组件懒加载（沿 DEV-17 模式） |
| 音频侧 | `audio-studio/engine/{speed,pcm}.ts` 已有变速/重采样/淡入淡出 | 复用：音频轨随视频变速走 `applySpeed` |
| 依赖 | mediabunny/lamejs/fflate/jsqr 已有 | 拟新增 **gifenc**（MIT，纯 JS GIF 量化/编码，约几十 KB 懒加载）——Q 拍板 |
| 回退引擎 | 无（能力徽标 + 换端提示口径） | 本 spec 给评估结论与建议（Q1 拍板），不集成 |

---

## 3. 总体设计（关键口径）

### 3.1 目录结构（新增标 ★）

```text
frontend/apps/web/src/workspaces/video-studio/
├─ engine/
│  ├─ transform.ts      # ★ 帧变换管线：planTransform 纯函数（裁剪/旋转/缩放/竖屏三模式/水印布局）+ 逐帧绘制
│  ├─ gif.ts            # ★ GIF 编码编排（帧抽取间隔 + gifenc 量化 + 循环）
│  ├─ spritesheet.ts    # ★ 雪碧图网格布局纯函数（行列/间隔/时间戳标注）
│  ├─ segments.ts       # ★ 分段切割计划纯函数（等分/按数量/关键帧对齐口径）
│  └─ speed-video.ts    # ★ 视频变速编排（时间戳缩放 + 音频 applySpeed）
└─ tabs/                # ★ 画面/GIF/变速/水印/更多 五个独立子组件（懒加载）
```

### 3.2 关键技术口径

- **帧变换管线（G1/G2/G5 共用）**：mediabunny `VideoSampleSink` 逐帧解码 → canvas 绘制变换 → `VideoSampleSource` 重编码 + 音频轨 copy（或随变速重采样）。`planTransform(srcW, srcH, params)` 纯函数输出 {outW, outH, 步骤}，单测可测；横转竖模糊背景 = 背景层 `ctx.filter = 'blur(Npx)'` 放大铺满 + 前景层 contain 居中；纯色填充/裁切填满同 canvas 口径。全程重编码（旋转不做容器 metadata 捷径，保证跨播放器一致）。
- **GIF（G3）**：trim 区间内按 fps 间隔 `canvasesAtTimestamps` 抽帧 → gifenc `quantize + applyPalette`（每帧或全局调色板，起步用全局）→ GIF 字节；预估体积 = 帧数 × 宽 × 高 × 约 0.5Byte 经验口径，超 20MB 警告；循环次数写入 netscape 扩展（gifenc 支持）。
- **变速（G4）**：视频帧管线中每帧 timestamp × (1/rate) 后喂 `VideoSampleSource`（帧率不变、时长变 1/rate）；音频解码后走 `applySpeed`（重采样变调，口径 UI 明示）；输出时长 = 原 / rate。
- **雪碧图（G6）**：按数量 N 或间隔 s 生成时刻表 → `canvasesAtTimestamps` → 网格布局纯函数（列数固定/自适应、间隔、边距、可选时间戳文字叠加，格式 `mm:ss`）→ 单画布导出 PNG/JPEG/WebP，或逐帧 PNG 打包 zip。
- **分段切割（G7）**：`planSegments(duration, mode, value)` 纯函数 → 每段走 DEV-16 trim fast 路径（关键帧对齐重封装，提示实际起止）；任一段失败隔离并继续；批量 zip。仅当用户要求帧精确时回退重编码档（UI 可选）。
- **回退引擎（Q3/Q4，评估结论）**：本 spec 建议**不集成** ffmpeg.wasm/libav.js——①体积：ffmpeg.wasm core ~31MB、libav.js 裁剪仍 1.5–3MB，且需独立 worker 与许可登记；②覆盖：P1 帧管线走 WebCodecs（Chromium/Edge 全量，Safari 16.4+ 大部分，Firefox VideoDecoder 可用/ AudioDecoder 缺失仅影响音轨转码）；③现有降级口径（能力徽标 + 换端提示）已覆盖不可用场景；④集成复杂度高（API spike、内存、线程模型），应单独立项评审。待用户拍板。

### 3.3 manifest 条目（新增）

| 模块 id | 标题 | `ui.workspace` | 备注 |
|---|---|---|---|
| `media.video.crop` | 画面裁剪旋转 | `video-studio` | 裁剪/旋转/翻转（G1） |
| `media.video.resize` | 分辨率与竖屏适配 | `video-studio` | 缩放 + 横转竖三模式（G2） |
| `media.video.gif` | 视频转 GIF | `video-studio` | gifenc（G3） |
| `media.video.speed` | 视频变速 | `video-studio` | 变调口径（G4） |
| `media.video.watermark` | 视频水印 | `video-studio` | 文字/Logo（G5） |
| `media.video.thumbnails` | 缩略图雪碧图 | `video-studio` | 网格/单图/zip（G6） |
| `media.video.split` | 视频分段切割 | `video-studio` | 重封装优先（G7） |

> hostInvoke 对上述 id 沿用媒体口径：抛引导错误（文件输入在工作台承载）。

---

## 4. 功能需求（FR）

| FR | 需求 | 关联 |
|---|---|---|
| FR-1 | 裁剪框（比例预设+自由）+ 旋转/翻转；planTransform 纯函数换算输出分辨率；帧管线重编码 | G1 |
| FR-2 | 分辨率缩放 + 横转竖三模式（模糊背景/纯色/裁切填满）+ 目标尺寸显示 | G2 |
| FR-3 | GIF：片段/fps 5–25/宽 ≤800/循环；预估体积 + 超限警告；gifenc 编码 | G3 |
| FR-4 | 变速 0.25–4×：时间戳缩放 + 音频 applySpeed；时长预估；音画同步 | G4 |
| FR-5 | 水印：文字/Logo，位置/大小/透明度/旋转，逐帧一致（复用 DEV-17 watermark 绘制内核） | G5 |
| FR-6 | 雪碧图：按数量/间隔抽帧 + 网格布局 + 时间戳叠加 + 单图或 zip | G6 |
| FR-7 | 分段切割：等分/按数量 + 关键帧重封装优先 + 失败隔离 + zip | G7 |
| FR-8 | manifest 七条（§3.3）+ hostInvoke 引导；单测覆盖全部纯函数（transform 换算/gif 时刻表与体积预估/雪碧图布局/分段计划/变速时长）；build 门禁全绿 | G8 |

---

## 5. 测试点（Vitest，纯函数优先；帧管线 mock VideoSampleSink）

- transform：裁剪+旋转的输出尺寸换算（90°/270° 宽高互换）、三模式 padding 几何、水印层布局。
- gif：时刻表生成（trim+fps 去重）、体积预估公式、循环参数传递（gifenc 调用 mock）。
- spritesheet：网格行列与画布尺寸（含间隔/边距）、时间戳格式化、时刻表与帧一一对应。
- segments：等分余数段（末段较短）、按数量切分、关键帧对齐起点修正口径（复用 DEV-16 actualStart 语义）。
- speed-video：时长换算、音频重采样长度、0.25/4 边界、音画对齐（timestamp 缩放断言）。
- manifest/接线：七条新模块、workspace 路由、hostInvoke 引导。
- 回归：既有 275 用例不回退；ctest 227/227。

---

## 6. 验收标准（AC）

| # | 标准 | 对应 |
|---|---|---|
| AC-1 | vitest 全绿（275 + 新增）+ ctest 227/227 + build 门禁全绿（入口 ≤300KB） | G8/FR-8 |
| AC-2 | 视频 P1 七项在工作台可用：画面/GIF/变速/水印/雪碧图/分段切割产出正确 | G1..G7 |
| AC-3 | GIF 在浏览器可播放且循环参数生效（手测）；变速输出音画同步（手测） | G3/G4 |
| AC-4 | 分段切割默认走重封装（日志/耗时口径可辨），失败段隔离不阻塞 | G7 |
| AC-5 | 文档同步：README、plan/04 §9/§10 实施状态、本 spec 修订记录 | — |

---

## 7. 风险与对策

| 风险 | 对策 |
|---|---|
| 帧管线全量重编码慢/内存高（长视频） | 沿用上限（≤1GB/2h、移动 ≤800MB）；逐帧流式不攒帧；进度与取消全程可用；UI 注明「重编码，耗时与分辨率成正比」 |
| VideoSampleSource 时间戳缩放语义不确定 | 批一先做 API spike（读 mediabunny d.ts 验证 add(timestamp) 语义）再实现；单测锁行为 |
| GIF 大体积/量化慢 | 宽 ≤800、fps ≤25、时长建议 ≤30s；体积预估前置警告；全局调色板起步 |
| gifenc 新依赖 | MIT、纯 JS、懒加载独立 chunk；NOTICE 登记；Q 拍板后才引入 |
| 分段切割段间音画错位（关键帧对齐） | 沿用 DEV-16 actualStart 提示口径；UI 明示「极速模式起点对齐到关键帧」 |
| 水印逐帧绘制性能 | 水印层预渲染到离屏 canvas，逐帧 drawImage 一次合成 |

---

## 8. 待确认事项（评审拍板）

| # | 事项 | 建议口径 | 影响 |
|---|---|---|---|
| Q1 | WASM 回退引擎（plan/04 §13 Q4） | **本 spec 不集成** ffmpeg.wasm/libav.js，维持能力徽标+换端提示；回退引擎单独立项评审（API spike + 体积门禁后再拍板选型） | 范围 |
| Q2 | gifenc 引入 | 引入 gifenc（MIT，懒加载）作为 GIF 编码器；不引入则 GIF 目标砍掉 | 依赖/范围 |
| Q3 | tab 布局 | VideoStudio 增五 tab：画面（裁剪/旋转/竖屏合一）/GIF/变速/水印/更多（雪碧图·分段切割收纳） | UI |
| Q4 | manifest 单列 | 七条全部单列（沿 DEV-17 口径） | manifest |
| Q5 | 帧管线输入上限 | 沿用视频单文件 ≤1GB/2h、移动 ≤800MB；重编码输出时长上限同源 | 稳定性 |
| Q6 | GIF 上限 | 宽 ≤800、fps 5–25（默认 10）、时长 ≤60s、预估 >20MB 警告仍可执行 | G3 |
| Q7 | 变速口径 | 仅「变速变调」（视频时间戳重排 + 音频重采样）；不变调 P2 | G4 |
| Q8 | 雪碧图上限 | 单图 ≤ 8192px 任一边、帧数 ≤ 100；时间戳叠加可选 | G6 |
| Q9 | 分段切割口径 | 默认极速（关键帧重封装、起点对齐提示）；精确重编码为可选项；段数 ≤ 20 | G7 |
| Q10 | 批次拆分 | 批一 = 帧变换管线（transform + crop/resize/watermark 编排）+ 单测；批二 = GIF/变速/雪碧图/分段引擎 + 单测；批三 = 工作台五 tab/manifest/接线/收尾 | 排期 |

---

## 8.1 拍板结论（2026-12-18，用户「继续」按建议口径拍板，沿 DEV-13/14/16/17 先例）
- Q1 = 建议口径：**本 spec 不集成** ffmpeg.wasm/libav.js 回退引擎，维持能力徽标+换端提示；回退引擎单独立项评审（API spike + 体积门禁后再拍板选型）。
- Q2 = 建议口径：引入 gifenc（MIT，懒加载独立 chunk）作为 GIF 编码器，NOTICE 登记。
- Q3 = 建议口径：VideoStudio 增五 tab：画面（裁剪/旋转/竖屏合一）/GIF/变速/水印/更多（雪碧图·分段切割收纳）。
- Q4 = 建议口径：manifest 七条全部单列（media.video.{crop,resize,gif,speed,watermark,thumbnails,split}）。
- Q5 = 建议口径：帧管线输入沿用视频单文件 ≤1GB/2h、移动 ≤800MB；重编码输出时长上限同源。
- Q6 = 建议口径：GIF 宽 ≤800、fps 5–25（默认 10）、时长 ≤60s、预估 >20MB 警告仍可执行。
- Q7 = 建议口径：变速仅「变速变调」（视频时间戳重排 + 音频重采样）；不变调 P2。
- Q8 = 建议口径：雪碧图单图 ≤8192px 任一边、帧数 ≤100；时间戳叠加可选。
- Q9 = 建议口径：分段切割默认极速（关键帧重封装、起点对齐提示），精确重编码可选；段数 ≤20。
- Q10 = 建议口径：批一 = 帧变换管线 + 单测；批二 = GIF/变速/雪碧图/分段引擎 + 单测；批三 = 工作台五 tab/manifest/接线/收尾。

## 8.2 实施记录（2026-12-18，三批完成）

- **批一（帧变换管线）**：`engine/transform.ts`——`normCrop`/`planTransform`/`drawTransformed`/`drawWatermarkLayer`（复用 DEV-17 watermark `anchorPosition`/`tilePositions`）纯函数 + `runVideoTransform` 编排（VideoSampleSink 逐帧 → canvas 变换 → VideoSampleSource 重编码；音频逐包拷贝 `EncodedPacketSink→EncodedAudioPacketSource`）。绘制统一走 `VideoSample.toCanvasImageSource()`（VideoSample 本体非合法 CanvasImageSource）。
- **批二（四引擎）**：`engine/gif.ts`（gifenc 全局调色板：首帧 quantize + 全帧 applyPalette，`gifTimestamps/gifDelayMs/gifSize/gifEstimateBytes` 纯函数；>20MB 实际体积警告）、`engine/speed-video.ts`（视频 timestamp/duration ÷ rate 重编码 + `StreamingResampler` 流式线性插值重采样分块重编码音频，跨块 prev 帧无缝）、`engine/spritesheet.ts`（`spritesheetLayout` ≤8192 钳制 + `mmss` 时间戳叠加 + perFrame 逐帧 PNG）、`engine/segments.ts`（`segmentRanges` 等分/段长 + 碎尾段并入 + 复用 runTrimOp fast/precise，≤20 段失败隔离）。
- **批三（工作台/接线）**：`video-studio/tabs/` 五个自包含懒加载子组件（Picture/Gif/Speed/Watermark/More，共享 `tabs/common.ts` + `tab.css`），VideoStudio 增五 tab + `isP1Tab` 整块渲染分支；manifest 七条单列（video 模块 5→12，media 总 23→30）；hostInvoke 七 id 引导视频工坊；NOTICE.md 登记 gifenc 1.0.3（MIT）；`src/types/gifenc.d.ts` 手写类型（包不带 d.ts）。
- **偏离记录**：①变速音频未复用 audio-studio `applySpeed`（整轨缓存式，2h 立体声 f32 约 2.7GB 不可行）→ 自实现 `StreamingResampler` 流式重采样，变调口径不变（FR-4 达成，实现路径偏离，plan §10 已登记）；②GIF 体积预估按 spec §3.2 口径（帧数×宽×高×0.5Byte）前置展示，完成后显示实际偏差（G3）；③雪碧图时间戳叠加 mm:ss（≥1h 进位 h:mm:ss）。
- **验证**：vitest 299/299（新增 24 例：transform 6 + gif/sprite/segments/speed/ratio 18）、ctest 227/227（core 零改动）、build 门禁全绿（入口 290.5KB ≤300KB；GifTab chunk 13.5KB 含 gifenc 独立分包）；vue-tsc 全绿。手测留用户：GIF 浏览器播放与循环、变速音画同步、分段 actualStart 提示、水印预览真机。

## 9. 评审记录与修订

| 日期 | 修订 | 说明 |
|---|---|---|
| 2026-12-18 | 初稿（draft） | 按 plan/04 §5.3 P1 行 + §9 M5 + §10（重编 DEV-18）起草；代码实况核对自 2026-12-18 工作区：video-studio 六 op 引擎齐（DEV-16）、帧管线尚未实现、gifenc 未引入、无回退引擎 |
| 2026-12-18 | draft → approved | §8 Q1–Q10 全部按建议口径拍板（见 §8.1），无文本改动 |
| 2026-12-18 | approved → implemented | 三批实施完成（§8.2）；vitest 299/299 + ctest 227/227 + build 门禁全绿（入口 290.5KB）；偏离：变速音频改流式重采样（audio-studio applySpeed 不适用长视频） |

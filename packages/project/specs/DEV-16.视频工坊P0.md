# 百宝箱 · DEV-16 视频工坊 P0 Spec

> 状态：`implemented`（批一、批二均已实施 2026-12-18）｜日期：2026-12-18｜阶段：V3-C（多媒体第三期）｜预估：2–2.5 周
> 上游：`plan/04.多媒体处理设计方案.md`（approved）§3.4 视频方案对比 / §3.5 大文件与内存 / §3.6 取消与进度 / §4 总体架构 / §5.3 视频工坊 / §6.2/§6.5 UI·UX / §8 选型 / §9 分期 M3 / §10 spec 拆分；`plan/01` HostBridge、manifest v2。
> 编号说明：plan/04 §10 原把视频工坊编为 DEV-15，该编号已被 `specs/DEV-15.工具收敛与新增.md` 占用；按「以排期时 specs/ 实际空缺为准」本 spec 取 **DEV-16**。plan/04 §10 后续的 DEV-16（图片音频 P1）/DEV-17（视频 P1 回退）排期时再顺延重编。
> 前置：DEV-13（image-studio 引擎/宿主模块/批量 zip）、DEV-14（audio-studio 引擎/波形/五 op）均已 implemented。
> 约束：不改 C ABI；核心零改动（视频全部在宿主 TS 层）；主 wasm ≤ 2MB 不回涨；入口 JS ≤ 300KB；mediabunny 等重库独立懒加载 chunk 并登记 `NOTICE.md`；本地优先四条红线（无网络请求、不落盘、元数据不入库）。

---

## 1. 目标与非目标

### 1.1 目标（业务口径来自 plan/04 §5.3 P0 行，不新增臆造）

| # | 目标 | 验收口径 |
|---|---|---|
| G1 | 视频引擎：mediabunny（懒加载）承载容器读写/转封装/重编码编排；重编码走 WebCodecs `VideoEncoder`（内核实测支持才启用）；能力探针三态 + 富能力对象 | 探针分档正确；不支持环境显式降级不静默 |
| G2 | P0 六操作：格式/容器转换（转封装优先，秒级）、裁剪（极速=关键帧对齐重封装 / 精确=重编码）、合并（参数一致性检查→无损拼接或统一重编码）、压缩（分辨率/帧率/编码/质量或目标大小）、截帧导出（PNG/JPEG/WebP）、去除音轨 | 每个操作工作台可用、参数校验完整；1080p/1 分钟 MP4 无损裁剪/去音轨 ≤ 2s（桌面参考机，plan/04 §11.3） |
| G3 | 提取音频升级（DEV-14 延后项回补）：`media.audio.extract` 改走 mediabunny 主路径；AAC 源 → M4A 无损直通（remux 不解码）；OGG(Opus)/AAC 编码在 `AudioEncoder.isConfigSupported` 时启用；audio-studio 与 video-studio 共用 | AAC MP4 → M4A 秒级完成且「⚡ 无损极速提取」徽标生效；不改变 audio-studio 既有五 op 行为 |
| G4 | 视频预览与时间线：`<video>` 原生预览 + 胶片条缩略图（渐进抽帧）+ 音频波形 + 入/出点（0.01s）+ 播放控制（循环选区） | 胶片条渐进出现不阻塞主流程；选区交互与 audio-studio 同款 |
| G5 | 工作台 `video-studio`：拖放/队列、操作 tab、参数检查器、结果卡片（前后体积/时长/分辨率/码率）、移动端适配、能力徽标、本地处理徽标 | 桌面 1440×900 与移动 390×844 主流程可完成 |
| G6 | 批量队列与导出：多文件队列、失败隔离、重试、取消、逐个导出 + zip（复用 DEV-13 export-zip） | 取消 ≤ 500ms 生效；单条失败不影响其余 |
| G7 | 历史/预设：`tb.videostudio.history` ≤ 20 条仅元信息（第 9 个 data key）；内置压缩预设（如 1080p/720p） | 刷新后保留；不持久化媒体内容 |
| G8 | 隐私与合规：全程本机处理无外发请求；mediabunny（MPL-2.0）登记 `NOTICE.md` | 网络面板 0 外发；NOTICE 完整 |

### 1.2 非目标（不在 DEV-16 实现）

- 视频 P1：画面裁剪/旋转/翻转、分辨率/竖屏适配（横转竖）、转 GIF、变速、水印、缩略图/雪碧图、分段切割（plan/04 §10 DEV-17 范围，排期时重编号）；
- 片段拼接剪辑（多轨/转场）——明确不做，引导不做（plan/04 §5.3 P2 行口径）；
- WASM 回退引擎（libav.js / ffmpeg.wasm）——P0 允许显式降级提示（plan/04 §13-Q7 已拍板）；
- 动态码率两遍编码、保持音高的音频变速；
- HEVC/AV1 解码或编码——仅在内核实测支持时自然可用，不额外引入 WASM 编码器；
- 核心层任何改动（视频解析/封装零 C++ 参与）。

---

## 2. 现状与差距（2026-12-18 代码实况）

| 模块/层 | 现状 | DEV-16 动作 |
|---|---|---|
| 引擎落位 | 无 box-media 独立包（DEV-13/14 偏离先例）；引擎在 `apps/web/src/workspaces/<name>/engine/` | 新增 `workspaces/video-studio/engine/`（同模式；包化延后不变） |
| mediabunny | 未安装、未登记 | 安装 + NOTICE 登记 + 动态 import 懒加载独立 chunk |
| media.worker.ts | 不存在（DEV-14 拍板：主线程管线，Worker 化延后随视频） | 视频任务引入 Worker（见 §8-Q4）：重编码/抽帧解码进 Worker；纯 remux 轻任务可主线程直调 |
| WebCodecs | 未使用 | `VideoEncoder`/`VideoDecoder` 经 mediabunny 内部使用；探针实测 `isConfigSupported` |
| 视频模块清单 | 无 `media.video.*` | 新增 6 条宿主模块（§3.5 表） |
| `media.audio.extract` | 主线程 decodeAudioData 路径，仅 mp3/wav 输出 | 升级 mediabunny 主路径 + M4A 直通 + OGG/AAC（§1.1 G3） |
| 工作台 | 无 `video-studio` | 新增 VideoStudio.vue（懒加载）+ video-studio/ 子模块 |
| 时间线组件 | WaveformCanvas/TransportBar 在 audio-studio 下 | 复用波形/选区/播放组件；新增胶片条 Filmstrip 组件 |
| 探针 | media.image / media.audio 已有 | 新增 `media.video` 探针 |
| data-keys | 8 个 tb.* | 登记第 9 个 `tb.videostudio.history` |
| 示例素材 | 示例图/示例音频脚本合成已有 | 示例视频脚本合成方式待拍板（§8-Q8） |

---

## 3. 总体设计

### 3.1 目录结构（新增/改动标 ★）

```text
frontend/apps/web/src/
├─ workers/media.worker.ts            # ★ 新建：视频重编码/抽帧解码任务（offscreen 编排）
├─ workspaces/
│  ├─ VideoStudio.vue                 # ★ 视频工坊工作台（defineAsyncComponent 懒加载）
│  ├─ video-studio/
│  │  ├─ engine/
│  │  │  ├─ types.ts                  # ★ op/参数契约/上限常量/输出命名
│  │  │  ├─ capabilities.ts           # ★ 富能力探测（容器支持×编码器实测）
│  │  │  ├─ media-engine.ts           # ★ mediabunny 懒加载单例 + Input/Output/Conversion 封装
│  │  │  ├─ probe.ts                  # ★ 头部快扫：容器/编码/分辨率/时长/轨信息（供队列卡）
│  │  │  ├─ operations.ts             # ★ 六 op 校验与编排（转封装/裁剪/合并/压缩/截帧/去音轨）
│  │  │  ├─ filmstrip.ts              # ★ 胶片条：按间隔抽帧解码 → 缩略图（渐进批次）
│  │  │  └─ frame-export.ts           # ★ 截帧：定位帧 → canvas → PNG/JPEG/WebP
│  │  ├─ Filmstrip.vue                # ★ 胶片条组件（渐进加载 + 时间刻度）
│  │  ├─ VideoTimeline.vue            # ★ 时间线：胶片条 + 波形（复用）+ 入/出点 + 播放头
│  │  └─ store.ts                     # ★ tb.videostudio.history ≤20
│  └─ audio-studio/
│     └─ engine/extract.ts            # ★ extract 升级：mediabunny 主路径（M4A 直通/OGG·AAC）
├─ media/host-registry.ts             # ★ 新增 media.video.* 六条 + extract 行为升级说明
├─ capabilities.ts                    # ★ media.video 探针
├─ settings/data-keys.ts              # ★ 第 9 key
└─ registry/workspaces-register.ts    # ★ 注册 video-studio

frontend/NOTICE.md                    # ★ mediabunny（MPL-2.0）登记
```

> mediabunny 具体 API（Input/Output/Conversion/CanvasSink 等命名与能力）实施前以其官方文档为准核对，本 spec 只约束行为口径，不锁 API 细节。

### 3.2 能力探针与降级矩阵

```ts
video: {
  webCodecsVideo: boolean       // VideoDecoder/VideoEncoder 存在
  encode: string[]              // 实测 isConfigSupported：'avc'|'vp9'|'vp8'|'av1'（子集）
  containers: string[]          // mediabunny 声明 ∩ 实际（'mp4'|'webm'|'mov'|'mkv'）
  decode: string[]              // 实测可解的编码（驱动差异大，失败即报错）
  workerReady: boolean
}
```

| 环境 | 可用操作 | 禁用操作（UI 禁用 + 原因提示） |
|---|---|---|
| WebCodecs + Worker 全可用 | 全部六 op + 重编码 | 无 |
| 无 WebCodecs（VideoEncoder 缺） | 转封装/去音轨/截帧（Canvas 抓帧）/提取音频直通；裁剪仅极速模式 | 压缩、精确裁剪、合并的统一重编码档、非直通转换——文案「当前环境不支持重编码」 |
| 无 Worker | 全部降主线程（大文件提示卡顿风险） | 无（体验降级） |
| mediabunny 不认的容器/编码 | 报 `UNSUPPORTED_INPUT` 中文报错 | — |

### 3.3 六操作行为口径（对齐 plan/04 §5.3 P0 行）

| 模块 id | 操作 | 行为要点 | 参数（默认） |
|---|---|---|---|
| `media.video.convert` | 格式/容器转换 | 目标容器支持源编码 → 转封装（秒级）；不支持或用户改编码参数 → 重编码（编码器按探针实测清单选）；UI 标注两种模式耗时差异 | `format: 'mp4'`（mp4/webm/mkv/mov）、`videoCodec: 'keep'`（keep/avc/vp9/vp8/av1）、`audio: 'keep'`（keep/aac/opus/none）、`videoBitrate?`、`audioBitrate?` |
| `media.video.trim` | 裁剪 | 极速=入点对齐前一关键帧重封装（提示实际起止偏移）；精确=重编码帧精确；选区预览循环播放 | `start`、`end`（秒，0.01 精度）、`mode: 'fast'`（fast/precise）、`format: 'keep'`、编码参数同 convert |
| `media.video.merge` | 合并 | 先一致性检查（容器/视频编码/分辨率/fps/音轨参数）；全一致 → 无损拼接；不一致 → 列出差异项 + 引导「统一重编码」（目标分辨率/fps/编码/码率） | `items[]`（≤10 段）、`unify: false`（false=要求一致，true=统一重编码）、目标参数 |
| `media.video.compress` | 压缩 | 分辨率（保持/1080p/720p/480p）、帧率（保持/60/30/24）、编码（探针清单）、质量档位或目标码率；目标大小模式：`目标码率 = 目标大小×8/时长 − 音频码率`，标注单遍估算误差 | `resolution: 'keep'`、`fps: 0`（0=保持）、`videoCodec: 'avc'`、`targetMode: 'quality'`（quality/bitrate/size）、`quality: 70` / `targetBitrate` / `targetSizeMB`、`audio: 'keep'`（keep/aac/opus/none） |
| `media.video.frame` | 截帧/封面 | 时间线定位（逐帧微调）→ 抓帧导出 PNG/JPEG/WebP；尺寸可选（原尺寸/720p 宽）；可作为 P1 批量抽帧基础 | `time`（秒）、`format: 'png'`（png/jpeg/webp）、`jpegQuality: 90`、`scale: 'keep'`（keep/720p） |
| `media.video.mute` | 去除音轨 | 重封装去音轨（不重编码，秒级）；输出容器同源或指定 | `format: 'keep'` |

**参数校验**：start < end ≤ duration；merge 段数/单段上限；目标大小 ≥ 合理下限（按最低码率估算，低于则拒绝并说明）；重编码参数与探针清单不符 → `UNSUPPORTED_CONFIG`。

### 3.4 Worker 与进度/取消

- **Worker 分派**：重编码/压缩/合并统一档/胶片条抽帧 → `media.worker.ts`；纯转封装/去音轨/截帧/音频直通 → 主线程直调（mediabunny 异步管线本身不阻塞）。
- **进度**：阶段化（解析 → 解码/转码 → 封装），按已处理时长/总时长推进；合并按段推进。
- **取消**：主线程任务 AbortSignal（mediabunny 支持中断信号，实施时核对 API）；Worker 任务协作检查点 + terminate 强制兜底（同 DEV-13 契约）。
- **内存**：解码帧（VideoFrame）用完即 `close()`；流式写出（mediabunny 逐 sample 写入），不驻留整段解码结果。

### 3.5 manifest 条目

| 模块 id | 标题 | `ui.workspace` | 备注 |
|---|---|---|---|
| `media.video.convert` | 视频格式转换 | `video-studio` | 转封装优先 |
| `media.video.trim` | 视频裁剪 | `video-studio` | 极速/精确双模式 |
| `media.video.merge` | 视频合并 | `video-studio` | 多输入 |
| `media.video.compress` | 视频压缩 | `video-studio` | 含目标大小模式 |
| `media.video.frame` | 视频截帧 | `video-studio` | PNG/JPEG/WebP |
| `media.video.mute` | 去除音轨 | `video-studio` | 不单列按钮则内嵌 convert 参数（见 §8-Q1） |

> hostInvoke 对 media.video.* 沿用 DEV-13 口径：卡片表单无法承载文件输入，抛引导错误，入口在工作台。

### 3.6 提取音频升级（G3 详设）

- `audio-studio/engine/extract.ts`：新 mediabunny 主路径（Worker 或主线程按任务大小分派）——解复用音轨不解码视频；AAC 源 + M4A 输出 + 无片段处理 → remux 直通并显示「⚡ 无损极速提取」；需要 PCM 处理（片段裁剪/重采样）→ 解码音轨 → 沿用既有 PCM/编码管线（WAV/MP3 不变）；`AudioEncoder.isConfigSupported(opus/aac)` 通过时新增 OGG/M4A 编码输出。
- 既有 decodeAudioData 路径保留为兜底（无 mediabunny 加载失败/容器不支持时），行为与 DEV-14 一致。

---

## 4. 功能需求（FR）

| FR | 需求 | 关联 |
|---|---|---|
| FR-1 | mediabunny 懒加载：动态 import 独立 chunk、不进入口静态依赖；MPL-2.0 登记 NOTICE（许可证/来源/源码获取） | G1/G8 |
| FR-2 | 能力探针 `media.video` 三态 + 富能力对象（§3.2）；降级矩阵逐格生效；不支持操作禁用 + 中文原因 | G1 |
| FR-3 | 转换：目标容器不支持源编码自动转重编码并提示；转封装路径零解码（秒级验收） | G2 |
| FR-4 | 裁剪：极速模式入点对齐关键帧并显示实际起止偏移；精确模式帧精确；选区循环预览 | G2 |
| FR-5 | 合并：一致性检查逐项列出差异；无损拼接与统一重编码两档；失败段隔离 | G2 |
| FR-6 | 压缩：分辨率/帧率/编码/质量或目标大小；目标大小估算公式展示；预估与实际对比 | G2 |
| FR-7 | 截帧：逐帧微调定位；PNG 无损/JPEG 质量/WebP；尺寸档位 | G2 |
| FR-8 | 去音轨：重封装秒级完成；输出容器可选 | G2 |
| FR-9 | 提取音频升级：M4A 直通 + 无损徽标 + OGG/AAC（实测可用时）；audio-studio 既有行为不回退 | G3 |
| FR-10 | 时间线：胶片条渐进抽帧（不阻塞）、波形（复用）、入/出点 0.01s、循环选区、逐帧微调 | G4 |
| FR-11 | 工作台 UI：队列（头部快扫信息卡）、操作 tab、参数检查器、结果卡片、移动端布局、快捷键（空格/I/O/⌘Enter）、可访问性 | G5 |
| FR-12 | 批量队列：失败隔离、重试、取消 ≤500ms（Worker terminate 兜底）、导出 + zip 复用 | G6 |
| FR-13 | 历史与预设：`tb.videostudio.history` ≤20 条仅元信息；压缩内置预设；data-keys 第 9 key 登记 | G7 |
| FR-14 | 隐私合规：全程无外发请求；进度/取消/内存口径 §3.4；VideoFrame/AudioData 用完关闭 | G8 |
| FR-15 | 工程门禁：核心零改动（ctest 227/227 不回退）；前端单测覆盖 op 校验/探针/降级矩阵/时间线/历史；build 门禁全绿（入口 ≤300KB、mediabunny chunk 体积报告） | G1 |

---

## 5. 测试点

### 5.1 前端单测（Vitest，WebCodecs/mediabunny 全部 mock）

- op 参数校验边界（start≥end、end>duration、merge 段数超限、目标大小低于下限、UNSUPPORTED_CONFIG）。
- 探针与降级矩阵：mock 四种环境组合 → 各 op 可用/禁用断言。
- 目标码率公式：目标大小×8/时长−音频码率（手算对拍；下限钳制）。
- 转换决策：源编码在目标容器支持表内 → remux；否则 → 重编码（决策纯函数 mock 对拍）。
- 胶片条：抽帧间隔计算、渐进批次事件、取消清理。
- 历史 store：≤20 条、lastTs 单调、仅元信息。
- manifest/探针/data-keys 注册断言。
- extract 升级回归：mock AAC 源直通分支、OGG/AAC 能力分支、兜底路径不回退。

### 5.2 核心回归

- ctest 227/227 不回退（核心零改动）。

### 5.3 浏览器冒烟（手测，留用户）

- 拖入 MP4/MOV/WebM/MKV：信息卡/能力徽标/胶片条渐进。
- 转换 MP4→WebM（重编码）与 MP4→MOV（转封装秒级）；裁剪极速（关键帧偏移提示）与精确；合并同参数无损 + 不一致引导；压缩 720p 目标大小模式；截帧 PNG/JPEG；去音轨秒级；提取音频 M4A 直通徽标。
- 批量 3 条：失败隔离/取消/zip；移动端 390×844；网络面板 0 外发；控制台 0 异常。

---

## 6. 验收标准（AC）

| # | 标准 | 对应 |
|---|---|---|
| AC-1 | vitest 全绿 + ctest 227/227 不回退 + build 门禁全绿（入口 ≤300KB；mediabunny 独立 chunk 不进入口静态依赖） | FR-15 |
| AC-2 | 六操作在支持环境全部可用，参数校验/中文报错完整；降级环境禁用态与文案正确 | G2/FR-2..FR-8 |
| AC-3 | 1080p/1 分钟 MP4 无损裁剪与去音轨 ≤2s（桌面参考机实测记录）；转封装秒级 | G2 |
| AC-4 | 提取音频：AAC MP4 → M4A 直通生效 + 无损徽标；audio-studio 五 op 既有单测全绿不回退 | G3/FR-9 |
| AC-5 | 时间线胶片条渐进、选区/循环/逐帧交互符合 §3.3 | G4/FR-10 |
| AC-6 | 批量：失败隔离、取消 ≤500ms、zip 导出可用 | G6/FR-12 |
| AC-7 | 隐私：全程 0 外发；NOTICE 登记完整；VideoFrame/临时资源无泄漏（重复 5 次内存不持续涨） | G8/FR-14 |
| AC-8 | 历史/预设可用且不持久化媒体内容；data-keys 9 个同步（设置页 key 数断言更新） | G7/FR-13 |
| AC-9 | 文档同步：README、plan/04 §9/§10 实施状态与编号重编、本 spec 修订记录 | — |

---

## 7. 风险与对策

| 风险 | 对策 |
|---|---|
| WebCodecs/编码器内核差异大（Safari 保守、驱动相关） | 探针实测清单 + 禁用态文案；不承诺跨端逐字节一致（plan/04 R11 口径） |
| mediabunny API 与本 spec 假设偏差 | spec 只锁行为口径；批一第一步先做「API 核对 spike」（半天），偏差回写本 spec |
| 重编码长任务卡主线程 | 重编码/抽帧进 Worker（§8-Q4 拍板执行）；进度阶段化；terminate 兜底 |
| 大文件内存（1GB 视频解码帧） | 流式 sample 写出、帧用完即 close；输入上限（§8-Q2）；移动端默认低并发 |
| 胶片条抽帧成本 | 间隔自适应（目标 ≤30 张）、渐进批次、取消即停 |
| MPL-2.0 合规 | 文件级隔离（独立 npm 包 + 懒加载 chunk）、NOTICE 登记源码获取说明 |
| 目标大小估算误差 | 标注「预估」；运行后显示实际值与偏差 |
| 示例视频版权 | 脚本合成（Canvas + MediaRecorder 生成 WebM，脚本入库）或延后（§8-Q8） |

---

## 8. 待确认事项（评审拍板）

| # | 事项 | 建议口径 | 影响 |
|---|---|---|---|
| Q1 | `media.video.mute` 是否单列 manifest 条目 | **内嵌**为 convert 的音频参数之一（audio: 'none'），工作台以「去除音轨」快捷入口呈现，不单列条目——理由：无独立参数组合，避免 manifest 过碎（plan/04 §9.2 注口径）；如用户常在命令面板单独搜「去音轨」再改单列 | manifest 条目数 5 或 6 |
| Q2 | 输入上限 | 单文件 ≤1GB 且 ≤2 小时；合并 ≤10 段；移动端 ≤800MB（plan/04 §13-Q9 已拍板口径）；超限中文报错 | 验收/提示 |
| Q3 | mediabunny（MPL-2.0）引入确认 | 接受：懒加载独立 chunk + NOTICE 登记 + 源码获取说明（plan/04 §13-Q3 已拍板，DEV-14 §8.1 拍板「随 DEV-15 视频工坊引入」，即本 spec） | FR-1 |
| Q4 | Worker 化范围 | **本 spec 实施 Worker**（新建 media.worker.ts）：重编码/压缩/合并/抽帧解码进 Worker；纯 remux/截帧主线程直调——理由：视频解码帧量大，主线程长任务会卡时间线交互（与 DEV-14 音频主线程口径不同，量级不同） | FR-10/工程量 +0.5 周 |
| Q5 | WebCodecs 缺失降级边界 | 按 §3.2 矩阵：无 VideoEncoder 时保留转封装/去音轨/截帧/直通提取；不承诺 WASM 回退（DEV-17 原范围） | FR-2 |
| Q6 | extract 升级是否本轮一并做 | **一并做**（批一引擎、批二接线回 audio-studio）；DEV-14 延后项（M4A 直通/OGG·AAC/Worker 化）随本 spec 闭环 | G3 |
| Q7 | 批次拆分 | 批一 = 引擎层（mediabunny 封装/探针/六 op 编排/extract 升级 + 单测 + 依赖安装）+ Worker；批二 = 工作台（VideoStudio/时间线/胶片条/历史/示例/接线/收尾） | 排期 |
| Q8 | 示例视频 | 脚本合成：Canvas 动画 + MediaRecorder 录制 1 段 3–5s WebM（≈300–800KB）入库，脚本可复现；若 MediaRecorder 产物不稳定则延后示例，先靠手测素材 | G7/包体 |
| Q9 | 输出编码默认档 | 重编码默认 H.264(avc) + AAC（兼容性最好），探针不支持时回退 VP9/Opus；WebM 目标默认 VP9 | FR-6/兼容性 |
| Q10 | 时间线波形 | 视频音轨波形复用 audio-studio computePeaks（解码音轨 PCM 后分桶）；无声视频显示空波形占位 | FR-10 |

---

## 8.1 拍板结论（2026-12-18 用户拍板）

**Q1-Q10 逐项**：Q1 `media.video.mute` 内嵌为 convert 参数（audio: 'none'）+ 工作台「去除音轨」快捷入口，manifest 条目五条（convert/trim/merge/compress/frame）；Q2 上限单文件 ≤1GB 且 ≤2h、合并 ≤10 段、移动端 ≤800MB；Q3 mediabunny（MPL-2.0）接受（懒加载独立 chunk + NOTICE 登记）；Q4 Worker 本 spec 实施（新建 media.worker.ts：重编码/压缩/合并/抽帧解码进 Worker，纯 remux/截帧主线程直调）；Q5 降级矩阵按 §3.2（无 VideoEncoder 保留转封装/去音轨/截帧/直通提取）；Q6 extract 升级本轮一并做（批一引擎、批二接线回 audio-studio）；Q7 批一引擎层+Worker、批二工作台+接线；Q8 示例视频 Canvas+MediaRecorder 合成 WebM（产物不稳定则延后示例）；Q9 重编码默认 avc+AAC、回退 VP9/Opus、WebM 目标默认 VP9；Q10 时间线波形复用 audio-studio computePeaks（无声视频空波形占位）。

---

## 8.2 实施记录（2026-12-18，两批完成，未 commit）

### 8.2.1 mediabunny 1.66.8 API spike 结论（批一第一步，核对过 d.ts）

- `Conversion.init({ input, output, video, audio, trim, copy, composable, tracks })` → `execute()` / `onProgress(progress, processedTime)` / `cancel()` / `isValid`；`copy: { mode: 'forced' }` = 纯转封装（不可拷轨被丢弃，故 remux 决策前置）；`composable: true` 允许多个 Conversion 共用同一 Output（统一重编码合并的实现路径）。
- `Output` + `BufferTarget`（finalize 后读 `target.buffer`）；输出格式 Mp4/Mov/WebM/Mkv/Ogg/Mp3/Wav/FlacOutputFormat。
- `Input`（BlobSource + ALL_FORMATS）：`getFormat()`（有 `.name`）/ `getDurationFromMetadata()` / `computeDuration()` / `getPrimaryVideoTrack()` / `getPrimaryAudioTrack()`；轨道属性异步方法与同步 getter 并存（封装了访问助手）。
- 截帧：`CanvasSink(track, { width?|height?, poolSize })` → `getCanvas(t)` / `canvasesAtTimestamps(ts[])` → `WrappedCanvas { canvas, timestamp, duration }`。
- 无损合并：无 concat 内建——用 `EncodedPacketSink.packets()` 逐包读 + `EncodedVideoPacketSource/EncodedAudioPacketSource.add(packet, { decoderConfig })` 写；时间戳偏移经 `EncodedPacket` 公开构造器重建（data/type/timestamp/duration/seq/byteLength/sideData）。
- 能力助手：`canEncodeVideo(codec, opts)` / `canEncodeAudio` / `VideoEncoder.isConfigSupported` 语义。

### 8.2.2 批一：引擎层 + Worker

- 依赖：mediabunny 1.66.8（MPL-2.0），动态 import 独立 chunk，NOTICE.md 登记。
- `video-studio/engine/types.ts`：六 op 参数契约、上限（≤1GB/2h、merge ≤10 段、移动 800MB 常量）、`bitrateForTargetSize`（目标码率=大小×8×1024×1024/时长−128，低于 200 kbps 判不可行）、`qualityToName`、输出命名/MIME/`fmtDuration`。
- `capabilities.ts`：富探针（VideoEncoder/VideoDecoder 存在性 + `canEncodeVideo` 1080p30 实测 avc/vp9/vp8/av1）、`decideConvertMode`（容器×源编码白名单 → remux/encode/unsupported 纯函数）、`CONTAINER_CODEC_SUPPORT`（与 OutputFormat.getSupportedVideoCodecs 口径一致）。
- `media-engine.ts`：mediabunny 懒加载单例、`createOutput`/`openInput`/`runConversion`（onProgress 映射、ConversionCanceledError→AbortError、BufferTarget 校验）、`compressVideoOptions`/`audioOptionsFor` 纯函数、`disposeMedia`（Symbol.dispose 不在 TS lib，运行时助手）。
- `probe.ts`：头部快扫（getFormat/canRead/时长双轨/主轨 codec/尺寸/computePacketStats(50) 估 fps）；`checkVideoLimits`（桌面 1GB/移动 800MB）。
- `operations.ts`：`validateVideoParams`/`validateAgainstMeta`/`checkFileLimits` 静态校验；六 op 编排——convert（决策 remux→copy forced / encode→preferred）、mute（hasAudio 校验 + discard）、trim（fast 先 `getKeyPacket(start)` 取关键帧实际起点 actualStart；precise forceTranscode；fast+改音频档回退 preferred 防 copy forced 丢轨）、compress（quality/bitrate/size 三模式）、merge（`mergeConsistencyDiffs` 纯函数 + 无损逐包拼接/统一 composable 重编码双路径）、frame（横屏限宽竖屏限高 CanvasSink）；`runVideoOpLocally` 入口 + `shouldRunInWorker` 分派纯函数（frame/mute/纯转封装/极速裁剪主线程，其余 Worker）。
- `filmstrip.ts`：`filmstripTimestamps` 纯函数（2–30 张钳制、均匀分布不含 duration）+ `extractFilmstrip`（canvasesAtTimestamps 稀疏解码 + 渐进 onFrame + AbortSignal）。
- `frame-export.ts`：canvas→Blob（OffscreenCanvas.convertToBlob / HTMLCanvasElement.toBlob）。
- `workers/media.worker.ts` + `workers/media-client.ts`：消息协议 {id,type:'run'|'cancel'} → progress/done/error(aborted)；单例懒创建；主线程直调分支（无 Worker/shouldRunInWorker=false）。
- `audio-studio/engine/extract.ts`（DEV-14 延后项回补）：`resolveExtractTarget` 纯函数（AAC+M4A+无片段→remux；aac/opus 探针；mp3 恒 transcode；wav→AudioSampleSink 流式 f32-planar→encodeWav）；`extractViaMediabunny`（video discard Conversion + trim 片段）；`probeAudioEncodeCaps`。既有 `runAudioOp` extract 分支先走 mediabunny 主路径、null → 兜底 WebAudio（m4a/ogg 到达兜底则报容器不支持）；`validateAudioParams` extract 档放宽为四格式（其余 op 维持 wav/mp3）。

### 8.2.3 批二：工作台与接线

- `VideoStudio.vue`（懒加载 chunk 37.6KB）：六 tab（转换/裁剪/合并/压缩/截帧/去音轨）+ 三栏（队列/预览/参数）+ 批量/取消/下载/zip（复用 export-zip）。预览：`<video>` + Filmstrip 胶片条 + WaveformCanvas（复用 audio-studio，选区自动回填裁剪参数；无声视频空占位）；能力降级 ErrorPanel（无 VideoEncoder 提示换 Chrome/Edge）；极速裁剪完成后 toast 提示关键帧实际起点。
- `video-studio/Filmstrip.vue`：渐进抽帧画布条（24 张、thumbWidth 160、取消安全 seq）。
- `video-studio/store.ts`：`tb.videostudio.history` ≤20 条仅元信息（lastTs 单调递增）。
- `video-studio/examples.ts`：Canvas+MediaRecorder 合成 4s 640×360 WebM 示例（jsdom/不支持内核返回 null，UI 隐藏按钮）。
- 接线：capabilities.ts `media.video` 探针（Blob/File 存在→available，重编码降级由工作台层提示）+ computeModuleBadges「本地处理 · 不上传」徽标；host/registry.ts `videoModules` 五条（mute 内嵌，spec §8.1 Q1）+ hostInvoke 引导错误 + audioModules.extract 文案更新（M4A 直通/OGG）；store.ts manifest 合并；workspaces-register.ts defineAsyncComponent；data-keys.ts 第 9 key `tb.videostudio.history`（settings 测试同步 8→9）。

### 8.2.4 验证

- vitest **231/231**（批一 +30：公式/校验/决策纯函数/胶片条时间戳/extract 目标解析/Worker 分派/能力探测；批二 +7：宿主模块 manifest/hostInvoke 引导/历史 store/探针/示例守卫；settings key 数 8→9 同步）。
- build 门禁全绿：入口静态依赖无；**mediabunny chunk 800.8KB ≤1MB 懒加载**（不进入口）；VideoStudio chunk 37.6KB；AudioStudio/ImageStudio 既有 chunk 不回退。
- vue-tsc 全量类型检查通过；核心零改动（ctest **227/227** 不回退实测）。
- 浏览器手测留用户：视频全流程（拖入/转封装秒级/重编码/裁剪偏移提示/合并/压缩目标大小/截帧/去音轨/M4A 直通徽标/胶片条渐进/取消/zip）——**mediabunny 真实编解码路径未经真实浏览器验证**，引擎逻辑均经 mock 单测，真机冒烟为遗留必做项。

### 8.2.5 偏离与踩坑

- 偏离：无实质偏离（Q1-Q10 按拍板执行）。注：merge 无损拼接/统一重编码的 composable 组合为 mediabunny 官方能力的组合使用，spec §3.3 未锁 API 细节（§3.1 明示「不锁 API 细节」），不构成偏离。
- 踩坑：①mediabunny 无 concat 内建——无损合并需手动逐包拷贝+时间戳偏移（EncodedPacket 构造器重建）；②`Symbol.dispose` 不在当前 TS lib → `disposeMedia` 运行时助手；③TS lib 交集类型陷阱：`params as TrimParams & FrameParams` 因 format 冲突缩为 never，拆开分别断言；④Conversion 类型直接 import type 使用，cast 尽量收敛到 never 只用于 meta 选项对象。

## 9. 评审记录与修订

| 日期 | 修订 | 说明 |
|---|---|---|
| 2026-12-18 | 初稿（draft） | 按 plan/04 §5.3/§9 M3/§10 DEV-15（重编 DEV-16）起草；融合 DEV-14 延后项（M4A 直通/OGG·AAC/Worker 化随本 spec）；代码实况核对自 2026-12-18 工作区：无 box-media 包、无 media.worker.ts、无 mediabunny 依赖、data-keys 8 个、ctest 227/227 基线 |
| 2026-12-18 | draft → approved | 用户「继续」按先例（DEV-13/14）视为按建议口径拍板 §8 Q1-Q10（结论见 §8.1）；进入批一实施 |
| 2026-12-18 | approved → implemented（批一 + 批二） | mediabunny 1.66.8 引入（MPL-2.0 登记 NOTICE）；批一引擎层（types/capabilities/media-engine/probe/operations/filmstrip/frame-export + media.worker.ts/media-client.ts + audio-studio extract 升级 M4A 直通/OGG·AAC）+ 批二工作台（VideoStudio/Filmstrip/store/examples + 五宿主模块 + media.video 探针 + data-keys 第 9 key）。验证：vitest 231/231（+37）、ctest 227/227、build 门禁全绿（mediabunny chunk 800.8KB 懒加载、入口静态依赖无）、vue-tsc 通过。详见 §8.2 |

# 百宝箱 · DEV-14 音频工坊 P0 Spec

> 状态：`implemented`（批一、批二均已实施 2026-12-18）｜日期：2026-12-17（approved/implemented 2026-12-18）｜阶段：V3-B（多媒体第二期）｜预估：1.5–2 周
> 上游：`plan/04.多媒体处理设计方案.md`（v1 draft）§3.3 音频方案对比 / §3.5 大文件与内存 / §3.6 取消与进度 / §4 总体架构 / §5.2 音频工坊 / §6.2/§6.4 UI·UX / §9 分期 / §10 DEV-14；`plan/01.开发工具设计方案.md`（HostBridge、`impl`、manifest v2）。
> 前置：DEV-13（`box-media` 引擎基座、媒体 Worker 池与任务/取消/进度契约、产物注册表、`mediaHostModules` 合并、`fs.pickFiles/saveFile`、`media-ui` 组件、`NOTICE.md` 登记）已实施。
> 约束：不改 C ABI；不改核心既有模块契约（DEV-13 的 `media.image.inspect` 不动）；不新增网络请求；主 wasm ≤ 2MB（音频全部在宿主 Worker，核心零增量或仅可选 `media.audio.wav` 小函数）；入口 JS ≤ 300KB、JS chunk ≤ 1MB；音频 WASM/JS 编解码资产懒加载并登记 `NOTICE.md`；本地优先四条红线。

---

## 1. 目标与非目标

### 1.1 目标

| # | 目标 | 验收口径 |
|---|---|---|
| G1 | 音频解码抽象：主路径 Worker 内 mediabunny 解复用 + WebCodecs `AudioDecoder` 逐块解码为 PCM（AudioData）；兜底主线程 Web Audio `decodeAudioData`（小文件、窗口上下文） | 能力探针分档正确；主流格式 MP3/WAV/M4A(AAC)/OGG(Opus·Vorbis)/FLAC 在支持内核可解码；不支持时明确报错不静默 |
| G2 | 音频编码/输出：WAV（TS 直写，16/24-bit 可选）；MP3（lamejs 懒加载，CBR 128/192/256/320k）；M4A（AAC 重封装，输入为 AAC 时优先无损提取）；Opus/OGG（WebCodecs `AudioEncoder` 可用时） | WAV 输出与源 PCM 逐样本一致（无参数变更时）；MP3 时长误差 ≤ 50ms；不支持格式禁用并说明 |
| G3 | 5 个 P0 操作：格式转换、裁剪（含淡入淡出）、拼接/合并（含重采样/声道统一与段间静音）、音量调整与峰值标准化、从视频提取音频（含片段提取） | 每个操作在工作台可用且参数校验完整；10 分钟 MP3 裁剪转 MP3 ≤ 3s（桌面参考机） |
| G4 | 波形可视化与选区：波形渐进绘制（先轮廓后细化）、多级缩放（时间刻度自适应）、选区拖拽/手柄/数值输入（0.01s）、播放控制（循环选区试听） | 波形首屏 ≤ 1.5s（10 分钟文件渐进）；选区试听准确 |
| G5 | 音频工坊 `audio-studio`：拖放/选择、文件队列、波形时间线、参数检查器、A/B 试听与结果卡片、移动端适配、能力徽标、本地处理徽标 | 桌面 1440×900 与移动 390×844 主流程可完成；键盘可操作 |
| G6 | 批量队列与导出：多文件队列、并发 1（音频解码内存限制）、失败隔离、重试、取消、逐个导出 + zip | 批量 10 段音频单条失败不影响其余；取消 ≤ 500ms 生效 |
| G7 | 预设/历史/示例：内置预设（播客 MP3 128k、铃声 30s、微信语音 MP3 等）、自定义预设、历史 ≤20 条（仅元信息）、内置示例音频一键体验 | 刷新后保留；不持久化音频内容 |
| G8 | 能力探针与降级：`media.audio` 三态探针 + 富能力对象（解码/编码格式清单、`webCodecsAudio`/`webAudio`/`wasmFallback`） | 探针单测（mock 能力组合）；UI 徽标与实际一致 |
| G9 | 隐私与合规：全程本机处理无外发请求；lamejs 等 LGPL 依赖隔离懒加载并登记 | 网络面板 0 外发；`NOTICE.md` 完整 |

### 1.2 非目标（不在 DEV-14 实现）

- 视频工坊完整能力：视频转封装/裁剪/合并/压缩/截帧/去音轨/时间线胶片条（DEV-15；DEV-14 只实现「视频解复用 + 音轨提取」这一个交集能力，解复用层设计为 DEV-15 可复用）；
- 音频 P1：变速（变调/保持音高）、多轨混音、静音检测/按静音切分、ID3 标签查看/编辑、铃声制作模板（DEV-16）；
- 响度标准化（LUFS/EQ loudness，P2；本 spec 只做峰值标准化）与限幅器以外的动态处理、均衡器、降噪；
- 时间拉伸/变调重采样（保持音高的变速）；高级重采样算法（P0 用高质量线性插值并明确标注，sinc/多相 P1）；
- 万能格式回退（AMR/AIFF/WMA 等：ffmpeg.wasm/libav.js 回退引擎，DEV-17）；
- 录音、监听设备采集、实时流处理；
- 核心模块 `media.audio.wav`（WAV 头/封装在宿主 TS 直写即可，核心不参与，plan/04 §7.2 该行标记 P2/可省）。

---

## 2. 现状与差距（2026-12-17 代码实况）

| 模块/层 | 现状 | DEV-14 动作 |
|---|---|---|
| `box-media`（DEV-13 后） | 引擎基座、Worker 池、产物注册表、`ops/image.ts`；`worker-runtime.ts` 仅支持图片任务 | 新增 `ops/audio.ts`、音频解码/编码/波形子模块；`worker-runtime` 接入音频 op |
| `media.worker.ts` | 已存在（图片任务） | 扩展消息协议，同协议新增 audio op（`run` 消息 `op` 区分，`files` 数组支持多输入） |
| 音频解码 | 无任何实现 | 新增 `codecs/audio/`：mediabunny 解复用 + WebCodecs `AudioDecoder` 主路径；主线程 WebAudio 兜底（经任务协商到主线程执行） |
| 音频编码 | 无 | `codecs/audio/`：wav-writer.ts（TS 直写）、mp3-lame.ts（lamejs 懒加载）、remux-aac.ts（mediabunny 重封装 M4A）、opus/ogg（WebCodecs 可用时） |
| 波形 | 无 | `audio/waveform.ts`：PCM 分桶峰值、多级缓存、渐进推送 |
| 模块清单 | 无 `media.audio.*` | 新增 5 个（或按 §8-Q1 拍板 7 个）宿主模块合并进 manifest |
| 工作台 | 无 `audio-studio` | 新增 `AudioStudio.vue` + `audio-studio/` 子模块并注册 |
| `media-ui` 组件 | `MediaDropZone/FileQueue/TaskProgress/CapabilityNotice` 已有；`WaveformCanvas/TrimRange/TransportBar` 未建 | 新增三个组件（Canvas 波形 + 选区 + 播放控制） |
| 能力探针 | `media.image` 已有 | 注册 `media.audio` 探针与徽标文案 |
| 依赖 | 无音频编解码依赖 | 新增 mediabunny（MPL-2.0）、lamejs（LGPL，懒加载）并登记 `NOTICE.md`（见 §8-Q3） |
| 示例/历史 | DEV-13 已有示例图与 `tb.imagestudio.history` | 新增示例音频（脚本生成 ≤200KB）与 `tb.audiostudio.history` |

---

## 3. 总体设计

### 3.1 目录结构（新增/改动标 ★）

```text
frontend/packages/box-media/src/
├─ ops/
│  ├─ audio.ts                       # ★ audio.* op 定义/参数校验/编排（convert/trim/merge/volume/extract）
│  └─ index.ts                       # ★ 注册 audio ops
├─ codecs/
│  ├─ audio/
│  │  ├─ demux.ts                    # ★ 容器解复用抽象（mediabunny 懒加载）：容器/音轨信息 + 逐块编码样本
│  │  ├─ decode-webcodecs.ts         # ★ WebCodecs AudioDecoder 逐块解码 → Float32 PCM
│  │  ├─ decode-webaudio.ts          # ★ 主线程 Web Audio decodeAudioData 兜底（小文件）
│  │  ├─ wav-writer.ts               # ★ WAV 封装（RIFF 头 + PCM 16/24-bit，流式拼装 Blob）
│  │  ├─ mp3-lame.ts                 # ★ lamejs 懒加载封装（Float32→Int16 交错→分块编码→MP3 Blob）
│  │  ├─ remux-aac.ts                # ★ AAC→M4A 重封装（mediabunny，不解码，无损提取主路径）
│  │  └─ index.ts                    # ★ CodecRegistry 音频条目 + 能力声明
├─ audio/
│  ├─ pcm.ts                         # ★ PCM 工具：声道转换、重采样（线性插值）、增益/淡入淡出、峰值计算
│  ├─ waveform.ts                    # ★ 分桶峰值（min/max）、多级缩放、渐进批次
│  └─ normalize.ts                   # ★ 峰值标准化计算与增益应用
└─ types.ts / capabilities.ts / registry.ts / queue.ts / engine.ts   # ★ audio 相关类型/探针/注册扩展

frontend/apps/web/src/
├─ workers/media.worker.ts           # ★ 接入 audio ops（协议不变）
├─ media/
│  ├─ host-modules.ts                # ★ 新增 media.audio.* 条目（5–7 个）
│  └─ examples.ts                    # ★ 示例音频
├─ workspaces/
│  ├─ AudioStudio.vue                # ★ 音频工坊工作台
│  └─ audio-studio/
│     ├─ operations.ts               # ★ 5(7) 操作 tab 定义/默认参数
│     ├─ WaveformCanvas.vue          # ★ 波形组件（放 media-ui 亦可，见 §3.6）
│     ├─ TrimRange.vue               # ★ 选区组件（audio/video 共用）
│     ├─ TransportBar.vue            # ★ 播放控制（播放/暂停/循环选区/时间显示）
│     ├─ ResultPanel.vue             # ★ 结果卡片：前后波形对比/A-B 试听/大小
│     └─ export.ts                   # ★ 下载/zip（复用 DEV-13 通道）
├─ capabilities.ts                   # ★ media.audio 探针
└─ registry/workspaces-register.ts   # ★ 注册 audio-studio

frontend/NOTICE.md                   # ★ mediabunny / lamejs 登记
```

### 3.2 音频解码抽象

```ts
// codecs/audio/demux.ts（抽象，mediabunny 为 P0 唯一实现）
export interface AudioTrackInfo {
  codec: string              // 'mp3'|'aac'|'opus'|'vorbis'|'flac'|'pcm'
  codecDescription: string   // WebCodecs codec string（如 'mp4a.40.2'）
  sampleRate: number
  channels: number
  bitrate?: number
  duration?: number          // 秒；无法从头部确定时由解码累计
  sampleCount?: number
}

export interface AudioDemuxer {
  open(input: Blob): Promise<AudioTrackInfo>
  // 逐块产出编码样本（EncryptedAudioChunk/AudioSample），流式，内存可控
  blocks(onBlock: (b: AudioBlock) => void | Promise<void>, signal?: AbortSignal): Promise<void>
  // 重封装直通：把音轨原样写入目标容器（AAC→M4A 无损提取）
  remuxAudioTo(target: 'm4a', opts: { start?: number; end?: number }): Promise<Blob>
}
```

- **主路径**（Worker 内）：mediabunny `Input` 打开容器 → 音轨信息 → `AudioDecoder`（WebCodecs）逐块解码为 `AudioData` → 转交处理管线（拷贝为 Float32 块后立即 `AudioData.close()`）。
- **兜底**（主线程）：Worker 不可用/`AudioDecoder` 缺失/Worker 内 WebCodecs 不可用时，回退主线程 Web Audio：`decodeAudioData` 整块解码（限制：≤ 50MB 或 ≤ 30 分钟，超出提示换桌面端/Chrome），解码后把 `AudioBuffer` 转 Float32 通道数组再走同一处理管线。兜底任务在主线程执行时进度较粗（解码不分块，过程 0–100% 两段）。
- **`decode-webaudio.ts` 位置**：逻辑在 `box-media`，但只能在 window 上下文运行；由 engine 按能力与任务大小决定「Worker 任务」还是「主线程任务」（引擎统一封装，工作台无感）。
- **能力清单**：解码格式支持来自 mediabunny 容器支持 × 内核 `AudioDecoder.isConfigSupported` 实测（启动/首次进入工坊时探测并缓存）；`decode-webaudio` 兜底的格式清单按 `new AudioContext().decodeAudioData` 实测（MP3/WAV/OGG/M4A 一般可用，FLAC 视内核）。

### 3.3 编码与输出格式

| 输出 | 实现 | 参数 | 说明 |
|---|---|---|---|
| WAV | `wav-writer.ts`（RIFF/WAVE 头 + PCM） | `bitDepth: 16 \| 24`（默认 16）、采样率/声道沿用处理结果 | 无损；`bitDepth=16` 时 Float32→Int16 量化的 dithering 关闭（不做噪声整形，明确口径）；24-bit 打包为 3 字节小端 |
| MP3 | `mp3-lame.ts`（lamejs 动态 import） | `bitrate: 128 \| 192 \| 256 \| 320`（kbps，默认 192） | Float32→Int16 交错；分块（如 1152 采样帧）编码，进度按帧推进；MP3 帧延时/填充按 lamejs 默认（时长误差 ≤ 50ms 验收） |
| M4A | `remux-aac.ts`（mediabunny 重封装） | 无质量参数（直通源码率） | 仅当源音轨为 AAC 且不做重采样/声道变更/增益时可用；任何 PCM 处理后不可直通，需转 MP3/WAV 或 AAC（WebCodecs 支持时） |
| OGG/Opus | WebCodecs `AudioEncoder`（opus）+ mediabunny 封装 | `bitrate`（默认 96k） | 仅当 `AudioEncoder.isConfigSupported(opus)` 通过；否则 UI 禁用并说明 |
| AAC | WebCodecs `AudioEncoder`（AAC）+ mediabunny 封装 | `bitrate`（默认 128k） | 同上，内核支持时才启用 |

- **体积预估**：WAV = 采样率 × 声道 × 位深/8 × 时长 + 44；MP3/Opus/AAC = 码率 × 时长 / 8 + 容器开销；UI 显示「预估」，运行后显示实际。
- **元数据**：P0 输出不写 ID3/封面；转出的 MP3 无标签（与图片默认剥离元数据口径一致，见 plan/04 §13-Q6 与 DEV-13 §8-Q3）。

### 3.4 P0 操作定义（参数契约）

| 模块 id | 操作 | 参数（默认值） | 说明 |
|---|---|---|---|
| `media.audio.convert` | 格式转换 | `format: 'mp3'`（wav/mp3/m4a/ogg）、`bitrate`（按格式）、`sampleRate: 0`（0=保持，可选 8000–96000 常用档）、`channels: 0`（0=保持，1/2） | 需要解码→处理（重采样/声道）→编码；`format=m4a` 且源为 AAC 且无 PCM 处理时提示「可无损重封装」并自动走 remux |
| `media.audio.trim` | 裁剪 | `start: 0`、`end: <duration>`（秒，0 ≤ start < end ≤ duration，精度 0.01）、`fadeIn: 0`、`fadeOut: 0`（秒，≥0，淡入淡出曲线线性）、`format: 'mp3'`、`bitrate` | 淡入淡出内嵌为裁剪参数（plan/04 §9.2 组合项内嵌口径）；输出时长 = end − start |
| `media.audio.merge` | 拼接/合并 | `items: [{inputId, start?, end?}]`、`targetSampleRate: 0`（0=取输入最大值）、`targetChannels: 0`（0=取最大值；单/双混流时单→双复制）、`gapMs: 0`（段间静音，0–5000）、`format`、`bitrate` | 多输入；逐段解码→统一到目标采样率/声道→顺序拼接→编码；每段可设裁剪区间；段数 ≤ 20，总时长 ≤ 2 小时 |
| `media.audio.volume` | 音量/标准化 | `gainDb: 0`（−24～+24）、`normalize: false`、`targetPeakDb: -1`（−6～0 dBFS）、`format`、`bitrate` | `normalize=true` 时先计算全曲峰值再应用增益到目标峰值（互斥：normalize 优先，gainDb 仅在 normalize=false 时生效）；输出峰值 > 0 dBFS 拒绝并提示（P0 不做限幅） |
| `media.audio.extract` | 从视频提取音频 | `format: 'm4a'`（m4a/mp3/wav）、`start/end`（可选片段）、`bitrate`（MP3/Opus 时） | 只解复用音轨不解码视频；AAC→M4A 无片段处理 → remux 直通（「⚡ 无损极速提取」）；MP3/WAV → 解码音轨 PCM → 编码；片段裁剪需解码 |

**参数校验**（`ops/audio.ts`）：start < end；end ≤ duration；fadeIn+fadeOut < 输出时长；gainDb 范围；merge 段数/总时长上限；`format=m4a` 但源非 AAC 且内核无 AAC 编码器 → `UNSUPPORTED_OUTPUT` 提示换 MP3/WAV。

**处理管线**（Worker 内，流式分块）：

```text
打开输入（demux.open）→ 音轨信息 → 逐块解码 PCM（块 ~1MB）
 → 块级处理：增益/淡入淡出（按样本位置）/重采样/声道转换
 → 编码器逐块写入（wav/mp3）→ 进度推送（按已处理秒/总秒）
 → 封装完成 → 产物 Blob + 元信息（实际时长/大小/采样率/声道）
峰值标准化：第一遍快速计算峰值（仅解码，不编码）→ 计算增益 → 第二遍解码+处理+编码
裁剪：跳过 start 前的块（不解码可跳的部分按块丢弃），只解码选区附近块
```

### 3.5 波形、预览与试听

- **波形计算**（Worker，`audio/waveform.ts`）：解码 PCM 后按桶计算 min/max（桶大小随缩放级别：粗 4096 / 中 1024 / 细 256 采样）；解码与处理共用一次解码，波形任务复用该解码结果（缓存 PCM 不落地，仅会话内存 + 峰值数组缓存）。
- **渐进推送**：每解码 ~5 秒音频推送一批峰值，UI 先画整体轮廓（对已解码部分），完成后再细化当前缩放段；10 分钟文件首屏目标 ≤ 1.5s。
- **峰值缓存**：`tb.media.wavecache`（localStorage，≤ 5 条）：key = `${name}:${size}:${lastModified}:${sampleRate}:${bucketSize}`，值 = 峰值数组（粗级别）；超出淘汰最旧；只存峰值，不存音频。
- **选区交互**（`TrimRange`）：波形上拖拽选区、入/出点手柄（触控热区 ≥44px）、数值输入（0.01s）、键盘微调（←/→ 0.01s，Shift 1s）、选区时长显示；选区外半透明变暗。
- **播放**（`TransportBar`）：用 `<audio>` 播放原文件 ObjectURL（裁剪/合并结果用产物 ObjectURL）；循环选区试听 = 监听 `timeupdate` 在出点回跳入点；播放头 rAF 绘制在波形上；音量仅影响监听。
- **A/B 试听**：结果卡片提供「原始 / 结果」切换播放与波形叠加对比（处理前后峰值差可显示）；不强制。

### 3.6 工作台与组件

- **布局（桌面）**：顶栏（媒体 / 音频工坊 · 操作 tab：转换 / 裁剪 / 拼接 / 音量 / 提取 · 能力徽标 · 本地处理徽标）→ 左侧文件/队列区，主区上部波形时间线（选区 + 播放头 + 时间刻度），下部播放控制 + 参数区 + 结果区；底部信息条与批量条。移动端：预览 → 分段（参数/队列/结果）→ 吸底主按钮。
- **组件**：`WaveformCanvas`（Canvas 绘制，接收峰值数据 + 选区 + 播放头 props，发选区事件；含时间刻度与缩放）、`TrimRange`（audio/video 共用）、`TransportBar`；均放 `workspaces/media-ui/`（DEV-15 视频时间线复用 TrimRange/TransportBar）。
- **提取音频入口**：`media.audio.extract` 接受视频文件；工作台内选视频后先展示音轨信息卡（编码/码率/采样率/声道/时长，来自 demux.open，不解码视频）；可无损时显示「⚡ 无损极速提取」徽标并默认选中；DEV-15 的视频工作台复用同一 op。
- **能力提示**：不支持格式（如内核不支持的 FLAC）文件卡片标原因；WASM 回退（DEV-17）未接入前显示「当前环境不支持该格式」。
- **可访问性**：波形有数值输入等价（选区时间框）；播放控制键盘可达；进度 `role=progressbar`；`aria-live=polite` 播报完成/失败。
- **快捷键**：`⌘/Ctrl+Enter` 应用；空格播放/暂停；`I`/`O` 设入出点；`⌘/Ctrl+S` 导出。

### 3.7 能力探针

```ts
// 富能力对象（probeMediaCapabilities 扩展）
audio: {
  webCodecsAudio: boolean            // AudioDecoder/AudioEncoder 存在
  webAudio: boolean                  // window.AudioContext 存在
  decode: string[]                   // 实测：'mp3'|'wav'|'aac'|'m4a'|'ogg'|'opus'|'flac'
  encode: string[]                   // 'wav'|'mp3'(注册表声明)|'m4a'(remux/编码器)|'opus'|'aac'
  wasmFallback: false                // DEV-17 前恒 false
}
```

- `capabilities.ts` 注册 `media.audio`：`Worker && (webCodecsAudio || webAudio)` → `available`；仅主线程 WebAudio → `limited`（提示大文件受限）；否则 `unavailable`。
- `media.audio.*` 模块 `capabilities: ['media.audio']`；徽标文案「本地处理」。

### 3.8 manifest 条目

| 模块 id | 标题 | `ui.workspace` | `workspaceProps.op` | 备注 |
|---|---|---|---|---|
| `media.audio.convert` | 音频格式转换 | `audio-studio` | `convert` | |
| `media.audio.trim` | 音频裁剪 | `audio-studio` | `trim` | 含淡入淡出 |
| `media.audio.merge` | 音频拼接 | `audio-studio` | `merge` | 多输入排序 |
| `media.audio.volume` | 音量调整 | `audio-studio` | `volume` | 含峰值标准化 |
| `media.audio.extract` | 视频提取音频 | `audio-studio` | `extract` | 输入可为视频 |

> `media.audio.fade` / `media.audio.transform`（plan/04 §9.2 另列两项）**内嵌**为 trim 与 convert 的参数，不单列 manifest 条目——理由：无独立参数组合、命令面板搜索「淡入淡出/采样率」可命中 trim/convert 的 tags（见 §8-Q1，评审可推翻单列）。

---

## 4. 功能需求（FR）

| FR | 需求 | 关联 |
|---|---|---|
| FR-1 | 音频解码抽象：Worker 内 mediabunny + WebCodecs 主路径；主线程 WebAudio 兜底（≤50MB/≤30 分钟）；解码格式实测清单；不支持的格式/容器明确报错（`UNSUPPORTED_INPUT`） | G1 |
| FR-2 | WAV 输出：RIFF 头正确（采样率/声道/位深），16/24-bit；无参数变更时 PCM 逐样本一致 | G2 |
| FR-3 | MP3 输出：lamejs 懒加载（独立 chunk，不进入口），四档 CBR；时长误差 ≤50ms；编码进度按帧推进 | G2 |
| FR-4 | M4A 重封装：源 AAC 直通无损（不解码）；涉及 PCM 处理时禁用并给替代格式；Opus/AAC 编码仅在 `AudioEncoder.isConfigSupported` 时启用 | G2 |
| FR-5 | 格式转换：解码→重采样/声道转换（可选）→编码全链路；体积预估与实际对比；重采样质量标注（线性插值） | G3 |
| FR-6 | 裁剪：选区参数校验（0 ≤ start < end ≤ duration）；块级跳过与精确裁剪正确；淡入/淡出线性曲线按样本位置应用；输出时长 = end − start（±一个编码帧粒度） | G3 |
| FR-7 | 拼接/合并：多输入排序、逐段可选区间、统一目标采样率/声道（单→双复制）、段间静音、总时长/段数上限、逐段进度 | G3 |
| FR-8 | 音量/标准化：增益范围校验；峰值标准化两遍法（先峰值后处理）；输出峰值 >0 dBFS 拒绝并提示；显示原峰值/调整后峰值 | G3 |
| FR-9 | 视频提取音频：仅解复用音轨不解码视频；音轨信息卡；AAC→M4A 无损直通 + 片段裁剪走解码；输出 m4a/mp3/wav | G3 |
| FR-10 | 波形：分桶峰值、多级缩放、渐进首屏 ≤1.5s、峰值缓存 ≤5 条（不存音频）；选区拖拽/手柄/数值/键盘 0.01s；循环选区试听 | G4 |
| FR-11 | 工作台 UI：拖放/选择、队列、操作 tab、参数检查器、结果卡片（前后大小/时长/A-B 试听）、移动端布局、快捷键、可访问性（§3.6） | G5 |
| FR-12 | 批量队列：并发 1、失败隔离、重试、取消（块边界 ≤500ms）、逐个导出 + zip（复用 DEV-13 通道） | G6 |
| FR-13 | 预设/历史/示例：内置预设（播客 MP3 128k/铃声 30s/双声道 44.1k 等）、`tb.media.presets` 自定义、`tb.audiostudio.history` ≤20 条仅元信息、示例音频一键加载（脚本生成 ≤200KB） | G7 |
| FR-14 | 能力探针：`media.audio` 三态 + 富能力对象；工作台能力提示；不支持格式禁用与替代建议 | G8 |
| FR-15 | 隐私与合规：全程无外发请求；输出不写 ID3；lamejs/mediabunny 登记于 `NOTICE.md`（许可证/来源/体积）；LGPL 组件独立懒加载隔离 | G9 |
| FR-16 | 工程门禁：核心零改动回归（206 测试不回退，2026-12-18 口径更新）；前端单测覆盖解码抽象/PCM 工具/参数校验/队列取消/波形缓存；构建门禁全绿 | G1/G9 |

---

## 5. 测试点

### 5.1 前端单测（Vitest）

- `media-audio-ops.test.ts`：5 个 op 参数校验边界（start≥end、end>duration、fadeIn+fadeOut≥输出时长、gainDb 超范围、merge 段数/总时长超限、m4a 源非 AAC 且无编码器）；默认值与换算。
- `media-audio-pcm.test.ts`：声道转换（双→单下混取均值、单→双复制）、线性插值重采样（44100→48000/22050 对账正弦波误差容限）、增益/淡入淡出样本级边界（首样本=0 起、尾样本=0 止）、峰值计算与标准化增益换算、Float32→Int16/Int24 量化边界（±1.0 钳制）。
- `media-audio-wav.test.ts`：RIFF 头字节与 ffmpeg/python wave 生成头对拍（16/24-bit、多采样率、多声道）；非法参数（位深外）报错；产物可被 `decodeAudioData` 回读且 PCM 一致。
- `media-audio-decode.test.ts`：demux 抽象 mock（WebCodecs 不可用/解码异常/中途取消 → 错误码与清理）；WebAudio 兜底大小门槛分派（mock 能力）。
- `media-audio-queue.test.ts`：音频任务并发 1、取消在块边界生效、失败隔离、进度按已处理秒聚合。
- `media-audio-waveform.test.ts`：分桶峰值对拍（手算小样本）、多级缩放桶尺寸、缓存 key 与淘汰、渐进批次事件。
- `media-audio-storage.test.ts`：历史 ≤20 条/预设存取（localStorage mock）；不存音频内容。
- `media-audio-modules.test.ts`：`media.audio.*` manifest 条目、`ui.workspace='audio-studio'`、`hostInvoke` 分派 `media.audio.*`、`media.audio` 探针三态（mock）。

### 5.2 核心回归

- DEV-13 既有核心测试 164/164 不回退（本 spec 核心零改动；`media.audio.wav` 不实现）。

### 5.3 浏览器冒烟（手测/抽检）

- 进入 `audio-studio`：拖放/选择 MP3/WAV/M4A/OGG；示例一键加载；能力徽标。
- 转换：MP3 → WAV（时长/样本一致）、MP3 → MP3 192k、WAV → MP3；预估 vs 实际体积。
- 裁剪：波形选区拖拽 + 数值输入；裁剪输出时长/听感正确；淡入淡出首尾渐变可听。
- 拼接：3 段不同采样率（44.1k/48k/22.05k）合并 → 统一 48k 双声道、段间 500ms 静音；输出时长 = 各段和 + 间隙。
- 音量：+6dB 后峰值显示；标准化到 −1dBFS；>0 dBFS 拒绝提示。
- 提取：AAC MP4 → M4A 秒级完成且听感一致（无损徽标）；→ MP3 128k；片段提取 00:10–00:40。
- 波形：10 分钟 MP3 首屏 ≤1.5s 渐进；缩放/平移/选区/循环试听；刷新后缓存命中。
- 批量：3 段队列并发 1、单条失败（伪造文件）隔离、取消 ≤500ms、导出/zip。
- 移动端 390×844：选区手柄触控、参数抽屉、导出可用。
- 网络：全程 0 外发请求；控制台无未捕获异常。
- 门禁：入口 ≤300KB、JS chunk ≤1MB、主 wasm ≤2MB 不回涨；lamejs/mediabunny chunk 体积报告与 `NOTICE.md` 一致。

---

## 6. 验收标准（AC）

| # | 标准 | 对应 |
|---|---|---|
| AC-1 | `npm run test` 全绿（核心 164 不回退；前端既有+音频新增）；`npm run build` 门禁全绿 | FR-16 |
| AC-2 | 5 个 `media.audio.*` 操作在工作台可用；参数校验/错误提示完整；不支持格式明确报错 | G3/FR-1/FR-5..FR-9 |
| AC-3 | WAV 输出 PCM 逐样本一致；MP3 时长误差 ≤50ms；M4A 无损直通在 AAC 源上生效且不解码视频 | G2/FR-2/FR-3/FR-4/FR-9 |
| AC-4 | 10 分钟 MP3 裁剪转 MP3 ≤3s、波形首屏 ≤1.5s（桌面参考机，记录实测值）；处理期间 UI 可交互 | G3/G4 |
| AC-5 | 波形选区/缩放/播放/循环试听交互符合 §3.5；缓存生效 | G4/FR-10 |
| AC-6 | 批量 10 段：并发 1、失败隔离、重试、取消 ≤500ms、导出与 zip 可用 | G6/FR-12 |
| AC-7 | 能力探针三态与 UI 徽标一致；仅 WebAudio 环境标 limited 并提示大小限制 | G8/FR-14 |
| AC-8 | 隐私：全程无外发请求；输出无 ID3；`NOTICE.md` 登记完整（含 LGPL 隔离说明） | G9/FR-15 |
| AC-9 | 预设/历史/示例可用且不持久化媒体内容 | G7/FR-13 |
| AC-10 | 文档同步：README、plan/04 §9/§10 实施状态、本 spec 修订记录 | — |

---

## 7. 风险与对策

| 风险 | 对策 |
|---|---|
| 内核 WebCodecs AudioDecoder/AudioEncoder 支持参差（Safari/Firefox 子集、Tauri WKWebView 保守） | 能力实测清单 + 格式禁用提示；主线程 WebAudio 兜底覆盖常见解码；编码输出保底 WAV+MP3（纯 TS/lazy JS，无内核依赖） |
| lamejs（LGPL）许可与体积 | 独立懒加载 chunk、不进入口；`NOTICE.md` 登记许可证/来源/源码获取；若评估不通过，MP3 输出降级 P1 并以 WAV 兜底（见 §8-Q3） |
| 长音频整块 PCM 内存（2 小时 48k 立体声 Float32 ≈ 2.7GB） | 块级管线（~1MB 块）；峰值标准化两遍法不解码驻留；仅裁剪/增益/重采样需要小块缓冲；超限文件提示（≤2h/300MB 上限，见 §8-Q2） |
| WebAudio 兜底在主线程解码卡 UI | 仅小文件走兜底（≤50MB/≤30 分钟）；解码期间骨架屏；错误/超限提示换 Chrome 或桌面端 |
| lamejs 时长/帧精度与填充 | 验收容差 50ms；必要时计算 encoder.delay/padding 补偿（实施时对拍 ffmpeg 实测时长） |
| 线性插值重采样质量争议（降采样混叠） | 明确标注「线性插值」；降采样 >2 倍时先低通（简单 FIR 或建议先升采样场景提示）；sinc 重采样列 P1 |
| M4A 直通误用（处理后仍走 remux 导致静音/损坏） | 直通条件收紧：仅「源 AAC + 无任何 PCM 处理 + 无片段裁剪」；其余强制编码路径并给提示 |
| 波形缓存污染 localStorage | 峰值数组上限与条数上限、try/catch 降级、版本化 key |
| 取消失灵（同步 lamejs 编码块内） | 块边界协作取消（每帧/每块检查）；极端情况下按 DEV-13 强制取消（terminate）路径兜底 |
| 视频文件仅取音轨时的误操作（误解码视频） | demux 层只读音轨；容器无音轨时明确报错（如纯视频流 MP4 →「该文件没有音轨」） |
| 示例音频版权 | 脚本合成（正弦/和弦短音 + 静音段），脚本入库，登记生成方式 |

---

## 8. 待确认事项（评审拍板）

| # | 事项 | 建议口径 | 影响 |
|---|---|---|---|
| Q1 | manifest 条目组织 | 5 条（convert/trim/merge/volume/extract）；fade 与声道/采样率内嵌为参数，不单列 `media.audio.fade`/`media.audio.transform` | 模块清单/搜索 |
| Q2 | 输入上限 | 单文件 ≤300MB 且 ≤2 小时；WebAudio 兜底 ≤50MB 且 ≤30 分钟；合并 ≤20 段；移动端同上限（解码流式，内存不随时长线性涨） | 验收/提示文案 |
| Q3 | lamejs（LGPL）是否接受 | 接受：独立懒加载 + NOTICE 登记 + 源码获取说明；不接受则 MP3 输出降 P1，P0 以 WAV 为唯一无损输出 | FR-3/合规 |
| Q4 | mediabunny（MPL-2.0）引入 | 接受（文件级 MPL 隔离 + 登记），仅用其解复用/重封装/封装 API，不解码/编码逻辑绑定 | G1/G2 |
| Q5 | Opus/OGG 与 AAC 编码范围 | 仅在 `AudioEncoder.isConfigSupported` 通过时启用；不支持则 UI 禁用；DEV-17 WASM 回退再补 | FR-4 |
| Q6 | 重采样算法 | P0 线性插值（升采样可接受，降采样标注混叠提示）；sinc/多相 P1 | FR-5/音质预期 |
| Q7 | 波形缓存位置 | localStorage `tb.media.wavecache` ≤5 条粗级别峰值；IndexedDB 统一封装仍留给后续（同 DEV-7 先例） | G4 |
| Q8 | 示例音频 | 脚本合成 ≤200KB（正弦/和弦 + 静音段，含 1 段 3 秒、1 段 10 秒） | G7/包体 |
| Q9 | 提取音频的「无损」口径文案 | 仅当「AAC 源 + M4A 输出 + 无片段处理」显示「⚡ 无损极速提取」；其余不使用「无损」字样 | FR-9/UI |

---

## 8.1 拍板结论（2026-12-18 用户拍板）

**Q1-Q9 逐项**：Q1 五条目（fade/transform 内嵌）✓；Q2 上限按建议（单文件 ≤300MB 且 ≤2h、merge ≤20 段）✓；Q3 lamejs 接受（独立懒加载 + NOTICE 登记 + 源码获取说明）✓；Q4 mediabunny **P0 不引入**（M4A remux 无损直通、OGG/AAC 编码随 DEV-15 视频工坊一起引入 mediabunny 时补；P0 extract 输出仅 mp3/wav）；Q5 WebCodecs `AudioEncoder` **P0 不依赖**（P0 编码仅 WAV + MP3）；Q6 线性插值（降采样标注混叠提示）✓；Q7 localStorage `tb.media.wavecache` ≤5 条 ✓；Q8 示例脚本合成 ≤200KB ✓；Q9 无损文案随 remux 延后生效（P0 不显示「无损」徽标）。

**前置差异修正（2026-12-18 代码实况核对，覆盖 §2 表）**：

| spec 原假设 | 实况 | 本 spec 修正 |
|---|---|---|
| box-media 引擎包已建 | 不存在；DEV-13 引擎在 `apps/web/src/workspaces/image-studio/engine/` | 引擎放 `apps/web/src/workspaces/audio-studio/engine/`（同模式），包化延后（同 DEV-13 §2.4 偏离） |
| media.worker.ts 已存在 | 不存在（仅 DEV-8 box.worker.ts） | P0 全主线程管线（分块处理；`decodeAudioData` 一次性解码例外），Worker 化随 DEV-15 |
| media-ui 组件已有 | 不存在 | 波形/选区/播放组件放 `workspaces/audio-studio/` 下 |
| 核心测试 164 | 206/206（DEV-13/15 后） | FR-16 口径更新为 206 不回退 |

**批次拆分（拍板）**：批一 = 引擎层（pcm/wav-writer/mp3-lame/decode/operations + 参数校验 + 单测 + lamejs 安装）；批二 = 波形组件 + AudioStudio 工作台 + 批量队列 + 历史/示例 + 探针 + 模块注册 + 收尾。§3.1 目录结构按上述落位调整；§3.2 主路径/兜底双轨简化为「decodeAudioData 单轨（主线程）」；§3.3 表仅保留 WAV/MP3 两行生效；FR-4 的 Opus/AAC 与 remux 条款顺延至 mediabunny 引入批（本 spec 批次二标注「延后」）；FR-1 双路径简化口径同上。

## 8.2 实施记录（2026-12-18，两批完成，未 commit）

### 8.2.1 批一：引擎层

- 依赖：`@breezystack/lamejs` 1.2.7（LGPL-3.0；npm `lamejs@1.2.1` 有 MPEGMode 未定义缺陷，node 实测复现后弃用，NOTICE.md 已登记）。ESM 包，`import('@breezystack/lamejs')` 动态加载成独立 chunk。
- `audio-studio/engine/types.ts`：AudioOp/参数契约/上限常量（≤300MB/2h/20 段/gap ≤5000ms）/SAMPLE_RATES/`audioOutputName`/`fmtDuration`。
- `pcm.ts`：peakOf/dbToGain/gainToDb、mixChannels（双→单均值、单→双复制）、resampleLinear（线性插值）、applyGain（钳 ±1）、applyFades（线性，首样本 0 起/尾样本 0 止）、sliceChannels、silenceChannels、floatToInt16/floatToInt24Packed。
- `wav-writer.ts`：`encodeWavBytes`（RIFF 头 16/24-bit + 交错写入）→ `encodeWav` Blob；estimateWavBytes。
- `mp3-lame.ts`：懒加载单例、1152 帧分块 encodeBuffer、进度回调、estimateMp3Bytes。
- `decode.ts`：`decodeAudioBlob`（AudioContext/webkitAudioContext + decodeAudioData → Float32 声道数组；失败中文报错）、`hasWebAudio`。
- `operations.ts`：`validateAudioParams`（静态）/`validateAgainstDuration`（解码后）/`processDecoded`（五 op 语义收敛，纯函数）/`encodeAudio`/`runAudioOp`（编排 + 进度 0.1/0.5/0.6-1.0 分段）。
- 单测 `tests/unit/media-audio-engine.test.ts` 17 例（量化/重采样/淡入淡出/WAV 头逐字段对拍/MP3 编码体积与码率同量级/校验边界/五 op 编排）。

### 8.2.2 批二：工作台与接线

- `engine/waveform.ts`：computePeaks（跨声道分桶 min/max）、waveCacheKey。
- `WaveformCanvas.vue`：DPR 感知 Canvas 绘制（峰值条/中线/时间刻度/选区外压暗/播放头），拖拽建选区（<0.05s 视为单击清除）、双击清除、ResizeObserver 重绘。
- `TransportBar.vue`：audio 元素播放/暂停、循环选区（timeupdate 出点回跳入点）、试听选区按钮、播放头 rAF 上抛。
- `store.ts`：`tb.audiostudio.history` ≤20 条仅元信息，lastTs 单调递增。
- `examples.ts`：脚本合成示例音频（8kHz 单声道 WAV：3s 和弦 ≈48KB / 10s 音序 ≈160KB，≤200KB 口径）。
- `AudioStudio.vue`：五 tab（转换/裁剪/拼接/音量/提取）+ 文件队列（点选切换波形预览）+ 波形区（选区自动回填 trim/extract 参数）+ 参数检查器 + 结果卡片 + 下载/打包 zip（复用 export-zip，入参放宽为结构化 `{outName, blob}`）。
- 接线：capabilities.ts `media.audio` 探针（AudioContext 存在→available）+「本地处理 · 不上传」徽标；host/registry.ts `audioModules` 五条（ui.workspace=audio-studio，hostInvoke 引导错误）；store.ts manifest 合并；workspaces-register.ts defineAsyncComponent 懒加载；settings/data-keys.ts 登记 `tb.audiostudio.history`（第 8 个 key）。

### 8.2.3 验证

- vitest **194/194**（批一 +17、批二 +7：波形/历史/示例/manifest/探针三态；settings key 数 7→8 同步更新）。
- build 门禁全绿：入口 **286.2KB ≤300KB**（wiring +1.5KB）、lamejs chunk **165KB 懒加载**、AudioStudio chunk 30.2KB、入口静态依赖无。
- vue-tsc 全量类型检查通过；核心零改动（本 spec 无 C++ 变更，ctest 206/206 基线不回退口径成立）。
- 浏览器手测留用户：音频全流程（拖入/波形选区/裁剪听感/拼接静音/标准化/视频提取/zip）。

### 8.2.4 偏离与踩坑

- 偏离（均按 §8.1 拍板口径实施，非实施期新增）：mediabunny 未引入（M4A 直通/OGG/AAC 编码延后）；WebCodecs 不依赖；主线程管线（Worker 化延后）；波形渐进/多级缩放简化为一次性分桶（10 分钟文件 jsdom 外实测待浏览器手测确认）。
- 踩坑：①jsdom Blob/File 均无 `arrayBuffer()`（FileReader 兜底，三次复发）；②`@breezystack/lamejs` 为 ESM，node require 得空对象须动态 import；其类型 `encodeBuffer` 返回与本地 `Int8Array` 声明冲突，放宽为 `ArrayBufferView & {length}`；③box-ui Switch 无 disabled prop；Slider modelValue 是 number（字符串态仅适用 Input）。

## 9. 评审记录与修订

| 日期 | 修订 | 说明 |
|---|---|---|
| 2026-12-17 | 初稿（draft） | 按 `plan/04` §5.2/§9/§10 DEV-14 起草；依赖 DEV-13 引擎基座（未实施，同为 draft）；代码实况核对自 2026-12-17 工作区：无 `media.audio.*` 模块、无音频解码/编码/波形实现、`media.worker.ts` 仅图片任务、无 mediabunny/lamejs 依赖 |
| 2026-12-18 | draft → approved | 用户拍板 §8.1：P0 按现实调整口径（主线程 WebAudio 解码单轨、WAV+MP3 输出、不引 mediabunny/WebCodecs、引擎在 apps/web、批一/批二拆分）；lamejs 接受；上限按建议；前置差异修正落盘（§2 表四项修正 + §3.2/§3.3/FR-1/FR-4 简化口径） |

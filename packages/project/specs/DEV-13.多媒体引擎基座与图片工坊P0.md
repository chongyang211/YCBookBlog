# 百宝箱 · DEV-13 多媒体引擎基座与图片工坊 P0 Spec

> 状态：`draft`（2026-12-17 起草，待评审拍板 §8）｜日期：2026-12-17｜阶段：V3-A（多媒体首期）｜预估：2 周
> 上游：`plan/04.多媒体处理设计方案.md`（v1 draft）§3 方案对比 / §4 总体架构 / §5.1 图片工坊 / §6 UI·UX / §7 manifest 与目录 / §9 分期 / §10 DEV-13；`plan/01.开发工具设计方案.md`（HostBridge、`impl`、manifest v2、`box-ui`）；`plan/03.文件助手设计方案.md`（实现落位判定规则）。
> 前置：DEV-6（`box-ui`、工作台/渲染器注册表、体积门禁）、DEV-7（worker `format:'es'`、JSON 实验室先例）、DEV-8/9（能力探针、工作台先例）、DEV-10-A（HostBridge TS 契约、`registerHostModules`、宿主模块调用分派）均已实施。
> 约束：不改 C ABI；不改核心既有模块契约；不新增网络请求；主 wasm ≤ 2MB（当前约 1.2MB，本 spec 增量 ≤ 100KB）；入口 JS ≤ 300KB、JS chunk ≤ 1MB；图片 WASM 编解码资产懒加载并登记 `NOTICE.md`；本地优先四条红线（全程本机、离线可用、能力诚实、隐私默认保护）。

---

## 1. 目标与非目标

### 1.1 目标

| # | 目标 | 验收口径 |
|---|---|---|
| G1 | `box-media` 引擎基座（纯 TS 包）：媒体类型、错误模型、能力探针、任务队列/并发池、可取消任务、产物注册表、预设/历史存储 | Vitest 单测覆盖队列/取消/重试/探针/参数校验/存储 |
| G2 | 媒体任务 Worker 池：任务在独立 Worker 执行，支持阶段进度、协作式取消与同步 WASM 任务强制取消（terminate 重建），主线程不冻结 | 取消后 ≤ 500ms 进入 `cancelled`；大图处理期间 UI 可交互 |
| G3 | 核心纯函数 `media.image.inspect`：从图片头部片段解析格式、尺寸、位深、透明/动画、方向、EXIF 摘要与 GPS 是否存在 | 核心单测覆盖 JPEG/PNG/WebP/GIF/BMP/AVIF 与畸形/截断输入；主 wasm 增量 ≤ 100KB |
| G4 | 图片处理 P0 管线与操作：压缩、格式转换、缩放、裁剪、旋转/翻转、EXIF 查看与清除、图片信息、Base64 互转 | 8 个 `media.image.*` 模块在工作台可用；支持格式见 §3.4 |
| G5 | 图片工坊 `image-studio`：拖放/选择/粘贴、预览画布、前后对比滑块、裁剪框、参数检查器、结果卡片、移动端适配、能力徽标、本地处理徽标 | 桌面 1440×900 与移动 390×844 主流程可完成；键盘可操作 |
| G6 | 批量队列：多文件、并发控制、单项失败隔离、重试、取消、批量导出（逐个下载 + zip，zip 方案见 §8-Q4） | 批量 20 张单张失败不影响其余；可取消单项/全部 |
| G7 | 预设、历史与示例：内置预设、自定义预设（本地）、最近记录（仅元信息，≤ 20 条）、内置示例素材一键体验 | 刷新后预设/历史保留；不持久化媒体 Blob |
| G8 | 能力探针与诚实降级：富能力对象（图片解码/编码格式清单）+ `media.image` 粗粒度探针接入 `capabilities.ts`；不支持的格式/编码禁用并说明 | 探针单测（mock 能力组合）；UI 徽标与实际一致 |
| G9 | 隐私与元数据：EXIF 面板 GPS 警示、一键清除（JPEG/PNG/WebP 无损段移除）、导出默认不写入 EXIF/GPS；全程无上传 | 抓包/网络面板 0 外发；清除后重新 inspect 无 GPS/EXIF 字段 |
| G10 | 工程接入与门禁：`mediaHostModules` 合并进 manifest、注册 `image-studio` 工作台与结果渲染器、新增 `fs.pickFiles`/`fs.saveFile` Web 能力、构建体积门禁与编解码资产登记 | `npm run test`、`npm run build` 全绿；资产体积报告可查 |

### 1.2 非目标（不在 DEV-13 实现）

- 音频工坊与视频工坊（DEV-14 / DEV-15）；视频/音频任何解码、波形、时间线能力；
- 图片 P1 能力：滤镜调色、水印、favicon、拼图/长图、九宫格切图、主色提取、SVG 栅格、动图拆合、相似图检测（DEV-16 / DEV-18）；
- 「压缩到目标大小（KB/MB）」二分编码（P1，本 spec 只做质量滑块 + 预估 + 实际结果）；
- 「保留原始 EXIF/ICC」开关（P1；本 spec 导出默认剥离元数据，见 §8-Q3）；
- 高级色彩管理（ICC 保留/转换、HDR、CMYK）与 16 位/浮点管线；
- HEIC/HEIF、JPEG XL（JXL）编解码（P1/P2，按体积评估后再定）；
- 动图（GIF/APNG/WebP 动画）逐帧处理：本 spec 解码取首帧并提示，不做动图输出；
- 桌面/移动原生文件对话框、系统分享、原生 FFmpeg sidecar（后续经 HostBridge 补齐；本 spec 只做 Web 标准文件路径）；
- 服务端处理、云同步、AI 超分/抠图/去水印（违反本地优先红线或非目标）；
- 图片编辑历史/撤销栈（本 spec 只做参数重置，不做像素级撤销）。

---

## 2. 现状与差距（2026-12-17 代码实况）

### 2.1 核心（`core/`）

| 项 | 现状 | DEV-13 动作 |
|---|---|---|
| `media` 分类 | `k_categories` 已有 `{"media","多媒体","🎬","图片与音视频轻处理","live",{}}` | 不动分类表 |
| 模块目录 | `core/src/modules/` 仅 `calc/devtools/network/security/text`，无 `media/` | 新增 `media/image_inspect.cpp` 并注册 `media.image.inspect` |
| 模块注册 | `BOX_REGISTER_MODULE` + `Module`（`id/category/title/params_json/result_json/invoke/ui_json`）；`build_manifest()` 输出 `ui` 可选字段 | 复用既有机制，不新增 ABI 字段 |
| 既有图片相关 | `devtools.codec` 提供 base64 编解码；`security.hash` 提供哈希；无图片解析 | Base64 复用 `devtools.codec`；EXIF/头部解析由 `media.image.inspect` 承担 |
| 体积与测试 | 核心单测 164/164；wasm 约 1.2MB（门禁 2MB） | 新增单测 `media_image_inspect_test.cpp`；wasm 增量 ≤ 100KB 并记录实测 |

### 2.2 前端（`frontend/`）

| 项 | 现状 | DEV-13 动作 |
|---|---|---|
| 工作区包 | `frontend/packages/` 有 `box-bridge`、`box-ui`；无 `box-media` | 新增 `box-media`（纯 TS，无 Vue） |
| 工作台 | `workspaces-register.ts` 已注册 `json-lab/codec-lab/security-lab/qr-studio/network-dns/network-domain`；无图片工作台 | 新增 `ImageStudio.vue` 并注册 `image-studio` |
| 宿主模块 | `host/registry.ts` 只有 4 个 `network.*` 模块；`store.ts` 用 `registerHostModules(box.list(), hostModules)` 合并；`ToolView` 对 `impl==='host'` 走 `hostInvoke` | 新增 `mediaHostModules` 合并进 `store.manifest`；`hostInvoke` 支持 `media.*` 分派 |
| HostBridge | `box-bridge/host-bridge.ts` 有 `HostBridge.has/call`、七类错误码、`createWebHostBridge(handlers)`；Web 内置仅 `net.*` 三项 | 新增 `fs.pickFiles` / `fs.saveFile` Web 实现（`apps/web/src/host/fs.ts` 注入 handlers） |
| 能力探针 | `capabilities.ts` 已有 `core/webcrypto/qr.decode/net.*`；三态 `available/limited/unavailable` | 注册 `media.image` 探针；工作台内展示富能力对象 |
| Worker | `workers/box.worker.ts`（wasm 单例）；Vite `worker.format='es'` 已配置 | 新增 `workers/media.worker.ts` 与可终止任务 Worker 池 |
| 体积门禁 | `scripts/check-bundle.mjs`：入口 ≤300KB，所有 JS chunk ≤1MB，CodeMirror 不入入口 | 增加 WASM/媒体资产登记表与报告（见 §8-Q8），不改入口/JS chunk 上限 |
| 依赖 | 无图片编解码依赖 | 新增图片 WASM 编码器依赖（懒加载，见 §3.5 / §8-Q1） |
| 结果渲染 | `registry/renderers` 已有 10+ 渲染器；`result.type` 归一化 | 新增 `media-artifact-list` 结果类型与轻量渲染器（工作台内用自有结果卡片） |
| 示例/历史 | `json-lab` / `qr-studio` 的 localStorage 历史先例（≤20 条） | 新增 `tb.imagestudio.history`、`tb.media.presets`、示例素材 |

### 2.3 缺口归 DEV-13 的映射

| plan/04 §5.1 / §9 功能行 | 现状 | DEV-13 动作 |
|---|---|---|
| 图片压缩 | 无 | Canvas 快路径 + WASM 编码器（G4 / §3.5） |
| 格式转换 | 无 | 同上；解码 `createImageBitmap`（G4） |
| 缩放 / 裁剪 / 旋转翻转 | 无 | OffscreenCanvas 管线 + 交互组件（G4/G5） |
| EXIF 查看与清除 | 无 | 核心 `inspect` + 宿主无损段移除（G3/G4/G9） |
| 图片信息 | 无 | `media.image.inspect` + 文件元信息（G3） |
| 图片 Base64 互转 | 核心 base64 已有 | 宿主包装 Data URL/变体；复用 `devtools.codec`（G4） |
| 批量队列 / 对比预览 / 导出 / 预设 / 历史 | 无 | `box-media` + `image-studio`（G1/G2/G5/G6/G7） |
| 能力探针 / 徽标 | 通用机制已有 | `media.image` 探针 + 工作台能力提示（G8） |

---

## 3. 总体设计

### 3.1 目录结构（新增/改动标 ★）

```text
core/
├─ src/modules/media/
│  └─ image_inspect.cpp              # ★ 新模块 media.image.inspect（纯函数，头部/EXIF 解析）
├─ tests/
│  └─ media_image_inspect_test.cpp   # ★ 核心单测（固定 base64 夹具 + 畸形/截断用例）
└─ CMakeLists.txt                    # ★ 加入 box_core 与 box_tests 源文件

frontend/
├─ packages/box-media/               # ★ 新增工作区包（纯 TS，无 Vue/DOM 渲染）
│  ├─ package.json                   #   name: box-media，exports "." -> src/index.ts
│  └─ src/
│     ├─ index.ts                    #   导出 createMediaEngine / 类型 / 错误码 / 常量
│     ├─ types.ts                    #   MediaInput/MediaMeta/MediaArtifact/TaskProgress/MediaError
│     ├─ errors.ts                   #   MediaError + code 枚举 + 用户可读文案映射
│     ├─ capabilities.ts             #   probeMediaCapabilities()：Worker/WASM/Canvas/OffscreenCanvas/
│     │                              #   createImageBitmap/OPFS/SAB + 图片解码/编码格式清单
│     ├─ registry.ts                 #   CodecRegistry：注册/探测/懒加载（动态 import）
│     ├─ queue.ts                    #   并发池、任务状态机、进度聚合、重试、取消
│     ├─ engine.ts                   #   createMediaEngine()：inspect/run/enqueueBatch/artifacts
│     ├─ worker-client.ts            #   主线程侧 Worker 池封装（创建/终止/重建/消息协议）
│     ├─ worker-runtime.ts           #   Worker 内任务执行入口（被 media.worker.ts 调用）
│     ├─ ops/
│     │  ├─ image.ts                 #   image.* op 参数校验/默认值/执行编排
│     │  └─ index.ts                 #   op 注册表（op id → 定义）
│     ├─ codecs/
│     │  ├─ image-canvas.ts          #   Canvas 编解码（png/jpeg/webp）
│     │  ├─ image-wasm.ts            #   WASM 编码器懒加载封装（jpeg/webp/avif/png，见 §3.5）
│     │  └─ index.ts
│     ├─ image/
│     │  ├─ inspect-head.ts          #   截取头部（≤512KB）→ 调核心 inspect
│     │  ├─ pipeline.ts              #   解码→方向应用→裁剪/缩放/旋转→编码
│     │  ├─ metadata-strip.ts        #   JPEG/PNG/WebP 无损移除元数据段
│     │  └─ estimate.ts              #   预估体积/输出尺寸/命名模板
│     └─ storage/
│        ├─ history.ts               #   tb.imagestudio.history（≤20 条，仅元信息）
│        └─ presets.ts               #   tb.media.presets（内置 + 自定义）
├─ apps/web/src/
│  ├─ workers/media.worker.ts        # ★ Worker 入口：import worker-runtime 并监听消息
│  ├─ media/
│  │  ├─ host-modules.ts             # ★ mediaHostModules（8 个 media.image.* manifest 条目）
│  │  └─ examples.ts                 # ★ 示例素材引用与示例参数
│  ├─ host/
│  │  ├─ registry.ts                 # ★ getHostBridge 注入 fs handlers；hostInvoke 支持 media.* 分派
│  │  └─ fs.ts                       # ★ Web 标准 fs.pickFiles / fs.saveFile 能力实现
│  ├─ workspaces/
│  │  ├─ ImageStudio.vue             # ★ 图片工坊工作台
│  │  ├─ image-studio/
│  │  │  ├─ operations.ts            #   8 个操作 tab 的定义/默认参数/预设映射
│  │  │  ├─ CropOverlay.vue          #   裁剪框（比例/手柄/键盘微调）
│  │  │  ├─ ImageCanvas.vue          #   预览画布（缩放/平移/棋盘格）
│  │  │  ├─ ResultPanel.vue          #   结果卡片：前后对比、体积、导出
│  │  │  └─ export.ts                #   下载/批量下载/zip（按 §8-Q4）
│  │  └─ media-ui/                   # ★ 后续音频/视频复用的通用媒体组件
│  │     ├─ MediaDropZone.vue
│  │     ├─ FileQueue.vue
│  │     ├─ BeforeAfter.vue
│  │     ├─ TaskProgress.vue
│  │     ├─ MetadataPanel.vue
│  │     └─ CapabilityNotice.vue
│  ├─ registry/workspaces-register.ts # ★ 注册 image-studio
│  ├─ registry/renderers/            # ★ 新增 media-artifact-list 渲染器
│  ├─ capabilities.ts                # ★ 注册 media.image 探针与徽标文案
│  ├─ store.ts                       # ★ manifest 合并 mediaHostModules
│  └─ public/media/examples/         # ★ 示例素材（脚本生成，≤2MB，登记来源）
└─ NOTICE.md                         # ★ 登记懒加载图片编解码依赖（名称/版本/许可证/来源/体积）
```

> `box-media` 不依赖 Vue；组件在 `apps/web`，便于后续 DEV-14/15 复用 `box-media` 引擎与 `media-ui` 组件。若后续音频/视频需要独立工作台，只需新增 `AudioStudio.vue`/`VideoStudio.vue` 并注册。

### 3.2 核心模块契约：`media.image.inspect`

**定位**：纯函数解析图片头部/元数据片段，不处理像素。宿主从 `File/Blob` 截取头部（默认前 256KB，最多 512KB）转 base64 传入；大文件不整块进核心。

**请求**：

```jsonc
{
  "base64": "<头部字节的 base64，解码后 ≤ 512KB>",
  "size": 1834201,            // 可选：完整文件字节数，用于判断头部是否完整
  "mime_hint": "image/jpeg"   // 可选：仅作诊断，不作为判定依据
}
```

**成功响应**（字段缺失时省略或为 `null`，`ok:true`）：

```jsonc
{
  "ok": true,
  "format": "jpeg",            // jpeg|png|webp|gif|bmp|avif|unknown
  "mime": "image/jpeg",
  "width": 1280,
  "height": 720,
  "bit_depth": 8,
  "has_alpha": false,
  "animated": false,
  "frames": 1,                 // 仅 GIF/APNG/动画 WebP/AVIF 能确定时输出；静态图为 1
  "orientation": 1,            // EXIF Orientation 1-8，无则 1
  "icc_present": true,
  "exif": {
    "present": true,
    "camera": "Apple iPhone 15 Pro",
    "lens": "iPhone 15 Pro back triple camera 6.765mm f/1.78",
    "date_time": "2026:01:02 03:04:05",
    "exposure_time": "1/120",
    "f_number": "f/1.8",
    "iso": 100,
    "focal_length": "6.8mm",
    "gps": { "present": true, "lat": 31.2304, "lon": 121.4737 },
    "dpi": { "x": 72, "y": 72 }
  },
  "scan": { "bytes": 262144, "complete": false }
}
```

**业务失败响应**（HTTP 语义的模块内失败，统一 `ok:false` + `error`）：

```jsonc
{ "ok": false, "error": "无法识别的图片格式" }
```

**解析口径**：

| 格式 | 解析内容（P0） |
|---|---|
| JPEG | SOI/SOF0/1/2（宽高、位深、分量→`has_alpha=false`）、APP1 `Exif\0\0`（TIFF 头大小端、IFD0/ExifIFD/GPS IFD 常用标签）、APP2 ICC 标记（`icc_present`）、APP1 XMP 忽略 |
| PNG | 签名、IHDR（宽高、位深、color type→`has_alpha`）、acTL（动画帧数）、eXIf（EXIF，按 TIFF 解析）、iCCP（`icc_present`） |
| WebP | RIFF/WEBP、VP8/VP8L/VP8X（宽高、alpha、动画标志 ANIM/ANMF）、EXIF chunk、ICCP chunk |
| GIF | 逻辑屏幕宽高、帧计数（遍历 Image Descriptor）、透明标志 |
| BMP | 文件头 + DIB 头（宽高、位深、压缩方式→是否含 alpha） |
| AVIF | `ftyp` brand（avif/avis）、在头部范围内扫描 `ispe` box 得宽高（扫不到时省略宽高，宿主可用 `createImageBitmap` 补） |

- **边界与防御**：base64 非法/解码后为空/超过 512KB → `ok:false` 明确错误；偏移/长度越界一律拒绝并返回错误，不越界读；嵌套 IFD/循环引用设上限（如 IFD 深度 ≤ 4、条目数上限）；字符串字段截断到合理长度（如 256 字节）并去除控制字符；GPS 坐标非法（超出 [-90,90]/[-180,180]）时 `gps.present` 仍为 true 但不给 lat/lon。
- **`scan.complete`**：请求带 `size` 且 `size <= decoded_bytes` 时为 true；否则 false，宿主 UI 可提示「元数据可能位于文件后部，未完整扫描」。
- **体积控制**：单文件纯 C++，无第三方依赖，增量目标 ≤ 100KB wasm（实测记录在实施摘要）。

> `media.image.base64` **不新增核心模块**：复用既有 `devtools.codec` 的 base64 能力，Data URL 解析/变体输出在宿主完成（与 plan/04 §1.4 口径一致）。

### 3.3 `box-media` 引擎契约（高层）

```ts
// types.ts（与 plan/04 §4.4 对齐，DEV-13 落最小可用集）
export type MediaKind = 'image' | 'audio' | 'video'
export type ImageFormat = 'jpeg' | 'png' | 'webp' | 'avif' | 'gif' | 'bmp' | 'unknown'

export interface MediaInput {
  id: string
  file: File | Blob
  name: string
  size: number
  mime: string
  kind: MediaKind
  meta?: MediaMeta
}

export interface MediaMeta {
  kind: MediaKind
  mime: string
  size: number
  width?: number
  height?: number
  format?: ImageFormat
  bitDepth?: number
  hasAlpha?: boolean
  animated?: boolean
  frames?: number
  orientation?: number
  iccPresent?: boolean
  exif?: ExifSummary
  scanComplete?: boolean
  warnings?: string[]
}

export interface ExifSummary {
  present: boolean
  camera?: string
  lens?: string
  dateTime?: string
  exposureTime?: string
  fNumber?: string
  iso?: number
  focalLength?: string
  gps?: { present: boolean; lat?: number; lon?: number }
  dpi?: { x?: number; y?: number }
}

export interface TaskProgress {
  taskId: string
  phase: 'prepare' | 'decode' | 'process' | 'encode' | 'finalize' | 'done'
  percent: number            // 0-100；不确定时为 -1
  processed?: number
  total?: number
  message?: string
}

export interface MediaArtifact {
  id: string
  name: string
  mime: string
  size: number
  blob: Blob
  meta?: MediaMeta
  role?: 'output' | 'preview' | 'thumbnail'
}

export interface MediaTaskHandle {
  id: string
  promise: Promise<TaskResult>
  cancel(): void
}

export interface MediaEngine {
  capabilities(force?: boolean): Promise<MediaCapabilities>
  inspect(input: MediaInput): Promise<MediaMeta>
  run(opts: RunOptions): MediaTaskHandle
  enqueueBatch(op: MediaOp, inputs: MediaInput[], params: Record<string, unknown>, opts?: BatchOptions): BatchHandle
  getArtifact(id: string): MediaArtifact | undefined
  release(ids: string[]): void
}
```

- **错误模型**（`MediaError.code`）：`UNSUPPORTED_INPUT` / `UNSUPPORTED_OUTPUT` / `CODEC_UNAVAILABLE` / `DECODE_FAILED` / `ENCODE_FAILED` / `INVALID_PARAMS` / `CANCELLED` / `OUT_OF_MEMORY` / `FILE_TOO_LARGE` / `NO_QUOTA` / `INTERNAL`；UI 按 code 给人类可读提示（不展示堆栈给普通用户，诊断信息可复制）。
- **参数校验**：每个 op 在 `ops/image.ts` 定义校验函数与默认值；越界立即抛 `INVALID_PARAMS`（如质量不在 1–100、裁剪矩形超出原图、旋转角度非 0/90/180/270），UI 同时就地提示。
- **产物注册表**：主线程 `Map<artifactId, MediaArtifact>` 持有 Blob；`release(ids)` 释放引用并撤销相关 ObjectURL；工作台切换/清空/卸载时释放；不把 Blob 放进 Vue `reactive` 深层代理（用 `shallowRef`/普通 Map）。
- **命名模板**：默认 `{name}-{op}.{ext}`（`name` 去扩展名，`op` 为 compress/convert/resize/crop/rotate/strip/base64 等短名）；重名追加 `-2`、`-3`。

### 3.4 图片处理 P0 能力与参数

**统一管线**（`image/pipeline.ts`）：

```text
输入 File/Blob
 → 头部解析（inspect-head：前 256KB → 核心 media.image.inspect；尺寸缺失时用 createImageBitmap 补）
 → 解码：createImageBitmap(file, { imageOrientation: 'from-image' })  // 已按 EXIF 方向转正
        （GIF/动画 WebP 取首帧并提示「动图仅处理首帧」）
 → 处理：OffscreenCanvas（不支持时退回主线程 canvas 分片；仍不可用则报 CODEC_UNAVAILABLE）
        drawImage 缩放/裁剪/旋转/翻转 → 输出 ImageBitmap/Canvas
 → 编码：Canvas 快路径（jpeg/png/webp）或 WASM 编码器（精细参数/AVIF；按 CodecRegistry 懒加载）
 → 元数据：默认不写入 EXIF/GPS（Canvas 与 WASM 编码器输出天然不含原 EXIF）
 → 组装 Blob → 产物元信息（实际宽高/体积/耗时）→ 回传主线程
```

**P0 操作与参数**：

| 模块 id | 操作 | 参数（默认值） | 说明 |
|---|---|---|---|
| `media.image.compress` | 图片压缩 | `format: 'webp'`（jpeg/webp/avif/png）、`quality: 80`（1–100）、`background: '#ffffff'`（透明转 JPEG 时用） | 输出体积对比；预估标注「预估」，运行后显示实际 |
| `media.image.convert` | 格式转换 | `format`（必填：jpeg/png/webp/avif）、`quality: 85`、`background` | 透明通道转 JPEG 时铺背景色并提示；`format` 与源格式相同且参数未变时提示无需转换（仍允许重新编码） |
| `media.image.resize` | 缩放 | `width?`、`height?`、`fit: 'contain'`（contain/exact）、`allowUpscale: false`、`background` | UI 支持像素/百分比/长边约束并换算为宽高；`allowUpscale=false` 时目标超过原尺寸按原尺寸处理并提示 |
| `media.image.crop` | 裁剪 | `x`、`y`、`width`、`height`（源图显示方向像素坐标，整数，≥1 且在界内） | 坐标系 = EXIF 方向应用后的显示坐标系；输出 `orientation=1` |
| `media.image.rotate` | 旋转/翻转 | `rotate: 0`（0/90/180/270 顺时针）、`flipH: false`、`flipV: false` | 先旋转后翻转；输出宽高随 90/270 互换 |
| `media.image.exif` | EXIF 查看与清除 | `action: 'view' \| 'strip'` | `view` 走核心 inspect；`strip` 对 JPEG/PNG/WebP 做无损段移除（不重编码）；GIF/BMP 提示无常规 EXIF 或建议转换导出 |
| `media.image.info` | 图片信息 | 无（或 `action: 'info'`） | 返回格式/尺寸/位深/透明/动画帧/EXIF 摘要/ICC 是否存在/文件大小；不做哈希（可跳转 `security.hash`） |
| `media.image.base64` | 图片 Base64 互转 | `direction: 'encode' \| 'decode'`、`variant: 'dataurl' \| 'plain' \| 'css' \| 'html'`、`text?`（decode 时） | encode 用 `FileReader.readAsDataURL`；decode 校验 Data URL/纯 base64 → Blob 预览并另存为图片；显示体积膨胀提示（约 +33%）；底层 base64 校验复用 `devtools.codec` |

**格式支持（P0）**：

| 方向 | 格式 | 实现 |
|---|---|---|
| 解码 | PNG / JPEG / WebP / GIF（首帧）/ BMP | `createImageBitmap`（浏览器内建） |
| 解码 | AVIF | 仅当探针 `image.decode` 含 `avif`（内核支持）；否则 `UNSUPPORTED_INPUT` 并提示 |
| 编码 | PNG / JPEG / WebP | Canvas 快路径（`OffscreenCanvas.convertToBlob` 或主线程 `toBlob`）；WASM 编码器用于精细质量/一致性（按 §3.5） |
| 编码 | AVIF | WASM 编码器（懒加载）；探针不可用时禁用并提示 |
| 不支持 | HEIC/HEIF、JXL、TIFF 等 | `UNSUPPORTED_INPUT` 明确提示「当前版本不支持该格式」 |

**EXIF 方向**：解码统一使用 `imageOrientation: 'from-image'`，后续裁剪/缩放坐标均为显示方向；核心 `inspect` 返回的 `orientation` 仅用于展示与判断（如提示「已自动应用方向」）。

### 3.5 编解码器注册表与图片 WASM 资产

```ts
// registry.ts
export interface CodecEntry {
  id: string                        // 'image-encode-jpeg' / 'image-encode-webp' / 'image-encode-avif' / 'image-encode-png'
  kind: 'image'
  formats: string[]                 // ['jpeg'] 等
  mode: 'encode' | 'decode'
  license: string
  source: string                    // 包名/仓库
  load(): Promise<CodecModule>      // 动态 import()，独立 chunk
}
```

- **P0 注册**：`image-encode-jpeg`（MozJPEG 系，可选）、`image-encode-webp`、`image-encode-avif`（P0 必需）、`image-encode-png`（OxiPNG/PNG 编码，可选）。优先采用维护中的 **@jsquash 系列**（Squoosh 编解码器的 ESM/WASM 分支包，Apache-2.0，具体包名/版本/API 实施前用 npm 核实并登记）；若某编码器包不可用/不兼容 Vite Worker，则回退为 Canvas（jpeg/png/webp）或自封装 Squoosh codec wasm；AVIF 若无法满足体积/耗时预算，按 §8-Q1 降级为 P1。
- **加载策略**：动态 `import()` 仅在实际选择对应输出格式时触发；编码器实例在 Worker 内模块级缓存复用；加载阶段进度 `phase:'prepare', percent:-1`（不定进度），UI 显示「正在加载编码器…」。
- **失败回退**：WASM 编码器加载失败或编码异常 → 对 jpeg/png/webp 尝试 Canvas 编码（若参数可表达）并给 `warnings`；AVIF 失败 → `ENCODE_FAILED` 并提示改用 WebP/JPEG。
- **体积登记**：`check-bundle.mjs` 增加媒体资产登记表（路径、来源包、许可证、上限），构建时打印实测体积；WASM 文件不按 JS chunk 1MB 门禁误判（见 §8-Q8）。

### 3.6 Worker 池、任务与取消

```text
主线程 MediaEngine
  ├─ Worker 池：默认大小 min(2, max(1, hardwareConcurrency-1))，每个 Worker 同时只跑 1 个任务
  ├─ 任务状态：queued → running(phase, percent) → done | failed | cancelled
  ├─ 进度：Worker 每 ≤100ms 推送一次；主线程按阶段权重合成总进度（prepare 5% / decode 25% /
  │        process 20% / encode 45% / finalize 5%，按操作裁剪）
  ├─ 协作式取消：run 消息后主线程置 cancel 标志；Worker 在阶段/块边界检查，抛出 CANCELLED
  └─ 强制取消：若任务处于同步 WASM 编码/解码中（无法协作中断），主线程直接 worker.terminate()，
       任务标记 cancelled，销毁旧 Worker 并按需重建新 Worker（池保持容量）
```

**Worker 消息协议**：

```ts
type WorkerRequest =
  | { type: 'probe' }
  | { type: 'inspect'; reqId: string; file: File | Blob; name: string; size: number }
  | { type: 'run'; taskId: string; op: MediaOp; file: File | Blob; name: string; params: unknown }
  | { type: 'cancel'; taskId: string }
  | { type: 'release'; artifactIds: string[] }

type WorkerEvent =
  | { type: 'progress'; taskId: string; progress: TaskProgress }
  | { type: 'done'; taskId: string; result: TaskResult }
  | { type: 'error'; taskId: string; error: { code: MediaErrorCode; message: string } }
  | { type: 'probe-result'; capabilities: MediaCapabilities }
```

- **Worker 内核心调用**：`inspect-head` 需要核心 wasm。Worker 内不共享主线程 wasm 实例；为控制体积/启动成本，`box-media` 的 Worker 通过 `apps/web` 注入的 `coreInvoke` 适配器调用（方案 A：Worker 内独立 `WasmBox.load` 单例，仅首次 inspect 时懒初始化；方案 B：inspect 在主线程调用核心，头部 base64 很小不阻塞）。**建议方案 A**：Worker 内按需加载 wasm 工厂（与 `box.worker.ts` 同款加载方式，但独立实例）；若 Worker 内加载成本不可接受，回退方案 B 并在 spec 实施记录说明。实现前在 plan 阶段用实测决定（见 §8-Q7）。
- **主线程兜底**：`OffscreenCanvas` 不可用时 Worker 内无法绘制 → 任务在主线程用 `<canvas>` 分片执行（仅小图允许，大图提示能力受限）；该路径在能力探针标 `limited`。
- **内存释放**：任务 finally 中 `ImageBitmap.close()`、清空 canvas 引用、释放中间 Blob；主线程 `release()` 撤销 ObjectURL。

### 3.7 能力探针

**富能力对象**（`probeMediaCapabilities()`，结果缓存于模块级，`force` 可重测）：

```ts
export interface MediaCapabilities {
  worker: boolean
  wasm: boolean
  offscreenCanvas: boolean
  createImageBitmap: boolean
  opfs: boolean
  sharedArrayBuffer: boolean
  image: {
    decode: string[]     // 实测可解码：'png'|'jpeg'|'webp'|'gif'|'bmp'|'avif'
    encode: string[]     // 实测可编码：'png'|'jpeg'|'webp'|'avif'
    wasmEncoders: string[] // 已注册的 WASM 编码器（不预加载 wasm，只按注册表能力声明）
  }
}
```

- 探测方式：`typeof Worker`、`typeof WebAssembly`、`typeof OffscreenCanvas`、`typeof createImageBitmap`、`navigator.storage?.getDirectory`、`typeof SharedArrayBuffer !== 'undefined' && crossOriginIsolated`；图片编码用 1×1 测试图尝试 `convertToBlob({type})` 并核对返回 Blob 的 `type`；AVIF 编码以注册表声明 + 首次加载结果更新。
- `capabilities.ts` 新增粗粒度探针 `media.image`：具备 `Worker && WebAssembly && createImageBitmap` 为 `available`；缺 `OffscreenCanvas` 但有 canvas 为 `limited`；否则 `unavailable`。`media.image.*` 模块 manifest 的 `capabilities` 均为 `['media.image']`；`computeModuleBadges` 对 `media.` 前缀给徽标文案「本地处理」（不显示「需联网」）。

### 3.8 HostBridge 文件能力（Web 标准路径）

在 `apps/web/src/host/fs.ts` 实现两个 capability，经 `createWebHostBridge` handlers 注入 `getHostBridge()`：

```ts
// fs.pickFiles
// 入参: { accept?: string[]; multiple?: boolean }
// 返回: { files: Array<{ file: File; name: string; size: number; type: string }> }
// 实现: 动态创建 <input type=file accept=... multiple> 并 click()；必须在用户手势内调用；
//       用户取消 → 返回 { files: [] }（不视为错误）

// fs.saveFile
// 入参: { name: string; mime: string; blob: Blob }
// 返回: { saved: boolean; method: 'picker' | 'download' }
// 实现: 用户手势内优先 showSaveFilePicker（存在时）写入；不可用/拒绝则 <a download> + ObjectURL 触发下载；
//       触发后 revokeObjectURL（延迟释放）
```

- **边界**：`fs.saveFile` 仅主线程可用（Worker 无 DOM/用户手势）；批量导出循环调用可能被浏览器拦截多次下载 → UI 提示改用 zip 或逐项点击导出。
- **原生端**：Tauri/Capacitor 的原生对话框/分享/文件系统适配不在 DEV-13；Web 标准路径在 WebView 中可用性在冒烟时记录（下载行为若受限，记为已知缺口，后续通过 HostBridge 原生实现补齐）。
- **粘贴截图**：不新增能力，`MediaDropZone` 监听 `paste` 事件从 `clipboardData.files/items` 取图片。

### 3.9 工作台与 manifest 接入

**manifest 条目**（`apps/web/src/media/host-modules.ts`，经 `registerHostModules` 合并）：

| 模块 id | 标题 | `ui.workspace` | `ui.workspaceProps.op` | 结果类型 |
|---|---|---|---|---|
| `media.image.compress` | 图片压缩 | `image-studio` | `compress` | `media-artifact-list` |
| `media.image.convert` | 图片格式转换 | `image-studio` | `convert` | `media-artifact-list` |
| `media.image.resize` | 图片缩放 | `image-studio` | `resize` | `media-artifact-list` |
| `media.image.crop` | 图片裁剪 | `image-studio` | `crop` | `media-artifact-list` |
| `media.image.rotate` | 图片旋转翻转 | `image-studio` | `rotate` | `media-artifact-list` |
| `media.image.exif` | EXIF 查看与清除 | `image-studio` | `exif` | `media-artifact-list` |
| `media.image.info` | 图片信息 | `image-studio` | `info` | `media-artifact-list` |
| `media.image.base64` | 图片 Base64 互转 | `image-studio` | `base64` | `media-artifact-list` |

- 每个条目：`category:'media'`、`impl:'host'`、`capabilities:['media.image']`、`platforms:['web','desktop','mobile']`、`tags`（中文搜索词）、`params` 给简版通用描述（工作台自渲染完整参数；通用表单仅作回退/搜索展示）。
- **工作台挂载**：`registerWorkspace('image-studio', ImageStudio)`；`ImageStudio` 读取 `module.ui.workspaceProps.op` 激活对应 tab；切换 tab 不丢当前文件与预览；命令面板搜索 `media.image.*` 打开工作台并定位 tab。
- **结果渲染器**：`registry/renderers` 注册 `media-artifact-list` 渲染器，展示产物元信息列表（名称/类型/大小/尺寸/耗时），无 Blob 时提示在工作台查看；工作台内用自有 `ResultPanel`。
- **调用分派**：`hostInvoke` 增加 `media.*` 分支，委托给 `media/host-modules.ts` 的 `invokeMediaModule(moduleId, request, opts)`（通用卡片回退路径时能跑通；工作台直接调用 MediaEngine，不经过 `hostInvoke`）。

### 3.10 图片工坊交互与组件（对齐 plan/04 §6）

- **布局（桌面）**：顶栏（媒体 / 图片工坊 · 操作 tab：压缩 / 转换 / 缩放 / 裁剪 / 旋转 / EXIF / 信息 / Base64 · 能力徽标 · 本地处理徽标）→ 三栏：左侧文件队列、中央预览画布、右侧参数检查器；底部信息条（原→后尺寸/体积/耗时）与批量条。
- **空态**：`MediaDropZone`（拖入/点击选择/粘贴截图）+ 一句「本机处理，不上传；支持批量」+ 示例按钮。
- **预览**：`ImageCanvas`（滚轮/双指缩放 10%–800%、拖动平移、适应窗口/100%、透明棋盘格）；`BeforeAfter` 分割滑块 + 并排 + 按住看原图。
- **裁剪/旋转**：`CropOverlay`（比例预设 自由/1:1/4:3/16:9/3:4/9:16/原图比例、8 手柄、九宫格、方向键 1px/Shift 10px、Enter 确认/Esc 取消）；旋转 90° 步进与翻转按钮。
- **EXIF 面板**：分组展示相机/拍摄参数/时间/位置/文件；GPS 红色警示 + 「清除位置信息」/「清除所有元数据」；无 EXIF 显示说明；`scan.complete=false` 时提示可能未完整扫描。
- **Base64 区**：图片→Base64（Data URL / 纯 Base64 / CSS / HTML 片段切换，体积对比，复制/下载 `.txt`）；Base64→图片（粘贴文本，校验后预览并另存）。
- **批量**：左侧队列项状态徽标（待处理/处理中/完成/失败/已取消/不支持）；「全部应用」「重试失败」「取消全部」「全部导出」「导出 zip」；汇总成功/失败数与节省空间。
- **移动端（<768px）**：顶栏操作下拉；预览 → 分段（参数/队列/结果）→ 吸底主按钮；裁剪手柄触控热区 ≥44px；参数用底部抽屉。
- **可访问性**：所有拖放/裁剪/对比有键盘或按钮等价入口；进度 `role=progressbar`（不定进度不伪造百分比）；状态用 `aria-live=polite`；对比度 AA；尊重 `prefers-reduced-motion`。
- **快捷键**：`⌘/Ctrl+Enter` 应用当前操作；`⌘/Ctrl+S` 导出当前结果；`Esc` 取消裁剪/关闭弹层；`⌘/Ctrl+Z` 仅重置参数（不做像素撤销）。

### 3.11 预设、历史与示例

- **内置预设**（`tb.media.presets` 内置部分，可覆盖）：网页 WebP 80、JPEG 80、AVIF 60、PNG 无损、长边 1920、长边 1280、头像 640×640、1080×1080；自定义预设增删改存 `tb.media.presets`（localStorage，仅参数，不存文件）。
- **历史**（`tb.imagestudio.history`，≤20 条）：`{ ts, op, fileName, inputSize, outputSize, paramsSummary }`；不存 Blob/图片内容；点击恢复参数并提示重新选择文件；可单删/清空。
- **示例素材**：`public/media/examples/` 放 1 张约 100–200KB 的示例照片（含 EXIF 方向与 GPS 测试字段，脚本生成）+ 1 张透明 PNG 小图；总计 ≤2MB；生成脚本入库可复现，来源/许可登记；空态「用示例试一下」加载到工作台。

---

## 4. 功能需求（FR）

| FR | 需求 | 关联 |
|---|---|---|
| FR-1 | `box-media` 引擎基座：类型/错误码/任务状态机/产物注册表/参数校验；`run` 与 `enqueueBatch` 返回可取消句柄；产物释放可撤销 ObjectURL | G1 |
| FR-2 | Worker 池：任务在独立 Worker 执行，进度节流 ≤100ms 并带阶段；协作式取消在阶段边界生效；同步 WASM 任务取消触发 `terminate()` 并重建 Worker；UI 不冻结 | G2 |
| FR-3 | 能力探针：`probeMediaCapabilities()` 返回富能力对象；`capabilities.ts` 注册 `media.image` 三态；工作台顶部展示能力提示与不支持格式的禁用说明 | G8 |
| FR-4 | 核心 `media.image.inspect`：按 §3.2 契约解析 JPEG/PNG/WebP/GIF/BMP/AVIF 头部与 EXIF 摘要；非法 base64/超限/截断/畸形输入返回 `ok:false` 且不崩溃；`scan.complete` 正确 | G3 |
| FR-5 | 图片解码与管线：`createImageBitmap({imageOrientation:'from-image'})` 应用方向；动图取首帧并提示；`OffscreenCanvas` 不可用时主线程 canvas 兜底或明确报错；大图按 §8-Q7 上限处理 | G4 |
| FR-6 | 压缩与格式转换：输出 jpeg/png/webp/avif（能力允许时）；质量 1–100 校验；透明转 JPEG 背景色生效；编码器懒加载、失败回退/报错；结果返回实际尺寸/体积/耗时 | G4 |
| FR-7 | 缩放/裁剪/旋转：宽高/比例校验与越界拦截；不放大默认生效并可勾选允许；裁剪坐标基于显示方向像素且在界内；旋转 0/90/180/270 先旋转后翻转；输出尺寸正确 | G4 |
| FR-8 | EXIF 查看与清除：`view` 展示核心 inspect 结果；`strip` 对 JPEG/PNG/WebP 无损移除元数据段（不重编码，像素不变）；其他格式给明确提示 | G4/G9 |
| FR-9 | 图片信息与 Base64：信息展示格式/尺寸/位深/透明/动画/EXIF 摘要/ICC/大小；Base64 编码支持四种变体与体积对比；解码校验后预览并另存；非法输入报错 | G4 |
| FR-10 | 图片工坊 UI：拖放/选择/粘贴、预览画布、前后对比、裁剪框、参数检查器、结果卡片、移动端布局、快捷键、可访问性（§3.10） | G5 |
| FR-11 | 批量队列：多文件添加/移除/清空、并发控制、单项失败隔离、重试、取消单项/全部、汇总、逐个导出与 zip 导出（zip 按 §8-Q4） | G6 |
| FR-12 | 预设/历史/示例：内置与自定义预设（localStorage）、历史 ≤20 条仅元信息、示例一键加载（§3.11） | G7 |
| FR-13 | 隐私：页面常驻「本地处理 · 不上传」；导出默认不写入 EXIF/GPS；EXIF 面板 GPS 警示；处理过程不发起任何网络请求；历史不存媒体内容 | G9 |
| FR-14 | HostBridge `fs.pickFiles` / `fs.saveFile` Web 实现：用户手势内可用；取消选择返回空列表；保存优先 `showSaveFilePicker`，否则 `<a download>`；Worker 内不调用 | G5/G6 |
| FR-15 | manifest/工作台/渲染器/调用分派：8 个 `media.image.*` 宿主模块合并进 manifest；`image-studio` 注册与 `workspaceProps.op` 定位；`media-artifact-list` 渲染器；`hostInvoke` 支持 `media.*` 回退调用 | G10 |
| FR-16 | 工程门禁与测试：核心单测、Vitest 单测、构建体积门禁（入口/JS chunk/主 wasm/媒体资产登记表）、`NOTICE.md` 登记；示例素材入库 | G10 |

---

## 5. 测试点

### 5.1 核心单测（`core/tests/media_image_inspect_test.cpp`，GoogleTest）

- **JPEG**：无 EXIF 基线（SOF0 宽高/位深）；含 EXIF（相机/镜头/时间/曝光/ISO/焦距/方向=6/DPI）；含 GPS（合法坐标）；含 ICC（`icc_present=true`）；EXIF 位于头部片段内但 `size` 更大（`scan.complete=false`）；SOF2 渐进式。
- **PNG**：RGBA（`has_alpha=true`）与 RGB（false）；位深 16；eXIf chunk；iCCP；acTL 动画帧数（`animated=true, frames=N`）；大 chunk 长度越界防御。
- **WebP**：VP8X（宽高/alpha/动画标志）；VP8L 简单有损/无损；EXIF chunk；ICCP chunk；RIFF 长度异常防御。
- **GIF**：逻辑屏幕尺寸、多帧计数、透明标志；截断数据防御。
- **BMP**：24 位/32 位（alpha）、宽高与位深。
- **AVIF**：`ftyp avif` + `ispe` 宽高；无 `ispe` 时 `ok:true` 且省略宽高（不崩溃）。
- **异常输入**：空 base64、非法 base64、解码后为空、超过 512KB、未知格式（`ok:false`）、头部截断在签名/尺寸字段中间、IFD 偏移指向越界/循环、GPS 坐标超范围、控制字符清洗；全部返回 `ok:false` 或清洗后的安全字段，**不得崩溃/越界**。
- **回归**：`modules_test` 确认 `media.image.inspect` 出现在 manifest 且 `category=media`；既有 164 个测试保持全绿。

### 5.2 前端单测（Vitest，`frontend/apps/web/tests/unit/` 或 `box-media` 测试）

- `media-engine.test.ts`：队列并发上限、任务状态流转、进度聚合、单项失败隔离、重试、取消（协作式 + 模拟同步任务触发 terminate 重建）、产物注册/释放。
- `media-params.test.ts`：8 个 op 参数校验边界（quality 0/101、裁剪矩形越界/零宽、旋转非法角度、不放大逻辑、目标尺寸换算、命名模板与重名）。
- `media-capabilities.test.ts`：探针各能力组合（无 Worker / 无 WebAssembly / 无 OffscreenCanvas / 无 createImageBitmap / 编码 type 不支持）→ 三态与格式清单正确。
- `media-metadata-strip.test.ts`：极小 JPEG（APP1 EXIF）/PNG（eXIf+tEXt）/WebP（EXIF chunk）夹具移除后核心 inspect 不再含 EXIF/GPS，非元数据字节不变（或可被解码且尺寸一致）；不支持的格式提示。
- `media-base64.test.ts`：Data URL 解析/纯 base64/CSS/HTML 变体输出、非法 base64、体积估算、与核心 `devtools.codec` 往返一致。
- `media-storage.test.ts`：历史 ≤20 条淘汰/单删/清空、预设增删改与持久化（localStorage mock）、不存 Blob。
- `media-host-bridge.test.ts`：`fs.pickFiles` 取消返回空列表、`fs.saveFile` 优先 picker/回退 download（mock）、`mediaHostModules` 合并进 manifest 且 `ui.workspace='image-studio'`、`hostInvoke` 分派 `media.*`。

### 5.3 浏览器冒烟（手测/抽检）

- 进入 `image-studio`：空态拖放/选择/粘贴截图；示例一键加载；能力徽标与本地处理徽标显示。
- 压缩：JPEG → WebP 80，前后对比滑块拖动流畅，结果体积/节省比例/耗时正确，导出文件可打开且无 EXIF。
- 转换：JPEG → AVIF（支持时）与 PNG → JPEG（透明背景色提示）。
- 缩放/裁剪/旋转：裁剪框比例与键盘微调；输出尺寸与预览一致；EXIF 方向=6 的示例图裁剪坐标正确。
- EXIF：示例图显示 GPS 警示；清除元数据后导出，重新 inspect 无 EXIF/GPS；`strip` 后像素/尺寸不变。
- Base64：编码四种变体与体积对比；粘贴 Data URL 解码预览并另存。
- 批量：3 张图片队列、并发、单张失败（如伪造不支持格式）不影响其余、重试、取消、导出/zip。
- 取消：大图处理中点击取消，≤500ms 状态变 cancelled，Worker 重建，后续任务可继续。
- 移动端 390×844：拖放区/预览/参数抽屉/裁剪/导出可用。
- 网络：DevTools Network 全程 0 外发请求（页面资源加载除外）。
- 体积门禁：`npm run build` 全绿，入口 ≤300KB、JS chunk ≤1MB、主 wasm ≤2MB、媒体资产报告与登记一致。

---

## 6. 验收标准（AC）

| # | 标准 | 对应 |
|---|---|---|
| AC-1 | `npm run test`（核心 164+新增、前端既有+新增）全绿；核心新增 `media_image_inspect_test` 全过 | G3/FR-4/FR-16 |
| AC-2 | `npm run build` 全绿；check-bundle 入口 ≤300KB、JS chunk ≤1MB、主 wasm ≤2MB（实测增量 ≤100KB）；媒体 WASM 资产登记表与实测体积一致 | G10/FR-16 |
| AC-3 | 8 个 `media.image.*` 操作在工作台可用；参数校验/越界提示正确；结果元信息（尺寸/体积/耗时）与实际一致 | G4/FR-6/FR-7 |
| AC-4 | 压缩/转换输出格式在能力允许时正确；AVIF 编码器懒加载且失败可回退/明确报错；不支持的格式明确提示不静默 | G4/FR-6 |
| AC-5 | 前后对比、裁剪框、旋转/翻转、EXIF 查看与清除、Base64 互转交互符合 §3.10；移动端主流程可用 | G5/FR-8/FR-9/FR-10 |
| AC-6 | 批量 20 张队列：并发生效、单张失败隔离、重试、取消单项/全部、导出与 zip（按 §8-Q4）可用 | G6/FR-11 |
| AC-7 | 取消 ≤500ms 生效；同步 WASM 任务取消后 Worker 重建且后续任务正常；处理期间 UI 可交互 | G2/FR-2 |
| AC-8 | 隐私：全程无外发请求；导出默认无 EXIF/GPS；`strip` 后核心 inspect 无 EXIF/GPS；历史不存媒体 Blob | G9/FR-13 |
| AC-9 | manifest 含 8 个 `media.image.*` 条目且 `ui.workspace='image-studio'`；工作台注册、命令面板可达、`media-artifact-list` 渲染器可用；`media.image` 能力探针与徽标正确 | G8/G10/FR-3/FR-15 |
| AC-10 | 文档同步：`README` 当前状态、`plan/04` §9/§10 实施状态、`NOTICE.md` 依赖登记、本 spec 修订记录 | — |

---

## 7. 风险与对策

| 风险 | 对策 |
|---|---|
| 图片 WASM 编码器（@jsquash 等）包体超预算或与 Vite Worker 集成不顺 | 按编码器拆包懒加载；实施前先做单包体积/Worker 实测；单包超 §8-Q8 上限或集成受阻时，jpeg/png/webp 退回 Canvas，AVIF 按 §8-Q1 降级并在 UI 标灰 |
| AVIF 编码在移动端慢/内存高 | 12MP 单张目标 ≤5s（不含首次加载）；超时/失败给明确错误；移动端限制输入像素数（如 >24MP 提示先缩放）；不预加载 |
| 大图（>50MP）解码 OOM | 输入像素/大小上限检查；超限提示先缩放/裁剪；捕获 `RangeError`/OOM 转 `OUT_OF_MEMORY`；及时释放 ImageBitmap/Canvas |
| 无 `OffscreenCanvas` 的内核（旧 Safari/WebView） | 能力探针标 `limited`；主线程 canvas 兜底处理小图；大图提示限制；不静默失败 |
| EXIF 解析器遇畸形/恶意文件崩溃 | 所有偏移/长度边界检查；深度/条目上限；固定夹具 + 畸形用例单测；核心纯函数隔离，主线程不直接解析二进制 |
| EXIF 方向与裁剪坐标错位 | 统一 `imageOrientation:'from-image'` 解码后坐标系；单测/冒烟用 orientation=6 示例图核对裁剪输出尺寸与像素区域 |
| 元数据无损清除破坏文件（段顺序/填充字节） | JPEG 按 APPn 段边界移除（保留 APP0/JFIF 与必需段）；PNG 按 chunk 移除并保持 CRC 重算/长度；WebP 重写 RIFF 长度与 VP8X 标志位；夹具单测 + 核心 inspect 复验 + 解码验证 |
| 浏览器拦截多次下载 | 批量导出优先 zip；逐个下载前提示；桌面/移动原生保存后续补 |
| Worker 内加载核心 wasm 成本/双实例内存 | 实测决定 Worker 内加载或主线程 inspect 方案（§3.6）；inspect 头部 ≤512KB 本身极轻；单例缓存 |
| 体积门禁把 WASM 资产当 JS chunk 误判 | check-bundle 增加媒体资产登记表与独立上限，构建输出体积报告；不改 JS chunk 门禁 |
| 示例素材版权 | 脚本生成（纯色/渐变/合成照片式图案 + 写入 EXIF 测试字段），脚本入库可复现，登记来源 |
| 历史/预设 localStorage 污染或超限 | 读写 try/catch 降级；固定 key 与版本；损坏数据回退默认；不存媒体内容 |

---

## 8. 待确认事项（评审拍板）

| # | 事项 | 建议口径 | 影响 |
|---|---|---|---|
| Q1 | 图片 WASM 编码器选型与 AVIF 是否 P0 必做 | 优先 `@jsquash` 系列（jpeg/webp/avif/png/oxipng，实施前核实包名/版本/API）；PNG/JPEG/WebP 保留 Canvas 回退；AVIF 编码为 P0 目标，若单包超 3MB 或 12MP 单张 >5s 则降级 P1 并在 UI 标灰 | G4/体积/工期 |
| Q2 | P0 格式范围 | 解码 PNG/JPEG/WebP/GIF(首帧)/BMP + 内核支持时的 AVIF；编码 PNG/JPEG/WebP/AVIF；HEIC/JXL 不做 | 功能边界与验收 |
| Q3 | 元数据默认策略 | P0 导出默认剥离 EXIF/GPS 等元数据（UI 明示）；`media.image.exif` 提供 JPEG/PNG/WebP 无损清除；「保留原始 EXIF」开关与 ICC 保留放 P1 | 隐私/摄影用户预期 |
| Q4 | 批量导出 zip 方案 | 优先复用 `files` 的 zip 能力（尚未实施）；若未就绪则 DEV-13 用 `fflate`（MIT）懒加载打包，后续切换；同时保留逐个下载 | G6 依赖 |
| Q5 | 工作台与 manifest 组织 | 单个 `image-studio` 工作台承载 8 个 op；manifest 为每个 op 注册条目（`ui.workspaceProps.op` 定位 tab）；经 `mediaHostModules` 合并 | 路由/命令面板 |
| Q6 | HostBridge 文件能力范围 | DEV-13 只做 Web 标准 `fs.pickFiles` / `fs.saveFile`（input/download，优先 `showSaveFilePicker`）；Tauri/Capacitor 原生对话框/分享/文件系统后续补；返回值可携带 `File/Blob`（同进程对象，不走 JSON） | 六端能力与验收 |
| Q7 | Worker 内核心 inspect 方案与输入上限 | 方案 A（Worker 内按需加载 wasm 单例）优先，实施前实测；不可行则方案 B（主线程 inspect 头部 ≤512KB）。输入上限：单图 ≤100MB 且 ≤100MP（超限提示）；移动端建议 ≤50MP | 架构与内存 |
| Q8 | 体积门禁口径 | 入口 JS ≤300KB、JS chunk ≤1MB、主 wasm ≤2MB（媒体增量 ≤100KB）不变；WASM 编解码资产在 check-bundle 登记表内单独设单文件 ≤3MB 上限并输出总计报告，不按 JS chunk 门禁误判；首屏不加载 | G10/构建门禁 |
| Q9 | 示例素材 | 脚本生成 1 张含 EXIF/GPS/方向测试字段的示例图（≤200KB）+ 透明 PNG 小图，总计 ≤2MB 随包，生成脚本入库并登记来源 | 首次体验与包体 |
| Q10 | 批量并发与大小上限 | 图片批量默认并发 2（WASM 编码器任务串行化），移动端 1–2；单图 ≤100MB/≤100MP，批量上限 100 项（超出提示） | 性能与稳定性 |

---

## 9. 评审记录与修订

| 日期 | 修订 | 说明 |
|---|---|---|
| 2026-12-17 | 初稿（draft） | 按 `plan/04` §9/§10 DEV-13 起草；代码实况核对自 2026-12-17 工作区：核心 164 测试、wasm 约 1.2MB、无 `core/src/modules/media/`；前端已有 6 工作台、HostBridge 网络能力、`registerHostModules`、worker `format:'es'`、check-bundle 入口 ≤300KB/chunk ≤1MB；尚无 `box-media`、`image-studio`、媒体依赖与 `fs.*` 能力 |

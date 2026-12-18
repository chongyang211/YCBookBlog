# 百宝箱 · DEV-13 多媒体引擎基座与图片工坊（第一批）Spec

> 状态：`implemented`（批次一已实施 2026-12-18；批次二待回补）｜日期：2026-12-18｜上级：`plan/04.多媒体处理设计方案.md`
> 范围：DEV-13（多媒体引擎基座与图片工坊 P0）拆两批实施；本 spec 记录整体口径与批次一实施明细。
> 约束：不改 C ABI；主 wasm ≤2MB；本地处理不上传；无 GPL 依赖。

## 1. 拍板口径（plan/04 §13 Q1-Q11，均按建议口径）

Q1 按 M1 图片 → M2 音频 → M3 视频；Q2 优先 @jsquash（批次二评估）；Q3 接受 MPL-2.0/LGPL（隔离懒加载+NOTICE 登记，禁 GPL）；Q4 倾向 libav.js 裁剪变体；Q5 FFmpeg sidecar 列 P2；Q6 元数据默认去除 GPS/设备隐私字段、保留版权类可选；Q7 P0 允许显式降级提示、P1（DEV-17）补回退；Q8 三个独立工作台；Q9 移动端视频上限 800MB、并发 1-2；Q10 zip 优先复用 files（未就绪前批次一用逐个下载，fflate 批次二评估）；Q11 示例素材自生成 ≤2MB（批次二随示例批次落）。

## 2. 批次一（本轮实施）

### 2.1 核心 A 档：`media.image.inspect`

- 入参 `{ "b64": string }`（图片头部字节 base64，≤512KB 解码后），自含 base64 解码。
- 支持：PNG（IHDR 尺寸/位深/色彩类型、tRNS 探透明）、JPEG（SOF 尺寸/位深/渐进标记 + APP1 EXIF：Make/Model/DateTime/Orientation/曝光/光圈/ISO/焦距/DateTimeOriginal + GPS IFD 经纬度）、GIF（逻辑屏尺寸、帧计数、透明标志）、BMP（DIB 头尺寸/位深）、WebP（VP8/VP8L/VP8X 尺寸与 ICC/Alpha/EXIF 标志）、AVIF/HEIC（ftyp brand + ispe 盒扫描）、TIFF 识别。
- 输出 `{ok, format, mime, width?, height?, bit_depth?, has_alpha?, animated?, frames?, progressive?, orientation?, exif?{make,model,date_time,exposure,f_number,iso,focal_length,date_time_original,gps?{present,lat,lon}}, icc_present?, warnings?}`；未知格式/坏 base64 返回 ok=false 中文报错；畸形头不崩溃（越界读全守卫）。
- 测试 `core/tests/media_inspect_test.cpp`：手工构造 PNG/GIF/BMP/WebP-VP8X/带 EXIF(GPS+Orientation) 的 JPEG 头部夹具 + 截断/未知格式负例。

### 2.2 前端：图片工坊 `image-studio`（Canvas 快路径）

- 引擎放 `apps/web/src/workspaces/image-studio/engine/`（types/capabilities/image.ts）：
  - `media.canvas` 能力探针（createImageBitmap + canvas 编码实测）；`registerCapabilityProbe` 注册。
  - 图片操作：压缩（质量滑杆 + 格式选择）、转换（png/jpeg/webp，JPEG 白底展平透明）、调整（缩放 百分比/长边/自定义宽高、居中裁切比例 1:1/4:3/16:9/3:4/9:16、旋转 90° 步进、翻转）、EXIF 查看（核心 inspect + GPS 标红）与一键清除（重编码去元数据，方向已应用）、信息（inspect 摘要）、Base64 互转（dataURL 输出/反向预览）。
  - 顺序任务队列：多文件逐个处理、进度文本、AbortController 取消、单项失败隔离。
- 工作台 `ImageStudio.vue`：左侧文件队列（拖入/点击/多选）、中央预览、右侧参数检查器 + 结果（前后体积对比、下载）。
- 宿主模块注册 6 条：`media.image.compress/convert/resize/exif/info/base64`（impl:'host'，ui.workspace='image-studio'，capabilities:['media.canvas']）；`hostInvoke` 对 media 模块给出「请使用图片工坊」引导（卡片不经工作台不可传文件）。

### 2.3 偏离记录（批次二回补）

| 偏离 | 原因 | 回补批次 |
|---|---|---|
| 引擎放 `apps/web` 内而非独立 `box-media` 包 | 新增 workspace 包需 npm 重装链接；接口按包形态设计，平移零成本 | 批次二 |
| AVIF/JXL 编码未接 @jsquash | Canvas 快路径已覆盖 PNG/JPEG/WebP 主干；jsquash 依赖体积需评估 | 批次二 |
| Media Worker 池未建 | 批次一 Canvas 操作耗时短、主线程 await 足够；Worker 池随视频/音频管线一并落 | 批次二 |
| 批量导出 zip 未接 | files zip 未就绪、fflate 待批次二；暂逐个下载 | 批次二 |
| 自由裁剪框（CropOverlay）未做 | 先做比例居中裁切；自由框组件随 P1 滤镜批次 | 批次二 |

## 3. 验证口径

ctest 全量（含 media_inspect 新例）、vitest 全量（引擎队列/参数校验/能力探针 mock + manifest 断言）、wasm 重建 ≤2MB、build 门禁全绿、node wasm 冒烟（inspect 六格式 + 错误路径）。

## 4. 修订记录

| 日期 | 修订 | 说明 |
|---|---|---|
| 2026-12-18 | 初稿 approved | 用户指令「开始开发」按 plan/04 §13 建议口径拍板；批次一范围与偏离记录如上 |
| 2026-12-18 | 批次一实施完成，status → implemented | §2 全部落地；验证：ctest 206/206（+9 media_inspect 例，期望值手工夹具构造含 EXIF+GPS 的 JPEG）、vitest 166/166（+7 引擎例：命名/base64/inspect 适配/批量失败隔离/取消/探针降级/manifest 注册）、wasm 1.3MB ≤2MB、build 门禁入口 284.7KB ≤300KB（ImageStudio 经 defineAsyncComponent 懒加载解决首屏超限）、wasm node 冒烟全过（真实 1×1 PNG + 垃圾输入）。批次二待回补 §2.3 偏离项 |

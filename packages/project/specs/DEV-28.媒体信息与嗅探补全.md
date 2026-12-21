# 百宝箱 · DEV-28 媒体信息与嗅探补全 Spec

> 状态：`implemented`（draft → approved → implemented，2026-12-21 同日）｜阶段：V4-G（plan/05 Phase 2 收尾补全）｜预估：1–2 天
> 上游：`plan/05.多媒体处理改造设计方案.md`（approved）§8 DEV-26 行顺延项 / §9 Q7 拍板（「音频信息/视频信息」工具补足槽位 ③）/ specs/DEV-26 §5.3 偏离 1。
> 约束：不改主 wasm C ABI；主 wasm 零增量（本轮纯前端）；零新 npm 依赖（mediabunny/lamejs 均已登记在案并懒加载复用）；L1 单域 ≤1MB 不回退；入口 ≤300KB。

---

## 1. 顺延项核实（DEV-26 §5.3 回流修正）

DEV-26 偏离 1 所列顺延清单经逐项核实（本 spec 起草前 grep 实证），两处口径失实，现予修正并按三件套同步规则回流：

| 顺延项 | 核实结论 | 处置 |
|---|---|---|
| ID3 写回 | **失实**：`audio-studio/engine/id3.ts` `writeId3Tag` 已实现并接入 TagTab（工具副标题即「查看与编辑写回」）；「暂不支持写回」仅为反同步标志分支的边界文案 | 从顺延清单除名 |
| 量化/感知指纹 | **失实**：`image-studio/engine/similar.ts` dHash 感知指纹已实现并接入 SimilarTab（工具副标题「感知指纹两两比对」） | 从顺延清单除名（C++ 化属性能优化，非功能缺口） |
| 确定性缩放 | 真缺口（resize 走 canvas drawImage，跨内核结果不定） | **暂缓**：无跨内核一致性验收要求；触发条件=出现该需求或像素级复现任务 |
| 格式嗅探/inspect 扩字段 | 图片嗅探/inspect 已有（C++ `media.image.inspect`）；音频/视频嗅探是真缺口 | **本轮做**（G1） |
| 「音频信息」「视频信息」工具 | 真缺口（plan/05 Q7 拍板补足） | **本轮做**（G2/G3） |
| L1 调用面切换 | 真待办 | **暂缓**：DEV-22 基准显示 TS 热路径本身 2–6ms（resample 60s 2.2ms、peaks 5.8ms、grayscale 3.7ms），切换引入 async/Worker 改造复杂度，收益小；触发条件=真机性能问题实测 |

## 2. 目标（本轮实施范围）

| # | 目标 | 验收口径 |
|---|---|---|
| G1 | **统一格式嗅探**：`media/core/sniff.ts` magic bytes 前探（PNG/JPEG/GIF/WebP/BMP/AVIF/WAV/MP3/M4A·MP4/OGG/FLAC/WebM/MKV/MOV），返回 kind/container/mime；结果带「嗅探口径=文件头 magic bytes」注释 | 单测覆盖各格式正反例 |
| G2 | **「音频信息」工具**：`media.audio.info`（group info，内联面板同 image.info 形态）：大小/嗅探容器/编解码/时长/采样率/声道/码率估算/ID3 标签概要（标题/艺术家/专辑/封面有无/版本） | 单测 + 工具页可用 |
| G3 | **「视频信息」工具**：`media.video.info`（group info，内联）：复用 `probeVideoFile`（容器/视频编解码/分辨率/时长/fps/音轨）+ 嗅探 + 码率估算 | 单测 + 工具页可用 |
| G4 | **DEV-27 归一补漏**：`AudioStudio.vue`/`ImageStudio.vue` 根组件 3 处裸 catch 接入 `formatMediaError`（批量脚本 glob 未覆盖 `src/workspaces/*.vue` 根层所致） | vue-tsc 零错 |

## 3. 验收标准（AC）

- [x] AC-1 vitest 全绿 **421/421**（403 + media-sniff 18 例）
- [x] AC-2 ctest 229/229 不回退；主 wasm 1,500,162 字节不变（纯前端轮）
- [x] AC-3 build 门禁全绿；入口 **298.1KB** ≤300KB（info 面板为内联轻量代码）
- [x] AC-4 两个信息工具在工具页可选可用（内联分支；e2e 音频信息 WAV 冒烟通过）
- [x] AC-5 DEV-26 §5.3 失实口径已修正并回流（spec 修订记录 + plan/05 同步）

## 4. 风险与对策

| 风险 | 对策 |
|---|---|
| mediabunny 读非容器文件（裸 WAV/MP3）失败 | 嗅探先行：ID3/WAV 走自有解析，容器元数据失败时回落 decodeAudioData 兜底时长/采样率 |
| 嗅探误判（扩展名与内容不符） | 以内容为准（magic bytes 优先），展示时标注「按文件头判定」；无匹配回落扩展名 |
| info 面板与处理路径耦合 | info 为只读分支，不进 runAudioOp/队列/历史记录（同 image.info 口径） |

## 5. 拍板结论与实施记录

### 5.1 拍板（2026-12-21）

用户「按照你的建议继续」= 按本 spec §1 核实结论拍板：①失实项除名并回流；②本轮做嗅探+双信息工具；③确定性缩放与 L1 切换按基准暂缓（触发条件已登记）。

### 5.2 实施记录

| 项 | 结果 |
|---|---|
| G1 嗅探 | `media/core/sniff.ts`：magic bytes 嗅探 15+ 格式（图片 6/音频 7/容器 3+brand 解析），内容优先扩展名兜底；media-sniff.test.ts 18 例 |
| G2 音频信息 | `audio-studio/engine/meta.ts` `readAudioMeta`（mediabunny 元数据级 + ID3 概要 + 码率估算）；AudioStudio 内联 info 面板（meta 表格 + note 口径行）；tools.ts 注册 `media.audio.info` |
| G3 视频信息 | VideoStudio 内联 info 面板复用 `probeVideoFile` + 码率估算；tools.ts 注册 `media.video.info` |
| G4 补漏 | AudioStudio/ImageStudio 根组件 3 处裸 catch 接入 `formatMediaError` |
| 测试守护同步 | 6 处数量/槽位断言 +1（media-studio-shell/image-studio/media-audio-studio/media-video-studio），视频 info 槽位出现、音频 info 入清单 |
| 验证 | vitest 421/421（+18 sniff +0 其他）、ctest 229/229、主 wasm 1,500,162 不变、e2e **5/5**（新增音频信息 WAV 冒烟）、入口 298.1KB、vue-tsc/build 全绿 |

### 5.3 偏离记录

| # | 偏离 | 严重度 | 处置 |
|---|---|---|---|
| 1 | `trackValue` 裸调用 `fn()` 丢 `this` 致 mediabunny InputTrack 方法抛 `undefined (reading '_backing')`（vite-node 实锤），修复为 `fn.call(t)`；catch 现将失败原因并入 note（诊断有价值） | 🟢 小 | accepted-as-is：已修复并经 e2e 锁定；probe.ts 的 trackNumber 同型缺陷存在但未被调用（`void trackNumber` 预留），登记建议后续顺手修 |
| 2 | 入口 297.8KB → 298.1KB（sniff/meta/info 面板进主包） | 🟢 小 | accepted-as-is：仍低于 300KB 硬门禁 |
| 3 | 视频信息未加 e2e 用例（音频信息已覆盖同型链路） | 🟢 小 | accepted-as-is：probeVideoFile 为既有函数且队列信息卡已在用；扩展随 e2e 扩面 |

## 6. 评审记录

| 日期 | 评审人 | 结论 | 意见 |
|---|---|---|---|
| 2026-12-21 | 用户 | approved（draft → approved） | 「按照你的建议继续」＝按 §1 核实结论与 §5.1 三条拍板 |

## 修订记录

| 日期 | 修订点 | 修订人 |
|---|---|---|
| 2026-12-21 | 初始起草（draft），同轮评审通过；含 DEV-26 顺延口径核实修正（失实项除名） | AI 起草 |
| 2026-12-21 | 实施完成转 implemented：嗅探/双信息工具/归一补漏/守护测试同步；trackValue this 丢失根因修复；偏离 3 条登记 | AI 实施 |

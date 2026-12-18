# 百宝箱 · DEV-17 图片与音频工坊 P1 Spec

> 状态：`implemented`｜日期：2026-12-18｜阶段：V3-D（多媒体第四期）｜预估：1.5–2 周
> 上游：`plan/04.多媒体处理设计方案.md`（approved）§5.1 图片 P1 行 / §5.2 音频 P1 行 / §6.8 组件清单 / §9 分期 M4 / §10 spec 拆分；plan/01 宿主模块机制。
> 编号说明：plan/04 §10 原编 DEV-16，已被「图片工坊批次二顺延/视频工坊重编 DEV-16」占用链推移；按「以排期时 specs/ 实际空缺为准」本 spec 取 **DEV-17**。
> 前置：DEV-13（image-studio 引擎/批量 zip/CropOverlay）、DEV-14（audio-studio 引擎/波形/五 op）、DEV-16（mediabunny 引入/Worker/media.video.*）均已 implemented。
> 约束：不改 C ABI；核心零改动（ctest 227/227 不回退）；**零新 npm 依赖**（全部自写纯 TS + Canvas，ICO 封装自写）；主 wasm ≤ 2MB；入口 JS ≤ 300KB；无新增懒加载库（复用既有 mediabunny/lamejs）；本地优先四条红线。

---

## 1. 目标与非目标

### 1.1 目标（业务口径来自 plan/04 §5.1/§5.2 P1 行，不新增臆造）

| # | 目标 | 验收口径 |
|---|---|---|
| G1 | 图片滤镜与基础调色：亮度/对比度/饱和度/色相/色温（暖冷）/灰度/反相/褐色（Sepia）/模糊（高斯半径）；参数重置与原图对比；实时预览低清代理，导出按原分辨率重算 | 九种滤镜在 image-studio 可用；导出与预览视觉一致（同参数） |
| G2 | 文字/图片水印：文字（字号/颜色/描边/透明度/阴影）、图片 Logo（PNG 透明支持）；九宫格位置 + 手动拖动 + 平铺；不透明度/旋转/边距；所见即所得预览 | 水印导出与预览一致；平铺间距可调 |
| G3 | 图标生成（favicon）：从一张图生成 16/32/48/64/128/180/192/512 多尺寸 PNG + `favicon.ico` 打包下载；圆角/透明底选项 | ICO 文件可被浏览器解析（PNG-in-ICO 自写封装）；zip 含全部尺寸 |
| G4 | 拼图/长图与九宫格切图：横向/纵向拼接（对齐/间距/圆角/背景色）；N×M 等分或自定义边距切图（命名 `name_1_1.png`）批量导出或 zip | 拼接输出尺寸 = 各段和 + 间距；切图命名规范正确 |
| G5 | 主色提取/取色：从图片提取 5–8 个主色（HEX/RGB/HSL，复用 `calc.color` 口径）；点图取色（放大镜 + 像素值） | 主色数量与去重合理；取色值与像素一致 |
| G6 | SVG 转 PNG：指定尺寸栅格化（blob URL 经 `<img>` 渲染，不执行脚本）；字体缺失提示 | 产物为位图 PNG；外链/脚本不执行 |
| G7 | 音频变速：0.25×–4×「变速变调」（重采样实现）；显示变更后时长与试听 | 2× 时时长减半、音调升高一个八度（变调口径明示） |
| G8 | 混音（多轨叠加）：≥2 条音轨混合，各自音量/声道偏移（左右平衡）/起始偏移；限幅保护；输出单轨（WAV/MP3） | 各轨波形叠加可视化；输出峰值 ≤ 0 dBFS |
| G9 | 静音检测/切分：阈值 dBFS + 最小静音时长；标记静音区间（可删除/压缩静音）；按静音自动分段批量导出 | 阈值参数生效；分段数量与波形标注一致 |
| G10 | 音频标签（ID3）查看：MP3 的 ID3v2 标题/艺术家/专辑/年份/封面（仅查看，编辑 P2）；自写解析器不引重库 | 常见 MP3 可读出标签；无标签明确提示 |
| G11 | 铃声制作：快捷模板（选片段 + 淡入淡出 + 时长上限 30s/40s + 导出 MP3/M4A）一站式表单 | 输出 ≤ 上限时长；含淡入淡出 |
| G12 | 工程门禁：vitest 全绿、ctest 227/227 不回退、build 门禁全绿（入口 ≤300KB、无新增重库） | 同左 |

### 1.2 非目标（不在 DEV-17 实现）

- 「变速不变调」（WSOLA/时间拉伸）——P2；
- ID3 编辑写回——P2（本 spec 仅查看）；
- 锐化滤镜、LUFS 响度标准化、噪声门/降噪——P2（plan/04 §5.1/§5.2 口径）；
- 动图拆帧/合成、相似图检测、图片信息对比 diff——P2；
- AVIF/JXL 输入输出（jsquash 仍延后，DEV-13 延后项另行拍板）；
- 水印显示时间段（P2）；视频 P1（画面裁剪/GIF/变速/水印等，重编 DEV-18）；
- 核心层任何改动。

---

## 2. 现状与差距（2026-12-18 代码实况）

| 模块/层 | 现状 | DEV-17 动作 |
|---|---|---|
| image-studio engine | `engine/{types,capabilities,image}.ts` + CropOverlay + export-zip；六 op | 新增 `filters.ts`/`watermark.ts`/`favicon.ts`（含 ICO）/`collage.ts`/`split.ts`/`palette.ts`/`svg.ts` |
| audio-studio engine | `engine/{types,pcm,wav-writer,mp3-lame,decode,operations,waveform,extract}.ts` | 新增 `speed.ts`/`mix.ts`/`silence.ts`/`id3.ts`；ringtone 复用 trim+fade 编排 |
| 工作台 | ImageStudio 六 tab / AudioStudio 五 tab | ImageStudio 增 4 tab（滤镜/水印/图标/更多——拼图·切图·取色·SVG 收纳）；AudioStudio 增 tab（变速/混音/静音切分/标签/铃声，收纳口径待拍板 Q1） |
| manifest | media.image.* 六条、media.audio.* 五条 | 图片 +7 条、音频 +4~5 条（Q1） |
| box-ui | 组件齐备（Slider/Select/Switch/Input/ColorPicker 无——取色用原生 input[type=color] 或自定义） | 不新增组件；放大镜取色画布在 image-studio 内实现 |
| 依赖 | mediabunny/lamejs/fflate/jsqr 已有 | **零新增** |

---

## 3. 总体设计（关键口径）

### 3.1 目录结构（新增标 ★）

```text
frontend/apps/web/src/workspaces/
├─ image-studio/engine/
│  ├─ filters.ts        # ★ 像素级滤镜（ImageData 逐像素或 canvas filter）+ 低清代理渲染
│  ├─ watermark.ts      # ★ 文字/图片水印绘制（九宫格/拖动/平铺）
│  ├─ favicon.ts        # ★ 多尺寸 PNG + ICO 封装（PNG-in-ICO 自写头）
│  ├─ collage.ts        # ★ 拼接（横/纵、对齐、间距、圆角、背景色）
│  ├─ split.ts          # ★ 网格切图（N×M / 自定义边距 + 命名）
│  ├─ palette.ts        # ★ 主色量化（直方图/中位切分，Q8）+ 点取色
│  └─ svg.ts            # ★ SVG blob URL → <img> → canvas → PNG
└─ audio-studio/engine/
   ├─ speed.ts          # ★ 变速变调（重采样倍率 + PCM 时长换算）
   ├─ mix.ts            # ★ 多轨叠加（音量/平衡/起始偏移/限幅）
   ├─ silence.ts        # ★ 静音检测（滑动窗 dBFS）+ 分段/删静音
   └─ id3.ts            # ★ ID3v2 头解析（帧头/text frames/APIC 封面，仅读）
```

### 3.2 关键技术口径

- **滤镜**：组合参数单次像素遍历（亮度/对比度/饱和度/色相/色温/灰度/反相/Sepia 为线性像素运算）；模糊用 `CanvasRenderingContext2D.filter = 'blur(Npx)'`（硬加速）；预览代理 = `createImageBitmap(file, { resizeWidth })` 低清渲染，导出按原分辨率重算同一管线。
- **水印**：离屏 canvas 画文字（font/fillText/strokeText/shadow）或 Logo 图层，按九宫格锚点定位 + 偏移像素 + 全局透明度 + 旋转；平铺 = 双层循环绘制带间距；输出编码复用既有 `image.ts` encode 通道。
- **ICO**：PNG-in-ICO——头 6 字节（reserved=0, type=1, count）+ 每尺寸 16 字节目录项（宽高/色板 0/planes 1/bpp 32/size/offset）+ PNG 字节；含 16/32/48/64 四档（≤256 合法）。
- **主色**：直方图量化（RGB 各 5 位 → 32768 桶 → 取计数 top-K 均值合并近色）输出 HEX/RGB/HSL；点取色 = 画布放大镜绘制 + 像素读取。
- **变速**：`resampleLinear(data, sr, sr / rate)`——时长变 rate 倍、音调随采样率提升（变调口径在 UI 明示）；输出编码复用 convert 通道。
- **混音**：各轨 `applyGain` + 平衡系数（左 ch×(1−p)/…）+ 起始偏移零填充；逐样本相加后 `Math.tanh` 软限幅（防爆音，明确口径）；输出复用 encode。
- **静音检测**：滑动窗（20ms）RMS → dBFS，低于阈值且持续 ≥ 最小时长记为静音区间；「删除静音」= 拼接非静音段；「按静音切分」= 段列表批量导出。
- **ID3**：`ID3` 头 + 版本 + size（synchsafe）+ 逐帧解析（TIT2/TPE1/TALB/TYER/TDRC/APIC）；仅读；无标签/未知版本明确提示。
- **SVG 安全**：`URL.createObjectURL(new Blob([svg], {type:'image/svg+xml'}))` → `new Image()` 绘制（`<img>` 位图通道不执行脚本）；SVG 内引用外链资源加载失败即提示；不 innerHTML 注入。

### 3.3 manifest 条目（新增）

| 模块 id | 标题 | `ui.workspace` | 备注 |
|---|---|---|---|
| `media.image.filter` | 图片滤镜调色 | `image-studio` | 九滤镜 |
| `media.image.watermark` | 图片水印 | `image-studio` | 文字/图片 |
| `media.image.favicon` | 图标生成 | `image-studio` | 多尺寸+ICO |
| `media.image.collage` | 拼图长图 | `image-studio` | 横/纵拼接 |
| `media.image.split` | 九宫格切图 | `image-studio` | N×M/zip |
| `media.image.palette` | 主色提取 | `image-studio` | 含点取色 |
| `media.image.svg` | SVG 转 PNG | `image-studio` | 安全渲染 |
| `media.audio.speed` | 音频变速 | `audio-studio` | 变速变调 |
| `media.audio.mix` | 音频混音 | `audio-studio` | 多轨叠加 |
| `media.audio.silence` | 静音切分 | `audio-studio` | 检测/删除/分段 |
| `media.audio.tag` | 音频标签 | `audio-studio` | ID3 仅查看 |
| `media.audio.ringtone` | 铃声制作 | `audio-studio` | 模板表单（单列与否 Q1） |

> hostInvoke 对上述 id 沿用媒体口径：抛引导错误（文件输入在工作台承载）。

---

## 4. 功能需求（FR）

| FR | 需求 | 关联 |
|---|---|---|
| FR-1 | 九滤镜参数域与组合渲染；低清代理预览 + 原分辨率导出；重置与原图对比 | G1 |
| FR-2 | 水印文字/Logo 双模式 + 九宫格/拖动/平铺 + 透明度/旋转/边距；预览即所得 | G2 |
| FR-3 | favicon 多尺寸 PNG（8 档）+ 自写 ICO（PNG-in-ICO）+ zip 打包；圆角/透明底 | G3 |
| FR-4 | 拼接（横/纵/对齐/间距/圆角/背景色）与切图（N×M/边距/命名/zip） | G4 |
| FR-5 | 主色 top-K（5–8）HEX/RGB/HSL + 点取色放大镜 | G5 |
| FR-6 | SVG 栅格化（blob URL `<img>`、禁脚本、字体缺失提示） | G6 |
| FR-7 | 变速 0.25–4×（重采样变调口径 UI 明示）+ 时长显示 + 试听 | G7 |
| FR-8 | 混音 ≥2 轨（音量/平衡/偏移）+ tanh 软限幅 + 波形叠加视图 | G8 |
| FR-9 | 静音检测（阈值/最小时长）+ 删除静音 + 按静音切分批量导出 | G9 |
| FR-10 | ID3v2 仅查看（标题/艺术家/专辑/年份/封面）；无标签提示 | G10 |
| FR-11 | 铃声模板（片段+淡入淡出+30s/40s 上限+MP3/M4A 输出） | G11 |
| FR-12 | manifest 新增条目（§3.3）+ data-keys 不新增（复用既有两工作室 history）；单测覆盖全部纯函数（滤镜像素/ICO 字节/量化/变速时长/混音限幅/静音检测/ID3 解析/切图命名）；build 门禁全绿 | G12 |

---

## 5. 测试点（Vitest，全部纯函数/Canvas mock）

- filters：单滤镜像素变换对拍（亮度 ±0.5、灰度公式、Sepia 矩阵）、组合顺序无关性说明、参数钳制。
- watermark：九宫格锚点坐标换算、平铺间距计数。
- favicon/ICO：ICO 头与目录项字节对拍（手算）、尺寸集合正确、PNG-in-ICO 可被 Image 解码（jsdom 用字节断言）。
- collage/split：输出尺寸计算（含间距/边距）、命名 `name_1_1` 规范、上限校验。
- palette：合成小图主色 top-K 对拍、近色合并、HEX/HSL 换算（复用 calc.color 口径对拍）。
- speed：倍率→时长换算、重采样长度、0.25/4 边界。
- mix：偏移零填充长度、平衡系数和、限幅 ≤1。
- silence：合成「有声-静音-有声」信号分段边界对拍、删除静音后时长、阈值/最小时长参数生效。
- id3：构造最小 ID3v2.3 夹具（TIT2/APIC）解析对拍、无标签/坏头报错。
- manifest/接线：新模块条目、workspace 路由、hostInvoke 引导。
- 回归：既有 231 用例不回退；ctest 227/227。

---

## 6. 验收标准（AC）

| # | 标准 | 对应 |
|---|---|---|
| AC-1 | vitest 全绿（既有 231 + 新增）+ ctest 227/227 + build 门禁全绿（入口 ≤300KB、零新依赖） | G12/FR-12 |
| AC-2 | 图片七项 P1 功能在工作台可用且预览/导出一致；音频五项 P1 功能可用 | G1..G11 |
| AC-3 | ICO 可被浏览器 favicon 解析（字节级单测 + 手测标签页图标） | G3 |
| AC-4 | SVG 不执行内嵌脚本（恶意样本手测） | G6 |
| AC-5 | 变速/混音/静音切分的参数校验与中文报错完整 | G7..G9 |
| AC-6 | 文档同步：README、plan/04 §9/§10 实施状态、本 spec 修订记录 | — |

---

## 7. 风险与对策

| 风险 | 对策 |
|---|---|
| 滤镜实时预览大图卡顿 | 低清代理（长边 ≤1024）+ 防抖；导出才全分辨率重算 |
| 水印字体渲染跨端差异 | UI 注明「字体随系统」；提供字号/描边补偿手段；不承诺逐像素一致 |
| ICO 封装自写错误 | 字节级单测对拍手算头 + 浏览器 `<link rel=icon>` 手测 |
| 直方图量化主色偏差（渐变图） | 近色合并 + 前景占比权重；效果不达预期再升级中位切分（Q8 预留） |
| 混音长轨内存（2h×2 轨 Float32） | 沿用音频 ≤300MB/2h 上限；混音按块流式叠加 |
| ID3 变体（v2.4/乱序/扩展头） | 宽松解析 + 未知帧跳过 + 解析失败明确提示（仅查看，风险低） |
| SVG 恶意内容 | `<img>` 位图通道天然禁脚本；仍不 innerHTML；外链资源失败提示 |

---

## 8. 待确认事项（评审拍板）

| # | 事项 | 建议口径 | 影响 |
|---|---|---|---|
| Q1 | manifest 单列口径 | 图片七条 + 音频五条全部单列（plan/04 §9.2 M4 清单口径）；AudioStudio tab 收纳：变速/混音/静音切分/标签/铃声直接五 tab（现五 tab + 5 = 10 tab 过多，建议「更多▾」收纳标签+铃声，主 tab：转换/裁剪/拼接/音量/提取/变速/混音/静音） | tab 布局 |
| Q2 | 变速模式 | P1 仅「变速变调」（重采样）；「变速不变调」P2（UI 标注变调口径） | FR-7 |
| Q3 | ID3 范围 | 仅查看 v2.3/v2.4 基础帧 + APIC 封面；编辑 P2 | FR-10 |
| Q4 | 主色算法 | 直方图量化 + 近色合并（起步够用）；中位切分列为备选升级 | FR-5 |
| Q5 | 拼图/切图上限 | 拼接总像素 ≤ 8000 万（约 1GB 位图）；切图单边 ≤ 10000px、块数 ≤ 100 | FR-4 |
| Q6 | ICO 尺寸档 | 16/32/48/64 四档入 ICO（PNG-in-ICO）；128/180/192/512 仅 PNG 文件进 zip | FR-3 |
| Q7 | 批次拆分 | 批一 = 图片 P1 引擎 + 单测；批二 = 音频 P1 引擎 + 单测；批三 = 两工作台 UI/manifest/接线/收尾 | 排期 |
| Q8 | 图片水印 Logo 来源 | 文件选择本地 PNG（透明支持）；不提供内置贴纸素材（版权） | FR-2 |
| Q9 | 铃声上限 | 30s / 40s 两档（iOS 40s 上限口径），默认 30s | FR-11 |
| Q10 | 变速/混音输入上限 | 沿用音频单文件 ≤300MB/2h；混音轨数 ≤4 | FR-7/FR-8 |

---

## 8.1 拍板结论（2026-12-18，用户「继续」按建议口径拍板，沿 DEV-13/14/16 先例）

- Q1 = 建议口径：图片七条 + 音频五条全部单列入 manifest；AudioStudio tab 收纳为「更多▾」收纳标签+铃声，主 tab：转换/裁剪/拼接/音量/提取/变速/混音/静音。
- Q2 = 建议口径：P1 仅「变速变调」（重采样），UI 明示变调口径；「变速不变调」P2。
- Q3 = 建议口径：ID3 仅查看（v2.3/v2.4 基础帧 + APIC 封面），编辑 P2。
- Q4 = 建议口径：主色走直方图量化 + 近色合并；中位切分列为备选升级（不实施）。
- Q5 = 建议口径：拼接总像素 ≤ 8000 万；切图单边 ≤ 10000px、块数 ≤ 100。
- Q6 = 建议口径：ICO 收 16/32/48/64 四档（PNG-in-ICO）；128/180/192/512 仅 PNG 进 zip。
- Q7 = 建议口径：批一 = 图片 P1 引擎 + 单测；批二 = 音频 P1 引擎 + 单测；批三 = 两工作台 UI/manifest/接线/收尾。
- Q8 = 建议口径：水印 Logo 来自本地文件选择，不提供内置贴纸素材。
- Q9 = 建议口径：铃声上限 30s/40s 两档，默认 30s。
- Q10 = 建议口径：输入沿用音频单文件 ≤300MB/2h；混音轨数 ≤4。

## 8.2 实施记录（2026-12-18）

- **批一（图片 P1 引擎）**：`image-studio/engine/` 新增 `filters.ts`（九滤镜单次像素遍历，固定顺序：亮度→色温→对比度→饱和度→色相→灰度→褐色→反相；模糊走 `ctx.filter`）、`watermark.ts`（九宫格/平铺/透明度/旋转纯函数 + 绘制）、`favicon.ts`（PNG-in-ICO 字节级自写封装，`icoHeader`/`icoDirectoryEntry`/`buildIco` 纯函数）、`collage.ts`（布局/上限/圆角裁剪）、`split.ts`（网格/边距/命名/上限）、`palette.ts`（32768 桶直方图量化 + 近色合并 + HEX/HSL 与 calc.color 同口径）、`svg.ts`（blob URL `<img>` 安全渲染 + 校验）。单测 `tests/unit/image-p1.test.ts` 30 例。
- **批二（音频 P1 引擎）**：`audio-studio/engine/` 新增 `speed.ts`（重采样变调，0.25–4×）、`mix.ts`（线性平衡衰减对侧 + 软膝 tanh 限幅（拐点 0.8）+ 偏移零填充，≤4 轨）、`silence.ts`（20ms 滑窗 RMS dBFS + 删除静音 + 切分）、`id3.ts`（v2.3/v2.4 synchsafe + UTF-8/UTF-16/Latin-1 文本 + APIC，仅读）。单测 `tests/unit/audio-p1.test.ts` 14 例。
- **批三（工作台/接线）**：manifest 新增 `media.image.*` 七条 + `media.audio.*` 五条（共 23 条媒体条目）；ImageStudio 增「滤镜/水印/图标/更多」四 tab、AudioStudio 增「变速/混音/静音切分/更多」四 tab，P1 tab 均为独立子组件懒加载（`image-studio/tabs/` 8 个、`audio-studio/tabs/` 5 个，「更多」tab 内收纳拼图·切图·取色·SVG 与标签·铃声，即 Q1「更多▾」口径）；新增 `audio-studio/engine/m4a-encode.ts`（mediabunny AudioSampleSource → AAC，能力探测，铃声 M4A 输出）。
- **验证**：vitest **275/275**（231 + 44 新增）、ctest **227/227**（核心零改动）、vue-tsc 通过、build 门禁全绿（入口 289.5KB ≤300KB，零新 npm 依赖）。
- **遗留**：全功能真机冒烟留用户（含 ICO favicon 解析、SVG 恶意样本手测、铃声 M4A 真机编码）；ID3 编辑/变速不变调/中位切分升级等 P2 项见 §1.2。

## 9. 评审记录与修订

| 日期 | 修订 | 说明 |
|---|---|---|
| 2026-12-18 | 初稿（draft） | 按 plan/04 §5.1/§5.2 P1 行 + §9 M4 + §10（重编 DEV-17）起草；代码实况核对自 2026-12-18 工作区：image-studio 六 op 引擎齐、audio-studio 引擎齐（含 DEV-16 extract 升级）、无任何 P1 实现、零新依赖可行 |
| 2026-12-18 | draft → approved | §8 Q1–Q10 全部按建议口径拍板（见 §8.1），无文本改动 |
| 2026-12-18 | approved → implemented | 三批全部实施（见 §8.2）；偏差一处：AudioStudio「更多▾」以「更多」tab + 子页实现（交互等价），已登记 | |

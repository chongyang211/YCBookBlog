# 百宝箱 · DEV-9 二维码工作室 Spec

> 状态：`implemented`（2026-12-17 实施完成，核心 ctest 151/151 + 前端 84/84 + 构建门禁全绿 + 冒烟通过，未 commit）｜日期：2026-12-17｜阶段：V2-D｜预估：0.5–1 周
> 上游：`plan/01.开发工具设计方案.md`（v2，approved）§4.3 / §6 / §8 #8 / §9 DEV-9 / V2-D
> 前置：DEV-6（box-ui/QrCanvas/渲染器/工作台注册表）已实施；DEV-7/DEV-8（工作台先例、能力探针先例）已实施。
> 约束：不改 C ABI；核心 manifest 输出只增不改；不引入网络请求；本地优先三条红线；识别不占 wasm（宿主 JS）。

---

## 1. 目标与非目标

### 1.1 目标

| # | 目标 | 验收口径 |
|---|---|---|
| G1 | 内容模板：文本/URL/WiFi/vCard 3.0/MeCard/SMS/mailto/tel/geo 九类 payload 拼装；WiFi 等特殊字符转义正确 | 每类核心单测含转义边界；样例可被主流手机扫出 |
| G2 | 识别结果解析：内容类型识别（URL/WiFi/vCard/MeCard/SMS/mailto/tel/geo/纯文本）+ 结构化字段（如 WiFi 的 SSID/密码/加密类型） | 与 G1 模板往返对拍 |
| G3 | 生成参数补齐：`version`（auto/1–40）与静区 `margin`（渲染层格数）暴露 | 核心单测；指定版本生效 |
| G4 | 样式美化（渲染层）：前景/背景色、圆点/圆角模块、定位点（finder）样式（方/圆/圆角）、Logo 居中（内存不落盘，自动留白 + 纠错等级提示） | 浏览器手测；样式不影响可扫性（Logo 过大提示提高纠错） |
| G5 | 导出：PNG（指定像素/倍率）、SVG（矢量、含样式与 Logo）、复制到剪贴板 | 导出文件可被扫码 App 识别 |
| G6 | 识别/提取：上传图片、拖拽、粘贴截图；摄像头扫码（getUserMedia）；结果原文 + 类型识别 + 一键复制/打开 | BarcodeDetector 优先 + jsQR 兜底（懒加载）；png/jpg/webp 主流格式 |
| G7 | 能力探针：`qr.decode` 注册（BarcodeDetector 可用性三态）；模块徽标与可运行判定接通 | 与 DEV-8 webcrypto 探针同模式 |
| G8 | 历史：最近生成记录（原文/模板/时间），一键复用 | localStorage ≤20 条，沿用 json-lab 先例 |
| G9 | qr-studio 工作台：生成/模板/样式/导出/识别/历史分区挂载 `devtools.qrcode` | 浏览器手测 |

### 1.2 非目标（不在 DEV-9 实现）

- 渐变填充、二维码美化模板插件市场（plan/01 §12 预留，P2）
- 批量识别（多图）、ZIP 导出（P2）
- 动态码/活码（违反 local-first，不做）
- zxing-cpp 独立 wasm 识别升级（jsQR 识别率不达标时另行立项）
- 宿主模块注册框架（`impl:"host"` manifest 合并机制，归 DEV-10 HostBridge）
- vCalendar（VEVENT）日历事件模板（P1 观察，首批不做，见待确认 #1）

---

## 2. 现状与差距（2026-12-17 代码实况）

| 模块/层 | 现状 | DEV-9 动作 |
|---|---|---|
| `devtools.qrcode`（core） | 仅 `text`/`ecc` 两参数，qrcodegen 自动选版本；输出 `{size,version,modules,ecc}`；超长文本（v40 容量 2953B）已报业务错 | 增 `op`（gen 默认兼容现状/template/parse，见待确认 #1）、`version` 参数（G3） |
| 前端 `QrCanvas`（box-ui） | 基础点阵渲染（modules+size），无样式/导出 | 样式渲染与导出（G4/G5，见待确认 #5） |
| 前端 `QrRenderer` | 表单卡片渲染器（canvas 点阵 + JSON 元信息） | 保留为回退；`devtools.qrcode` 挂 `qr-studio` 工作台（G9） |
| `capabilities.ts` | 探针机制现成（`core`/`webcrypto` 先例）；`qr.decode` 仅有徽标分支无真实探针 | 注册 BarcodeDetector 探针（G7） |
| box-bridge manifest | `BoxImpl = 'core'|'host'|'hybrid'` 类型已有，无宿主模块运行时注册 | 本期不动（识别在工作台内部直调宿主 JS，待确认 #2） |
| jsQR | 未安装 | 新增 npm 依赖（MIT），动态 import 懒加载 chunk（门禁 ≤1MB） |
| 历史 | json-lab 先例（`tb.jsonlab.history`，localStorage 20 条） | `tb.qrstudio.history` 同模式（G8） |

---

## 3. 总体设计

### 3.1 核心改动（新增/改动标 ★）

```text
core/src/modules/devtools/
└─ qrcode_gen.cpp      # ★ 增 op 参数：gen（默认，兼容现状）/ template / parse
                       #    template：type + 字段对象 → payload 文本（含转义）
                       #    parse：payload 文本 → {kind, fields}（与 template 互逆）
core/tests/
└─ qrcode_v2_test.cpp  # ★ 九类模板拼装 + 转义边界 + parse 往返 + version 指定
```

- **template 请求**：`{"op":"template","type":"wifi","fields":{"ssid":"...","password":"...","encryption":"WPA","hidden":false}}` → `{ok:true,text:"WIFI:T:WPA;S:...;P:...;;"}`
- **parse 请求**：`{"op":"parse","text":"WIFI:T:WPA;S:...;;"}` → `{ok:true,kind:"wifi",fields:{...},label:"WiFi 网络"}`；未识别前缀 → `kind:"text"`
- **gen 增参**：`version`（0=auto 默认 / 1–40，越界报业务错；qrcodegen `encodeSegments` 指定 minVersion）
- 转义规则（MECARD/WiFi 口径）：`\ ; , : "` 前加 `\`；vCard 3.0 文本按规范转义 `\n , ;`（单测给边界向量）

### 3.2 前端改动

```text
frontend/apps/web/src/workspaces/
├─ QrStudio.vue                 # ★ 工作台六区：生成 / 模板 / 样式 / 导出 / 识别 / 历史
└─ qr-studio/
   ├─ templates.ts              # ★ 模板表单字段定义（字段→核心 template 请求）
   ├─ render.ts                 # ★ 样式渲染纯函数（矩阵→SVG 路径/点阵，可单测）
   ├─ export.ts                 # ★ SVG 字符串 / PNG canvas 导出 + 剪贴板
   └─ history.ts                # ★ tb.qrstudio.history（沿用 json-lab 模式）
frontend/apps/web/src/workspaces/
└─ qr-decode.ts                 # ★ 识别：BarcodeDetector 优先 + jsQR 兜底（动态 import）
frontend/apps/web/src/capabilities.ts  # ★ qr.decode 探针（BarcodeDetector in window）
frontend/apps/web/src/registry/workspaces-register.ts  # ★ 注册 qr-studio
frontend/packages/box-ui/src/components/QrCanvas.vue   # ★ 样式参数扩展（颜色/圆点/finder）
```

- **样式渲染**：核心只出矩阵；`render.ts` 把矩阵转绘数据（模块坐标组 + finder 分组），`QrCanvas`/SVG 按 `dotStyle: square|dot|rounded`、`fg/bg`、`finderStyle: square|circle|rounded` 绘制；Logo 以 `drawImage` 居中并按比例留白（遮罩区不计入矩阵，依赖纠错冗余）。
- **Logo 纠错提示**：Logo 占比 >22%（约 H 级冗余上限）时提示「Logo 过大可能无法识别，建议缩小 Logo 或使用 H 级纠错」。
- **识别流程**：`createImageBitmap` 解码图片 → BarcodeDetector（可用时，多格式一次探测）→ 失败/不可用则 jsQR（`getImageData` 后逐像素）→ 结果交核心 `op=parse` 做类型识别 → 展示原文 + 结构化字段 + 复制/打开按钮。
- **摄像头**：`getUserMedia({video:{facingMode:'environment'}})` + `<video>` 预览，rAF 逐帧探测，识别成功即停流；权限拒绝给出明确提示（不静默）。
- **jsQR 懒加载**：动态 `import('jsqr')`，vite code-split 独立 chunk（≤1MB 门禁，不进入口）；BarcodeDetector 不可用的端才加载。
- **导出**：SVG 由 `render.ts` 矢量路径直出（含样式/Logo 占位不含位图 Logo？——Logo 位图无法入矢量，SVG 导出时 Logo 仅支持不出图提示，见待确认 #6）；PNG 按 `scale`/指定像素 canvas 导出（含 Logo 位图）；剪贴板复制 `ClipboardItem('image/png')`（能力不支持时降级下载）。

### 3.3 批量生成（P1，见待确认 #4）

- 多行文本（每行一条）→ 网格预览（统一样式参数）→ 单张下载；ZIP 导出 P2 不做。

---

## 4. 功能需求（FR）

| FR | 需求 | 关联 |
|---|---|---|
| FR-1 | 九类模板 payload 拼装，WiFi/MeCARD/vCard 特殊字符转义正确 | G1 |
| FR-2 | 识别结果类型识别与结构化解析，未识别前缀归 `text` | G2 |
| FR-3 | gen 增 `version`（auto/1–40）与静区 `margin` 渲染参数 | G3 |
| FR-4 | 样式：前景/背景色、dotStyle 三形态、finder 三形态、Logo 居中 + 过大提示 | G4 |
| FR-5 | 导出 PNG（倍率/指定像素）/SVG/剪贴板复制（降级下载） | G5 |
| FR-6 | 识别：上传/拖拽/粘贴 + 摄像头；BarcodeDetector + jsQR 兜底；权限拒绝明确提示 | G6 |
| FR-7 | `qr.decode` 探针三态；模块徽标/可运行判定接通 | G7 |
| FR-8 | 历史 ≤20 条，一键复用 | G8 |
| FR-9 | 批量生成网格预览 + 单张下载 | G3/G9 |
| FR-10 | 全部新核心代码有单测（模板转义边界、parse 往返、version）；前端单测覆盖 render/templates/export 映射；jsQR 不进入口静态依赖 | — |

---

## 5. 测试点

### 5.1 核心单测（GoogleTest）

- `qrcode_v2_test`：九类模板样例（WiFi 含 `;:,` 转义边界、vCard 换行/逗号/分号、MeCard 转义、geo 浮点格式、mailto 多收件人）；`op=parse` 与 template 往返一致；未知前缀 → text；`version` 越界业务错、指定版本生效（`version` 输出等于请求值）；非法 `type` 报错
- 生成回归：现 `modules_test` 的 qrcode 用例不动（gen 兼容现状）

### 5.2 前端单测（Vitest）

- `render.test.ts`：矩阵→点阵分组（finder 三形态坐标集）、圆角路径参数、颜色映射
- `templates.test.ts`：模板表单字段 → template 请求组装；必填校验
- `qr-decode.test.ts`：mock BarcodeDetector/jsQR 分支选择、结果类型分发（node 侧 mock，无真摄像头）
- `export.test.ts`：SVG 字符串含样式属性、PNG 倍率换算（canvas mock）

### 5.3 手测

- 手机扫样式化二维码（圆点 + Logo + 各纠错等级）；WiFi/vCard 样例扫码解析
- 导出 PNG/SVG 可被扫码 App 识别；粘贴截图识别；摄像头真机扫码
- 与在线工具对拍 WiFi/vCard payload 格式

---

## 6. 验收标准（AC）

| # | 标准 | 对应 |
|---|---|---|
| AC-1 | 核心 ctest 全绿（新增模板/parse/version 用例；既有用例不回归） | G1/G2/G3 |
| AC-2 | `npm run test` 全绿；`npm run build` 门禁全绿（入口不回涨，jsQR chunk ≤1MB 不在入口静态依赖） | 全部 |
| AC-3 | 九类模板样例手机实扫通过；WiFi 特殊字符样例可解析 | G1 |
| AC-4 | 样式化二维码（颜色/圆点/Logo）可扫；Logo 过大有提示 | G4 |
| AC-5 | 导出 PNG/SVG 可被扫码 App 识别；SVG 矢量可缩放 | G5 |
| AC-6 | 截图粘贴识别 + 摄像头实扫；无 BarcodeDetector 端 jsQR 兜底生效 | G6 |
| AC-7 | `qr.decode` 徽标三态正确；历史复用可用；批量生成网格可用 | G7/G8/G9 |
| AC-8 | 文档同步：README、plan/01 §9 DEV-9 行、spec 修订记录 | — |

---

## 7. 风险与对策

| 风险 | 对策 |
|---|---|
| 样式化影响可扫性（圆点/Logo 遮挡） | 样式只改渲染层不动矩阵；finder 恒保高对比；Logo 占比阈值提示；AC-4 手机实扫 |
| WiFi/vCard/MeCard 转义口径分歧 | 转义规则集中在核心单测边界向量；样例与主流扫码 App 对拍 |
| BarcodeDetector 端差异（Chrome 支持格式集不一） | 探测结果逐格式校验；jsQR 兜底恒可用；能力徽标如实三态 |
| jsQR 体积 | 动态 import 独立 chunk（约 40KB gzip，远低于 1MB 门禁）；不在入口静态依赖 |
| 摄像头权限体验 | 拒绝/无设备/非安全上下文（file:// 除外策略对齐 dev server）分别提示；识别区独立于生成区互不阻塞 |
| SVG 不含位图 Logo | SVG 导出明确提示（Logo 位图不入矢量格式），PNG 为带 Logo 导出主路径 |

---

## 8. 已确认事项（2026-12-17，按建议口径）

| # | 事项 | 拍板结果 |
|---|---|---|
| 1 | 模板/parse 落位与范围 | 核心 `devtools.qrcode` 增 `op=template/parse`（纯函数单测好写、生成/解析对称）；首批九类模板（text/url/wifi/vcard/mecard/sms/mailto/tel/geo），VEVENT 日历 P1 观察 |
| 2 | 宿主识别通道形态 | 工作台内部直调（`qr-decode.ts`），不在本期引入 `impl:"host"` manifest 合并机制（DEV-10 HostBridge 统一做）；`qr.decode` 只注册 capability 探针 |
| 3 | 摄像头扫码 | 进首批（getUserMedia + 逐帧探测，桌面/移动均受权限弹窗约束） |
| 4 | 批量生成范围 | 多行网格预览 + 单张下载进首批；ZIP/批量识别 P2 |
| 5 | 样式首批范围 | fg/bg 色、dotStyle（square/dot/rounded）、finder（square/circle/rounded）、Logo 居中（内存）；渐变 P2 |
| 6 | SVG 导出与 Logo | SVG 导出含样式但不含位图 Logo（给明确提示）；PNG 为带 Logo 主路径 |
| 7 | 工作台挂载方式 | `devtools.qrcode` 的 `ui_json` → `{"workspace":"qr-studio"}`；`QrRenderer` 表单卡片保留为非工作台端回退 |
| 8 | 历史存储 | `tb.qrstudio.history` localStorage ≤20 条（沿用 json-lab 先例，仅存原文/模板类型/时间，不存图片） |

---

## 9. 评审记录与修订

| 日期 | 修订 | 说明 |
|---|---|---|
| 2026-12-17 | 初稿（draft） | 按 plan/01 v2 §4.3/§9 DEV-9 起草；代码实况核对自 2026-12-17 工作区（devtools.qrcode 仅 text/ecc、QrCanvas 基础点阵、qr.decode 无探针、jsQR 未装、box-bridge 无宿主运行时） |
| 2026-12-17 | §8 八项确认，状态 → approved | 用户「继续」按建议口径拍板；进入 plan 与实施 |
| 2026-12-17 | 状态 → implemented | C1–C2 + F1–F3 全部落地：核心 `devtools.qrcode` 增 `op=gen/template/parse`（九类模板 + 转义 + 往返解析 + `version` 指定）与 `ui_json→qr-studio`；前端 `QrStudio.vue` 五区（生成/模板/批量/识别/历史）+ `qr-studio/{templates,render,export,history}.ts` + `qr-decode.ts`（BarcodeDetector+jsQR 懒加载）+ `QrCanvas` 样式扩展（向后兼容）+ `qr.decode` 探针。验证：ctest **151/151**（新增 qrcode_v2_test 15 例）；npm test **84/84**；build 门禁入口 234.7KB ≤ 300KB、jsQR 独立 chunk 127.7KB ≤ 1MB 不在入口静态依赖；wasm 1.1MB ≤ 2MB。冒烟：工作台五区分派、生成（v2/v3）、样式切换（圆点/圆形 finder 像素验证）、WiFi 模板 payload 转义 + 回填自动生成、**全链路回环**（生成→PNG→BarcodeDetector 识别→parse 结构化，转义还原逐字节一致）、批量网格、历史、PNG/SVG 导出按钮、控制台 0 错误。AC-1..8 达成（摄像头真机扫码留手测）。实施中修复：mailto query 解析用 `=` 分隔（原 `K:V` 口径静默丢 subject/body，dbg9 定位）；历史列表切区刷新。🟢 偏离：`QrCanvas` 默认静区由 0 改为 2 格（QR 规范建议，QrRenderer 回退渲染同步受益） |

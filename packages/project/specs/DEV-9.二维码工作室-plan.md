# DEV-9 实施计划（二维码工作室）

> 状态：`done`（2026-12-17 全部步骤完成）｜日期：2026-12-17｜依据：`specs/DEV-9.二维码工作室.md`（approved → implemented，§8 八项按建议口径拍板）
> 约束：不改 C ABI；manifest 只增不改；不 commit/push；识别不占 wasm。

## 1. 设计概述

- **核心**：`devtools.qrcode` 增 `op` 参数（`gen` 默认兼容现状 / `template` / `parse`）。template 九类 payload 拼装（WiFi/MeCARD 转义 `\ ; , : "`、vCard 3.0 转义 `\n ; ,`）；parse 识别前缀返回 `{kind,fields,label}`（未识别归 text）；gen 增 `version`（0=auto / 1–40，qrcodegen `encodeSegments` 指定 minVersion，mask 自动）。模块注册补 `ui_json = {"workspace":"qr-studio"}`（box::Module 第 6 字段，codec 先例）。
- **前端**：`qr-studio` 工作台五 tab（生成 / 模板 / 识别 / 批量 / 历史）；样式渲染纯函数 `render.ts`（矩阵 → 点阵分组 + finder 独立绘制指令，canvas/SVG 双消费）；导出 `export.ts`（SVG 字符串 / PNG canvas / 剪贴板降级下载）；识别 `qr-decode.ts`（BarcodeDetector 优先 + jsQR 动态 import 兜底，摄像头 getUserMedia 逐帧）；`tb.qrstudio.history`（沿用 json-lab 模式 ≤20 条）；capabilities 注册 `qr.decode` 探针（`'BarcodeDetector' in window`）；box-ui `QrCanvas.vue` 向后兼容扩展样式 props。

## 2. 改动范围

| 文件 | 动作 |
|---|---|
| core/src/modules/devtools/qrcode_gen.cpp | ★ op 分派 + template/parse + version + ui_json |
| core/tests/qrcode_v2_test.cpp | ★ 新增（模板转义/parse 往返/version） |
| core/CMakeLists.txt | ★ 测试接线 |
| frontend/apps/web/package.json | ★ 增 jsqr |
| frontend/apps/web/src/workspaces/QrStudio.vue | ★ 新增 |
| frontend/apps/web/src/workspaces/qr-studio/{templates,render,export,history}.ts | ★ 新增 |
| frontend/apps/web/src/workspaces/qr-decode.ts | ★ 新增 |
| frontend/apps/web/src/capabilities.ts | ★ qr.decode 探针 |
| frontend/apps/web/src/registry/workspaces-register.ts | ★ 注册 |
| frontend/apps/web/tests/unit/{qr-render,qr-templates,qr-decode}.test.ts | ★ 新增 |
| frontend/packages/box-ui/src/components/QrCanvas.vue | ★ 样式 props 向后兼容扩展 |
| box-bridge / C ABI | 无改动（识别走宿主 JS；capability 徽标文案已有分支） |

## 3. 实施步骤

| 步骤 | 内容 | 验证 |
|---|---|---|
| C1 | qrcode_gen.cpp 重构 op 分派 + 九类 template + parse + version | ctest（新 qrcode_v2_test + 既有 modules_test 不回归） |
| C2 | 模块注册补 ui_json；CMake 接线；wasm 重建 | ctest 全绿 + 体积记录 |
| F1 | jsqr 安装；qr-studio/{templates,render,export,history}.ts | vitest |
| F2 | QrCanvas 样式扩展 + QrStudio.vue 五区 + qr-decode.ts + 探针 + 注册 | vitest + 浏览器冒烟 |
| F3 | npm test + build 门禁全绿 | 输出记录 |
| V | 浏览器冒烟 + 文档回写 + 记忆 + 摘要 | — |

## 4. 关键实现口径（spec 已拍板的落地细化）

- **template 契约**：`{"op":"template","type":"wifi","fields":{...}}` → `{ok:true,text,payload_type}`。九类与字段：
  - `text`：{text}；`url`：{url}
  - `wifi`：{ssid, password?, encryption?: WPA|WEP|nopass(默认 WPA), hidden?} → `WIFI:T:WPA;S:ssid;P:pass;H:true;;`（hidden 仅 true 时输出）
  - `vcard`：{full_name?, org?, title?, phone?, email?, url?, note?, address?} → `BEGIN:VCARD\nVERSION:3.0\nFN:...\nEND:VCARD`（仅输出非空字段，字段序 FN/N/ORG/TITLE/TEL/EMAIL/URL/ADR/NOTE）
  - `mecard`：{name?, phone?, email?, url?, memo?} → `MECARD:N:...;TEL:...;EMAIL:...;URL:...;NOTE:...;;`
  - `sms`：{phone, message?} → `SMSTO:phone:message`（无 message → `SMSTO:phone:`）
  - `mailto`：{email, subject?, body?} → `mailto:email?subject=..&body=..`（URL 编码 query；无附加字段 → `mailto:email`）
  - `tel`：{phone} → `tel:phone`；`geo`：{lat, lng} → `geo:lat,lng`
- **转义口径**：WiFi/MeCARD 值中 `\ ; , : "` 前加 `\`（单测给含全部 5 字符的边界向量）；vCard 值中换行→`\n`、`;`/`,`→`\;`/`\,`；phone/email/url 不转义（仅透传，格式校验从宽不做）。
- **parse 契约**：前缀匹配顺序 WIFI:/MECARD:/BEGIN:VCARD/SMSTO:/mailto:/tel:/geo:/http(s):// → kind wifi/mecard/vcard/sms/mailto/tel/geo/url；均不匹配 → text。WiFi 按 `T/S/P/H` 拆（去转义）；vCard 按行 `KEY:VAL` 取 FN/TEL/EMAIL/URL/ORG；MeCARD 按 `;` 分段取 N/TEL/EMAIL/URL/NOTE（去转义）。响应含 `label`（中文类型名）。
- **version 参数**：0/auto=现状 `encodeText`；1–40 = `encodeSegments({makeBytes(text)}, level, v)`；越界或放不下 → 业务错（沿用现错误文案口径：指定版本放不下单独报错）。
- **渲染规则（render.ts）**：输入 `{modules,size,margin,dotStyle,fg,bg,finderStyle}` → 输出绘制指令：`dots`（数据模块坐标列表）、`finders`（三个 `{x,y}` 与独立绘制指令 `finderShape`）。dotStyle：square=整格方块、dot=半径 0.45 格圆、rounded=圆角 0.3 格；finder：square=按矩阵回字原样、circle=外环圆环(r3.5/宽1)+中心实心圆(r1.5)、rounded=圆角矩形环+中心圆角块；fg/bg 颜色透传；margin 为静区格数（画布四周留 bg 色）。finder 区域 (0,0)/(size-7,0)/(0,size-7) 的 7×7 模块不计入 dots。
- **导出（export.ts）**：`svgString(opts)`：rect 背景 + 每模块 path（按 dotStyle 生成 `M..h..`/circle）/finder path，含样式不含 Logo（`<text>` 注释提示）；`pngBlob(opts,pixels|scale)`：离屏 canvas + 可选 Logo drawImage（占比>0.22 前置提示）；剪贴板 `ClipboardItem` 失败 → `<a download>` 降级。
- **识别（qr-decode.ts）**：`hasBarcodeDetector()`；`decodeBlob(blob)`：createImageBitmap → 画到 canvas → BarcodeDetector.detect（catch/不可用）→ jsQR(imageData)；`decodeFrame(videoEl)` 摄像头逐帧；返回 `{text, source:'detector'|'jsqr'}`；错误信息含权限/无设备/非安全上下文区分文案。jsQR `import('jsqr')` 懒加载，chunk 门禁沿用 1MB。
- **批量（QrStudio 内）**：textarea 每行一条 → 统一 ecc/样式参数 → 网格预览（QrCanvas 小尺寸）→ 每张「下载 PNG」按钮（文件名 `qrcode-N.png`）。
- **历史（history.ts）**：`tb.qrstudio.history`，`{ts, kind, text}`（kind=模板类型或 text），去重、≤20 条，一键复用回填生成区。
- **QrCanvas 兼容**：新增 props 全带默认值（fg='#000000'、bg='#ffffff'、dotStyle='square'、finderStyle='square'、logo?: string(dataURL)、logoRatio?: 0.22），旧调用（QrRenderer）零改动。

## 5. 风险与应对

- 转义口径分歧：全部边界向量进核心单测；手测样例与手机扫码 App 对拍。
- BarcodeDetector 格式集差异：detect 失败即走 jsQR，不做逐格式预检；徽标三态如实。
- 摄像头非安全上下文（http://非localhost）不可用：探测+文案区分，识别区图片路径不受影响。
- jsQR 体积：动态 import 独立 chunk；门禁脚本已有 1MB 上限。
- finders 判定依赖标准定位图案：qrcodegen 输出恒含三个 7×7 finder，位置固定，无风险。

## 6. 完成定义（DoD）

1. ctest 全绿（qrcode_v2 + 既有 136 例不回归）；wasm 重建体积记录。
2. `npm run test` 全绿；`npm run build` 门禁全绿（入口不回涨；jsQR 独立 chunk ≤1MB）。
3. 浏览器冒烟：模板九类生成、样式渲染（圆点/finder/Logo）、PNG/SVG 导出、图片识别、类型解析、历史、批量网格。
4. 文档同步：README、plan/01 §9 DEV-9 行、spec §9、全局记忆。

## 7. 偏离记录与 DoD 结果（2026-12-17 收尾）

| # | 偏离 | 严重度 | 处置 |
|---|---|---|---|
| 1 | `QrCanvas` 默认静区由 0 改为 2 格（QR 规范建议值；新增 props 均带默认值，旧调用方 `QrRenderer` 零改动、渲染同步受益） | 🟢 | 接受现状，spec §9 已登记 |
| 2 | 批量生成前端自限 50 条（浏览器渲染保护，plan 未规定数值） | 🟢 | 实现细节，接受 |

实施中修复的两个真实缺陷（非偏离）：① mailto query 解析原用 `K:V` 口径（`kv_value` 找 `:`），query 实际为 `=` 分隔 → subject/body 静默丢弃，由新增单测暴露（SegFault：`find("subject")` 空指针），dbg9 最小复现定位后改前缀匹配；② 历史列表 `history` ref 仅 setup 时读取，生成后切历史区不刷新 → runGen 直接赋值 pushHistory 返回列表 + watch(section) 重读。

DoD 核验：① ctest **151/151**（qrcode_v2_test 15 例：九类模板转义边界/parse 往返/version 指定与越界；既有 136 例零回归）；wasm 重建 **1.1MB ≤ 2MB**。② npm test **84/84**（qr-render/qr-templates/qr-decode 新增）；build 门禁全绿（入口 **234.7KB ≤ 300KB**，jsQR 独立 chunk **127.7KB ≤ 1MB** 不在入口静态依赖，vue-tsc 零错误）。③ 冒烟全过（详见 spec §9）；摄像头真实扫码需真机授权，列为遗留手测。④ 文档已同步（README、plan/01 §9、spec §9、全局记忆）；全程未 commit。

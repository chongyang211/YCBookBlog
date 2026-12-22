# 内核兼容矩阵留档（DEV-27 G2，plan/05 §6 维度 6）

> 口径：逐能力项标「支持 / 降级 / 禁用」+ 禁用项替代说明；Chromium 项由 e2e 冒烟佐证（`frontend/apps/web`，`npm run e2e`），其余内核待实测。
> 留档日期：2026-12-21｜代码基点：未提交工作树 @ DEV-27｜复核触发：发布前重跑 e2e + 每季度人工复核一次。

## 能力项矩阵

| 能力项 | Chromium（Chrome 142/macOS，e2e 佐证） | Safari | Firefox | Android WebView |
|---|---|---|---|---|
| wasm 主核（box_core，SIMD-128/bulk-memory 默认目标） | 支持（e2e：工具页加载、压缩出结果） | 待实测（Safari 15+ 理论支持） | 待实测（Firefox 89+ 理论支持） | 待实测（Chrome 内核 WebView 同 Chromium） |
| L1 独立 wasm（box_media_audio/image，STANDALONE_WASM） | 支持（vitest jsdom 侧加载 + 对齐单测；浏览器路径待 e2e 扩项） | 待实测 | 待实测 | 待实测 |
| Canvas 2D 像素链（滤镜/缩放/水印） | 支持 | 待实测 | 待实测 | 待实测 |
| OffscreenCanvas + Worker | 支持（Worker 托管走 Worker 全局） | 待实测（Safari 16.4+） | 待实测（105+） | 待实测 |
| WebCodecs（视频重编码） | 支持（能力探针 `capabilities.ts` 动态判定） | 降级：探针判定缺失时走 mediabunny 转封装/禁用项提示 | 降级：同左 | 待实测 |
| BarcodeDetector（二维码识别） | 降级：缺失时动态 import jsQR（NOTICE 已登记） | 降级：同左 | 降级：同左 | 支持/降级按系统 WebView |
| AudioContext / Web Audio 解码 | 支持 | 待实测 | 待实测 | 待实测 |
| `ctx.filter`（CSS 模糊） | 支持 | 支持 | 支持 | 待实测 |
| File System Access（保存/读取大文件） | 降级：走 Blob 下载兜底 | 禁用：Blob 下载兜底 | 禁用：Blob 下载兜底 | 禁用：Blob 下载兜底 |

## 已知降级/禁用项的替代说明（逐项）

| 项 | 替代路径 | 落点 |
|---|---|---|
| WebCodecs 缺失 | mediabunny 转封装（MPL-2.0，懒加载）或提示换端（NEEDS_REENCODE 文案） | `video-studio/engine/capabilities.ts` |
| BarcodeDetector 缺失 | jsQR 动态 import（Apache-2.0，懒加载） | `workspaces/qr-decode.ts` |
| AAC 编码缺失 | 提示改用 MP3 / WAV 输出 | 音频工坊导出参数区 |
| 动图逐帧解码缺失 | 提示换用 Chrome / Edge | 图片工坊动图 tab |

## e2e 佐证口径

`npm run e2e`（Playwright + 系统 Chrome，`channel:'chrome'`）覆盖：首页可达、新壳工作台进入、图片压缩处理夹具出结果、音频信息读取 WAV 出元数据表（DEV-28）、设置页许可可见、安全工作台解开 CryptoJS 生成的 DES / 3DES / RC4 数据、SM4 raw 加密与哈希工具 SM3 选项（DEV-30）；另有 `e2e/a11y.spec.ts` axe 四页扫描（DEV-29 建三页，DEV-30 增安全工作台）。扩展矩阵断言随内核实测补充，不在本轮。

## 待实测清单（需用户/设备配合）

- Safari（macOS）、Firefox（桌面）、Android WebView（真机）逐能力项复跑本表；
- 移动端 iOS Safari 的 wasm 内存上限（大图/长音频路径）。

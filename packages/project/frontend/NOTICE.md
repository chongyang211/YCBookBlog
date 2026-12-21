# frontend NOTICE —— 前端第三方依赖许可登记

## npm 依赖（版本以 frontend/package-lock.json 实锁为准）

| 依赖 | 许可 | 用途 | 引入位置 |
|---|---|---|---|
| vue / vue-router | MIT | 应用框架与路由 | apps/web |
| @tauri-apps/api / @tauri-apps/cli | MIT / Apache-2.0 | 桌面壳桥接 | apps/web |
| CodeMirror 6 系列（@codemirror/*） | MIT | 代码编辑器 | packages/box-ui（详见 box-ui/NOTICE.md） |
| vitest / @vue/test-utils / jsdom | MIT | 前端单测 | apps/web（devDependencies） |
| jsqr ^1.4.0 | Apache-2.0 | 二维码识别兜底（DEV-9，BarcodeDetector 缺失时动态 import） | apps/web |
| fflate ^0.8.4 | MIT | 批量结果 zip 打包（DEV-13 批二 export-zip，DEV-14 音频工坊复用） | apps/web |
| @breezystack/lamejs 1.2.7 | LGPL-3.0 | MP3 编码（DEV-14 音频工坊；**懒加载独立 chunk**，不进入口；源码 https://github.com/breezystack/lamejs ；npm `lamejs@1.2.1` 有 MPEGMode 缺陷故用此 patched fork） | apps/web |
| mediabunny 1.66.8 | MPL-2.0 | 视频容器读写/转封装/重编码编排（DEV-16 视频工坊）+ 音频提取升级 M4A 直通/OGG·AAC（DEV-16 批一）；**懒加载独立 chunk**，不进入口；MPL 文件级隔离；源码 https://github.com/Vanilagy/mediabunny | apps/web |
| gifenc 1.0.3 | MIT | GIF 编码（DEV-18 视频转 GIF，quantize/applyPalette 全局调色板）；**静态 import 但仅被 GIF tab 懒加载组件引用**，不进入口；源码 https://github.com/mattdesl/gifenc | apps/web |
| @playwright/test 1.66.1 | Apache-2.0 | e2e 冒烟（DEV-27；**devDependency 不进产物**，浏览器走系统 Chrome `channel:'chrome'`）；源码 https://github.com/microsoft/playwright | apps/web |
| @axe-core/playwright 4.10.x | MPL-2.0 | e2e 可访问性自动扫描（DEV-29；**devDependency 不进产物**，axe-core 引擎 MPL 文件级隔离）；源码 https://github.com/dequelabs/axe-core-npm | apps/web |

## 图标

- Lucide 风格内联 SVG（ISC），手工近似摘录，见 `packages/box-ui/NOTICE.md`

## 懒加载约定

- CodeMirror 语言包只经 `box-ui/CodeEditor` 子路径动态 `import()`，不进入口 chunk；
- jsQR / lamejs / mediabunny 均为运行时动态 `import()`（识别、MP3 编码与视频管线首用时才加载），不进入口 chunk；gifenc 经懒加载 tab 组件（GifTab）间接独立分包，同不进入口；
  体积门禁见 `apps/web/scripts/check-bundle.mjs`。

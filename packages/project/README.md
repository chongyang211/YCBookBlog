# 百宝箱（ToolBox）

覆盖 macOS / Windows / Linux / Web / Android / iOS 六端的分类别工具集应用。
设计文档：plan/00.百宝箱技术设计方案.md（v2，单一事实来源）。

## 当前状态

- **M0 骨架已完成**：C ABI 契约（`core/include/box/box.h`）、模块注册表、
  manifest（11 个分类）、内置极简 JSON、GoogleTest 单测、冒烟程序
- **M1 垂直切片已完成**：wasm 桥（`frontend/packages/box-bridge`）+ Vue3 壳
  （`frontend/apps/web`，Vite 热更新调试）+ `devtools.json.pretty` 浏览器可见可点
- **M2 工具框架铺量已完成**：通用渲染器四种（文本/多行、数字滑条、下拉选择、开关，
  另加 number 输入）+ P0 工具六件（编码转换 / 文本哈希 / 进制转换 / 单位换算 /
  字数统计 / 密码生成器），单测 35/35；新增工具只写核心侧，前端零改动
- 游戏接口（`box_game_*`）与长任务接口（`box_task_*`）契约已定，实现分别等 M3/M4
- 桌面壳（Tauri）/移动壳（Capacitor）属 M1+ 后续里程碑

## 目录结构

```text
project/
├─ plan/
│  ├─ 00.百宝箱技术设计方案.md   # 单一事实来源
│  ├─ 01.开发工具设计方案.md     # draft：JSON/加解密/二维码，开源库选型
│  ├─ 02.游戏盒设计方案.md       # draft：现成项目评估、候选品类、待拍板
│  └─ 03.文件助手设计方案.md     # draft：任务字节通道、核心/宿主落位规则
├─ core/                      # C++ 核心
│  ├─ include/box/box.h      # C ABI 契约头（唯一稳定边界）
│  ├─ src/
│  │  ├─ abi/                 # box_api.cpp（ABI 实现 + manifest）+ registry.hpp
│  │  ├─ support/             # json.hpp/cpp + hash.hpp/cpp（MD5/SHA-1/SHA-256）
│  │  └─ modules/
│  │     ├─ devtools/         # hello / json_pretty / hash / codec
│  │     ├─ calc/             # radix / unit
│  │     └─ text/             # wordcount / passgen
│  ├─ tests/                  # GoogleTest
│  └─ apps/smoke.cpp          # 冒烟程序
├─ frontend/                  # npm workspaces 根
│  ├─ packages/box-bridge/    # wasm 桥（六端同一份 TS，无生成文件，factory 注入）
│  └─ apps/web/               # Vue3 + Vite 主站（hash 路由 /、/c/:分类、/t/:工具）
├─ scripts/
│  ├─ build.sh                # 核心：配置 + 构建 + 单测 + 冒烟
│  └─ build-wasm.sh           # wasm：核心 → apps/web 所需的 js 胶水 + wasm 二进制
├─ emsdk/                      # Emscripten SDK（gitignore，不入库）
└─ build/                      # CMake 构建产物（gitignore，不入库）
```

前端产物（均在 `frontend/apps/web/`，gitignore 不入库）：
`src/wasm/box_core.js`（ESM 工厂）+ `public/wasm/box_core.wasm`（运行期从 `BASE_URL+wasm/` 加载）。

## 快速开始

```bash
# 核心：构建 + 16 个单测 + 冒烟（要求 CMake ≥ 3.21、C++17）
./scripts/build.sh

# wasm：编译核心为 web 应用产物（要求 emsdk/ 已装好，或系统有 emcc）
./scripts/build-wasm.sh

# 前端：首次先在 frontend/ 下 npm install，然后
cd frontend/apps/web && npm run dev     # http://localhost:5180
```

## 新增一个工具模块

1. 在 `core/src/modules/<分类>/` 写实现 + `BOX_REGISTER_MODULE`（参考 `hello.cpp`）
2. 在 `core/CMakeLists.txt` 的 `add_library(box_core OBJECT ...)` 里加一行源文件
3. 补一个 `tests/` 用例；跑 `./scripts/build.sh`
4. 跑 `./scripts/build-wasm.sh` 重建 wasm——前端零改动，工具页按 manifest schema 自动渲染

## 已知取舍

- 内置 JSON 的非整数序列化用 `%.17g`（非最短表示），后续换 yyjson 后解决
- `box_game_*` / `box_task_*` 为契约桩实现，返回 `BOX_ERR_NOT_FOUND` / NULL
- wasm 导出全部 `box_*` 接口（含 game/task），但桥接层 M1 只封装 list/invoke

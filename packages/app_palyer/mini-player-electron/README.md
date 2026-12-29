# MiniPlayer · Electron 桌面端配套工程

## 快速开始

### 环境准备（三端差异）

| 平台 | 必装 |
|------|------|
| **Linux** | `sudo apt install cmake g++ pkg-config` |
| **macOS** | `brew install cmake` + Xcode Command Line Tools |
| **Windows** | VS 2022 Build Tools + CMake |
| **通用** | Node.js ≥ 20.19（Electron 40 的安装脚本依赖 require(esm) 默认启用）+ pnpm 10+ |

标签解析（MP3 / FLAC / MP4 / Ogg / WAV / AAC）全部在 `yc_common` 里手写实现，**不需要 TagLib 等任何系统级媒体库**。

### 三步跑起来

```bash
# 1. 安装 Node 依赖
pnpm install

# 2. 构建并把当前平台的 yc_common 产物接入 resources/native/（dev 命令也会自动执行）
pnpm prepare:native

# 3. 不启 Electron 先 smoke test 一下，确认 FFI 通路
pnpm smoke ~/Music/test.mp3

# 4. 启动 Electron
pnpm dev
```

### 常用脚本

```bash
pnpm native:build               # 只构建 packages/common_abi（增量），不复制
pnpm native:clean               # 清理构建目录与 resources/native 下的产物
pnpm prepare:native:universal   # darwin：构建 arm64 + x86_64 合并的 fat dylib（dist:mac 自动用）
pnpm typecheck                  # 两个 tsconfig 一起做类型检查
```

### 三端打包

```bash
pnpm dist:linux   # dist/MiniPlayer-0.1.0.AppImage + .deb
pnpm dist:mac     # dist/MiniPlayer-0.1.0-universal.dmg（自动用 universal 产物）
pnpm dist:win     # dist/MiniPlayer Setup 0.1.0.exe
```

> dist 前会自动执行 `fetch-native`：有工具链就本机构建，CI 上也可用 `YC_COMMON_BUILD_DIR` 指向预构建产物（见下）。

> ⚠ **macOS 公证**：若要分发给其他用户，还需对 `.app` 和内嵌的 `.dylib` 分别 codesign + notarize。

---

## 共享库从哪里来

应用不再自带 C++ 源码，媒体探测、标签与歌词解析都来自同级的基础库工程：

```text
packages/
├── common_core/                   # C++ 核心（media / net / codec / hash / executor ...）
├── common_abi/                    # 薄薄的 C ABI 层：include/yc/*.h + 绑定 + 测试
│   ├── bindings/typescript/yc_common.ts   # ⭐ koffi 绑定（本工程直接 import 这一份）
│   └── build/electron/            # 本工程的构建目录（fetch-native 自动创建）
└── app_palyer/mini-player-electron/
    ├── src/main/native/
    │   ├── loader.ts              # 按平台解析 resources/native/<lib>
    │   └── bindings.ts            # 加载库、暴露 version / probe / readMetadata / parseLrc
    └── resources/native/          # 运行时加载点（产物 gitignore）
```

`fetch-native.cjs` 的取数顺序：

| 条件 | 行为 |
|------|------|
| 设置了 `YC_COMMON_BUILD_DIR` | 直接从该目录复制，不触发构建（CI 用预构建产物） |
| 未设置 | 对 `packages/common_abi` 跑一次增量 CMake（`build/electron`），再复制 |

`--universal` 用 `CMAKE_OSX_ARCHITECTURES=arm64;x86_64` 一次构建出 fat dylib（构建目录 `build/electron-universal`），不需要 lipo。
`--all` 从 `YC_COMMON_MULTI_DIR`（`<platform-arch>/<lib>` 布局）带入全部平台，`loader.ts` 运行时按 `${process.platform}-${process.arch}` 挑选。

| 环境变量 | 作用 | 默认值 |
|---------|------|-------|
| `YC_COMMON_DIR` | `common_abi` 工程根 | `packages/common_abi` |
| `YC_COMMON_BUILD_DIR` | 已有产物目录（设置后不构建） | 无 |
| `YC_COMMON_MULTI_DIR` | `--all` 的多平台产物目录 | 无 |

---

## 应用只用到的 C ABI

| 函数 | 用途 |
|------|------|
| `yc_version_string` / `yc_abi_version` | 版本自检；绑定层加载时先比对 ABI major，不一致直接抛错 |
| `yc_last_error_message` | 失败原因 |
| `yc_media_probe_file` / `yc_media_format_name` | 文件头嗅探 → 格式短名（`mp3` / `flac` / `m4a` / `wav` / `ogg` / `opus` / `aac` / `mp4` / `mkv` / `webm` / `mov` / `avi`） |
| `yc_media_read_info` | 标题 / 艺术家 / 专辑 / 时长 / 码率（封面与更多字段绑定里也有，本工程暂未展示） |
| `yc_lrc_parse` / `yc_lrc_count` / `yc_lrc_line_at` | LRC 歌词解析 |

格式名以库的 `yc_media_format_name` 为准，应用侧不再维护枚举表。

**查看符号导出是否正确**（排查 `koffi.load` 成功但函数报错的情况）：

```bash
# macOS
nm -gU resources/native/libyc_common.dylib | grep ' _yc_'
# Linux
nm -D resources/native/libyc_common.so | grep ' _yc_'
# Windows（Visual Studio 开发者命令行）
dumpbin /EXPORTS resources\native\yc_common.dll | findstr yc_
```

---

## FFI 边界三条铁律（必读）

1. **所有权显式**：库返回的堆内存由 `yc_media_info_free` / `yc_lrc_free` 释放；绑定层已把释放闭合在函数内部，调用方只拿到普通 JS 值
2. **变长数据三件套**：指针 + 长度 + 释放函数（禁止 `\0` 结尾字符串夹二进制数据，封面就是 `cover + cover_size`）
3. **只传 C 基础类型**：string / int / buffer / POD struct；禁止传 C++ 对象或 STL 容器

---

## 常见问题

### Q: `[yc_common] Shared library not found`
`resources/native/` 下没有当前平台的产物。执行 `pnpm prepare:native`。

### Q: `Error: Could not load library` / `cannot open shared object file`
产物不在预期位置或缺少系统依赖。`yc_common` 只依赖 libc++ / libSystem（Linux 为 libstdc++），正常无需额外安装：
- Linux: `ldd resources/native/libyc_common.so`
- macOS: `otool -L resources/native/libyc_common.dylib`

### Q: `metadata_read failed: ...`
冒号后是库给出的原因（文件不存在 / 格式不支持 / 读取失败）。用 `pnpm smoke <文件>` 可直接复现。

### Q: Electron 启动闪退 / 白屏
- 开发期：按 `F12` 打开 DevTools 看 renderer 错误
- 主进程错误：在 `pnpm dev` 的终端输出里查
- `app.isPackaged` 判断不同路径时常出 bug，可在 main/index.ts 打 `console.log(process.resourcesPath)` 验证

### Q: 为什么没用 node-addon-api（N-API）而用 koffi FFI？
**koffi 调用没有编译期绑定**（库换了不用重编 Node 侧，同一份绑定 Node 脚本与 Electron 主进程都能用），N-API 性能略好且异常传播更自然。本案例优先 koffi 是为了演示 "**C ABI 作为通用桥**" 的工程哲学。

---

## 跟 Qt 桌面篇的横向对照

| 维度 | Qt 篇 (`code/App/mini-player-qt/`) | 本工程 |
|------|-----------------------------------|-------|
| 代码量 (v0.1) | ~2600 行 C++ | ~460 行 TS + 配置（C++ 能力由 yc_common 提供） |
| 启动速度 | 冷启 < 500ms | 冷启 1.5-2.5s（Chromium 初始化） |
| 产物大小 | 30-50 MB | 150-200 MB（Electron 含 Chromium） |
| UI 一致性 | 平台原生外观 (QSS 可深度自定义) | Web UI (完全跨平台一致) |
| 用 C++ 的方式 | 作主语言 | 作服务提供者 (koffi FFI 边界) |
| 典型代表产品 | Krita / Qt Creator | VS Code / Figma Desktop / Obsidian |

**学完两篇最大的收获**：你会清楚"**何时该下沉到 C++**"的工程决策——这远比掌握某个具体框架更重要。

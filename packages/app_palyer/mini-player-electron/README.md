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
pnpm test                      # Vitest：队列 / 播放模式 / 歌词与字幕解析 / 会话持久化 / media:// 编解码 纯逻辑 + yc_kv/yc_log 绑定
pnpm typecheck                 # 两个 tsconfig 一起做类型检查
pnpm build                     # electron-vite build（main / preload / renderer）
pnpm smoke:app                 # 构建后以 MINI_PLAYER_SMOKE=1 启动 Electron：页面加载完自动走一遍 IPC → yc_kv → media:// 自检并退出
                               #   stdout 打印 SMOKE OK {…}，退出码 0；SMOKE FAILED 为 1；20 秒超时为 2（macOS / Linux）
pnpm native:build               # 只构建 packages/common_abi（增量），不复制
pnpm native:clean               # 清理构建目录与 resources/native 下的产物
pnpm prepare:native:universal   # darwin：构建 arm64 + x86_64 合并的 fat dylib（dist:mac 自动用）
```

### 打包安装包

```bash
pnpm pack:mac     # dist/MiniPlayer-<ver>-universal.dmg（fetch-native --universal → build → electron-builder → 产物检查）
pnpm pack:win     # dist/MiniPlayer Setup <ver>.exe（mac 主机交叉构建 nsis x64）
pnpm dist:linux   # dist/MiniPlayer-<ver>.AppImage + .deb（配置保留，未在验证范围）
pnpm dist:mac     # 旧三段式入口（等价 pack:mac 但无产物检查）
```

`pack.mjs`（`scripts/packaging/`）编排出包全链路并做产物健全性检查：dmg/exe 存在、
koffi 原生模块已被 smartUnpack 解到 `app.asar.unpacked/`、原生库在
`Contents/Resources/native`（extraResources 布局位，不进 asar）、打印 dist 体积。
原生库缺失时提前报错终止（拒绝产出运行时崩溃的"假成功"包）。

**原生库来源**：
- mac：`fetch-native --universal` 现场构建 fat dylib（首跑构建 `common_abi/build/electron-universal`，约 1-2 分钟；CI 可用 `YC_COMMON_BUILD_DIR` 指向预构建产物）
- win：取 `common_abi/build/yc-win-x64/yc_common.dll`（`bash scripts/build_package/build_all.sh win-x64` 交叉产出；可用 `YC_COMMON_WIN_DIR` 覆盖）

**打包态已验证**（2026-12-30）：dmg 挂载启动正常，native 日志（`logs/main.log`）与 yc_kv 初始化均工作，即 FFI 库从 `resourcesPath/native` 加载、koffi 原生模块 dlopen 成功。

> ⚠ **未签名分发**：mac 包用 `identity: null`（ad-hoc），首次打开触发 Gatekeeper 提示，
> 右键打开或 `xattr -cr /Applications/MiniPlayer.app` 解除；Windows exe 触发 SmartScreen 提示，
> 点"仍要运行"。正式分发需配证书 + 签名公证（mac 侧还需对内嵌 dylib 一并 codesign）。

> 🖼 **占位图标**：`packaging/` 下的 icon.icns/ico/png 复用自 project Tauri 壳的同品牌素材，
> 正式美术资源出来后同名替换即可。

---

## v0.2 功能与结构

v0.2 从骨架重写为完整播放器，页面结构与 Web 端对齐：

| 分类 | 实现 |
|------|------|
| 导入 | 选文件 / 选文件夹 / 拖拽（经 `webUtils.getPathForFile` 取路径）/ 系统"用本应用打开"与第二实例传入；递归扫描，每 8 个文件让出一次事件循环；封面落盘 `userData/covers`；失效条目重扫时清理 |
| 曲库 | 全部 / 音频 / 视频 / 收藏 / 最近播放，搜索，排序；封面内嵌优先、无则色块占位 |
| 播放 | 播放 / 暂停 / 上下首 / 进度拖动与悬停提示 / 音量与静音 / 倍速 / 顺序·单曲·随机·列表循环；`navigator.mediaSession` 接系统媒体键与控制面板 |
| 队列 | 查看、拖动排序、移除、插入下一首；队列与进度经 yc_kv 持久化，重启恢复 |
| 歌词 / 字幕 | 同名 `.lrc`（GBK 回退解码）与内嵌歌词、同名 `.srt` / `.vtt` 字幕，均由 `src/shared/lyrics.ts` 解析 |
| 设置 | 主题 / 默认音量 / 启动恢复 / 倍速，全部经 IPC 写入 yc_kv |

```text
src/
├── shared/            # 纯逻辑，Vitest 直接覆盖：types(Api 契约) queueLogic persistence lyrics mediaUrl
├── main/              # Electron 主进程
│   ├── index.ts       # 单实例锁、open-file、窗口、冒烟模式
│   ├── mediaProtocol.ts   # media:// 协议：流式 Range 响应（206 / Content-Range）
│   ├── library.ts     # 曲库 + yc_kv 键空间（media:/fav:/history:/setting:/session:）
│   ├── ipc.ts         # 每个 Api 方法一个 handler，参数按 string / string[] 校验
│   ├── log.ts         # yc_log 转发，失败回退 console
│   └── native/        # 共享库加载 + 绑定入口
├── preload/index.ts   # contextBridge 暴露 window.api
└── renderer/          # React + zustand
    ├── store/         # usePlayer / useLibrary / useToast / engineBridge
    └── components/    # Sidebar LibraryPage PlayingPage SettingsPage PlayerBar QueuePanel PlayerEngine ToastHost
```

关键取舍：

- **媒体走 `media://`，不走 `file://`**：Chromium 对 `file://` 媒体不支持 Range 请求，拖动进度与中文 / 空格路径都不可靠；自定义协议由主进程按 `Range` 头回 206，`index.html` 的 CSP 只放行 `media:`。
- **持久化走 yc_kv**：不再引入 better-sqlite3；`yc_kv` 是追加式日志 + 自动整理，`yc_kv_sync` 落盘。同一目录在进程内只能打开一次，主进程持有唯一句柄。
- **单实例 + 文件关联**：`electron-builder.yml` 声明 `fileAssociations`；第二个实例把文件参数交给第一个实例后退出。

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
    │   └── bindings.ts            # 加载库、暴露 version / probe / readMetadata / parseLrc / kvOpen / log*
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
| `yc_kv_open` / `yc_kv_put` / `yc_kv_get` / `yc_kv_remove` / `yc_kv_contains` / `yc_kv_count` / `yc_kv_sync` / `yc_kv_close` | 曲库、收藏、历史、设置、会话的持久化 |
| `yc_log_config_init` / `yc_log_init` / `yc_log_write` / `yc_log_flush` / `yc_log_shutdown` | 主进程日志（分级、按大小滚动、异步落盘） |

格式名以库的 `yc_media_format_name` 为准，应用侧不再维护枚举表。

> koffi 绑定 `char**` 输出的坑：`koffi.out(koffi.pointer('char', 2))` 会直接转成字符串但丢失原始指针（无法 `yc_free`）；声明成 `pointer('void', 2)` 再 `koffi.decode(ptr, 'str')` 会让进程直接崩溃。因此绑定里的 `getString` 统一走 `yc_kv_get`（指针 + 长度），再按 UTF-8 解码并释放。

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
| 代码量 (v0.2) | ~2600 行 C++ (v0.1) | ~2900 行 TS/TSX + ~260 行测试（C++ 能力由 yc_common 提供） |
| 启动速度 | 冷启 < 500ms | 冷启 1.5-2.5s（Chromium 初始化） |
| 产物大小 | 30-50 MB | 150-200 MB（Electron 含 Chromium） |
| UI 一致性 | 平台原生外观 (QSS 可深度自定义) | Web UI (完全跨平台一致) |
| 用 C++ 的方式 | 作主语言 | 作服务提供者 (koffi FFI 边界) |
| 典型代表产品 | Krita / Qt Creator | VS Code / Figma Desktop / Obsidian |

**学完两篇最大的收获**：你会清楚"**何时该下沉到 C++**"的工程决策——这远比掌握某个具体框架更重要。

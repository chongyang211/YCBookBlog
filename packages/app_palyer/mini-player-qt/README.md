# MiniPlayer · Qt 桌面端（C++ 三端共用）

> 对应书中 `10.Apps/05.综合音视频案例/05.Qt桌面三端版.md` 的工程落地。
>
> **95% 代码三端共用（Linux / macOS / Windows），5% 平台特化放在 `src/platform/<os>/`。**
> 当前版本：**v0.2.0 (2026-12-29)** · 在 v0.1 基础上接入跨平台基础库 `yc_common`（标签/封面/内嵌歌词、LRC、日志），
> 补齐队列面板与重启恢复、拖拽导入、倍速、喜欢、播放失败自动跳过，并落地三平台系统媒体控制。
> 依赖同仓库 `packages/common_abi`（`yc_common`）：优先 `find_package(YcCommon)`，找不到时自动以子目录方式编入静态库。

## 快速上手

### 1. 环境需求

- Qt **6.4+**（推荐 LTS 6.5 或 6.6），通过 Qt 官方 Online Installer 或系统包管理器安装
- 支持 C++17 的编译器：GCC 10+ / Clang 13+ / MSVC 2019+
- CMake **3.21+**
- SQLite 由 Qt 自带的 QSQLITE 驱动承载，无需额外安装
- `yc_common`：已安装（`find_package(YcCommon)`）或源码树位于 `../../common_abi`（默认自动编入静态库）
- 可选：Qt6 Test 模块（有则编译并注册 `miniplayer_tests`，没有则跳过测试目标）

### 2. 构建命令

```bash
cd code/App/mini-player-qt
cmake -S . -B build -DCMAKE_PREFIX_PATH=<你的 Qt 安装路径>  # 例如 ~/Qt/6.6.3/gcc_64
cmake --build build --config Release -j
ctest --test-dir build --output-on-failure     # QtTest（需 Qt6Test；用 offscreen 平台，无需显示器）
```

新增代码以 `-Werror` 编译，任何告警都会让构建失败。

**Qt 路径示例**：

| 平台 | 典型 CMAKE_PREFIX_PATH |
|------|------------------------|
| macOS | `/Users/<me>/Qt/6.6.3/macos` 或 `/opt/homebrew/opt/qt@6` |
| Linux | `/opt/Qt/6.6.3/gcc_64`，或 `apt install qt6-base-dev qt6-multimedia-dev` 后无需传路径 |
| Windows | `C:/Qt/6.6.3/msvc2019_64` |

### 3. 运行

```bash
# macOS
open build/MiniPlayer.app
# Linux
./build/MiniPlayer
# Windows (开发时；构建后 POST_BUILD 钩子自动跑 windeployqt)
build\MiniPlayer.exe
```

首次启动会在平台标准数据目录新建 SQLite：

- Linux: `~/.local/share/MiniPlayer/library.db`
- macOS: `~/Library/Application Support/MiniPlayer/library.db`
- Windows: `%APPDATA%\MiniPlayer\library.db`

### 4. 打包安装包（CPack + deployqt）

`cmake --build` 时 POST_BUILD 钩子会自动做 Qt 运行时部署（macOS 走 `macdeployqt` +
`packaging/deploy_fixup.cmake` 收尾；Windows 走 `windeployqt`），随后一条命令出包：

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release   # 仅首次
cmake --build build --target MiniPlayer          # 构建即部署（bundle 自包含）
cd build && cpack -G DragNDrop                   # macOS：MiniPlayer-<ver>-Darwin.dmg
# Windows: cpack -G NSIS（或 TGZ 兜底）；需在 Windows 主机验证
```

macOS 链路要点（均为 2026-12-30 实测结论）：

- **部署后自动收尾**（`packaging/deploy_fixup.cmake`）：纯 QtWidgets 应用会被 macdeployqt
  拖入 virtualkeyboard 插件与整个 QML 栈（应用零消费），且转拷框架不重定位、残留
  `/opt/homebrew` 绝对路径、二次 macdeployqt 不自愈——fixup 剪枝 7 个独占框架 + 插件、
  对残留绝对路径 `install_name_tool` 重定位、ad-hoc 重签。产出后可自行复核：
  `find build/MiniPlayer.app -type f | xargs -I{} sh -c 'file {} | grep -q "shared library" && otool -L {} | grep homebrew'`
  （零输出 = 无 Homebrew 残留，可离机运行）。
- **CPack 钩子**（`packaging/cpack_pre_sign.cmake`）：install 步的 RPATH 修补会使 ad-hoc
  签名失效（Apple Silicon 内核拒绝加载），必须在 `CPACK_PRE_BUILD_SCRIPTS` 重签——
  `CPACK_POST_BUILD_SCRIPTS` 在包文件产出之后才跑，改不到 dmg 内容（踩坑实测）。
- **图标**：`resources/app.icns` / `resources/app.ico` 为占位（复用 project Tauri 同品牌
  素材），正式美术资源同名替换即可。

**`yc_common`（common_abi）无需任何原生库打包步骤**：Qt 端静态链接
（`YcCommon::yc_common_static` PUBLIC 链入 miniplayer_lib，otool 已核实产物无
libyc_common.dylib 引用），与 Electron 端的 `resources/native` 动态库做法完全不同；
若未来改为动态链接，需重新评估并补充对应打包步骤。

> ⚠ 未签名分发：首次打开有 Gatekeeper 提示，右键打开或 `xattr -cr` 解除；
> 正式分发需证书 + 公证。

### 5. 自备测试素材

点右上角「📁 导入目录」选任意本机音乐文件夹，Scanner 会在后台线程扫描（10 万文件内不冻结 UI）。

## 功能覆盖矩阵（对照书中 11 阶段）

| 阶段 | 覆盖 | 对应代码 |
|------|------|---------|
| ① MVP 骨架 | ✅ | `main.cpp` + `MainWindow` |
| ② UI 骨架 + 导航 | ✅ | `MainWindow` 左侧栏 + `QStackedWidget` |
| ③ 媒体扫描与列表 | ✅ | `MediaScanner`（后台 `QThread`） + `MediaListModel/Delegate` + `LibraryPage` |
| ④ 核心播放 + 状态机 | ✅ | `PlayerService`（`QMediaPlayer`+`QAudioOutput`+200ms 节流 tick）+ `PlayerBar` + `ProgressSlider` |
| ⑤ 视频播放 | ✅ 基础 | `PlayingPage` 内嵌 `QVideoWidget` + 全屏按钮 |
| ⑥ 本地持久化 SQLite | ✅ | `DbManager`（WAL/foreign_keys）+ `MediaRepository`（预处理绑定，防注入）|
| ⑦ LRC 歌词 | ✅ | `LyricsParser`（底层 `yc_lrc_*`：多时间戳 / `[offset]` / 双语行）+ `LyricsWidget`；同名 `.lrc` 与内嵌歌词自动匹配 |
| ⑧ 搜索 + 主题 | ✅ | `LibraryPage` debounce 搜索 + `ThemeManager`（QStyleHints::colorScheme）|
| ⑨ 平台特化（MPRIS/SMTC/MPNowPlaying）| ✅ | `SystemMediaAdapter` 抽象 + `platform/macos/MacNowPlayingAdapter.mm`（已本机验证）/ `platform/linux/MprisAdapter`（仅编译检查）/ `platform/windows/SmtcAdapter`（仅 MSVC，**未验证**）；其余情况回退 `StubAdapter` |
| ⑩ EQ + 睡眠定时 | 🟡 睡眠定时 ✅；EQ 保留 | `SleepTimer`（QTimer + 线性淡出）；EQ 需对接 QAudioSink/平台特化 |
| ⑪ CMake 多平台构建 | ✅ | `CMakeLists.txt` 三端条件分支 + Bundle/Install |
| ⑫ 发布质量补齐 | ✅ | `QueueLogic` 纯函数 + `QueuePanel`（查看/跳播/拖动排序/移除/清空）+ 队列重启恢复 + 拖拽导入 + 右键喜欢/下一首播放 + 倍速菜单 + 播放失败 Toast 与自动跳过 + QtTest 49 例 |

## 项目结构

```text
mini-player-qt/
├── CMakeLists.txt            # 一份 CMake 产出三端二进制
├── README.md
├── resources/
│   └── style.qss             # 全局 QSS 设计系统（紫粉渐变 + 深浅两套）
└── src/
    ├── main.cpp              # 入口 + DB 初始化 + 主题 + 挂 QSS
    ├── types/
    │   └── MediaItem.h       # MediaItem / PlaybackState / LoopMode (Q_DECLARE_METATYPE)
    ├── data/                 # ② Repository 层
    │   ├── DbManager.{h,cpp} # SQLite WAL；默认连接名；建表迁移幂等
    │   ├── MediaRepository.{h,cpp}  # 全部预处理 + 绑定（SQL 注入防线）
    │   └── MediaScanner.{h,cpp}     # QDirIterator 后台扫描；yc_media 读标签/时长/封面（封面落缓存目录）
    ├── service/              # ③ PlayerService 层
    │   ├── PlayerService.{h,cpp}    # 心脏：QMediaPlayer + 事件翻译 + seek 标志位 + 200ms 节流；队列持久化/恢复、歌词匹配、失败自动跳过
    │   ├── QueueLogic.{h,cpp}       # 队列推进纯函数（下一首/上一首/移除后落点/移动）
    │   ├── LyricsParser.{h,cpp}     # yc_lrc 解析 + 二分定位（未链接 yc_common 时回退 regex）
    │   ├── SleepTimer.{h,cpp}       # QTimer + 最后 10 秒音量线性淡出
    │   └── ThemeManager.{h,cpp}     # Qt 6.5+ colorScheme 跟随 / 持久化至 QSettings
    ├── ui/                   # ⑤ UI 层
    │   ├── MainWindow.{h,cpp}       # 三栏 shell：Sidebar + Stack + PlayerBar
    │   ├── LibraryPage.{h,cpp}      # 导入目录 + Tab + 搜索 + QListView(Model/Delegate)
    │   ├── PlayingPage.{h,cpp}      # 封面 + 元信息 + 歌词 + 视频页切换
    │   ├── SettingsPage.{h,cpp}     # 主题 + 睡眠定时 + 清空库 + 统计
    │   ├── PlayerBar.{h,cpp}        # 三段式底部控制条 + 自绘进度条 + 倍速/喜欢/队列开关
    │   ├── QueuePanel.{h,cpp}       # 播放队列面板（QDockWidget）
    │   ├── LyricsWidget.{h,cpp}     # QPainter 绘歌词 + QPropertyAnimation 滚动
    │   └── components/
    │       ├── ProgressSlider.{h,cpp}  # 自绘进度条：渐变 fill + hover 长高 + 光环 + 时间气泡 + ARIA 键盘
    │       ├── CoverLabel.{h,cpp}      # 封面 widget：id-hash 渐变占位 + 圆形模式 + clicked 信号
    │       ├── MediaListModel.{h,cpp}  # QAbstractListModel + 9 roles
    │       ├── MediaListDelegate.{h,cpp} # 自绘：封面占位 + 两行文字 + 时长 + 正在播放态
    │       └── ToastHost.{h,cpp}       # 全局 Toast（顶部中央毛玻璃风）
    ├── platform/
    │   ├── SystemMediaAdapter.{h,cpp}  # 抽象接口 + create() 工厂（setFactory 由 main.cpp 按平台注入）
    │   ├── macos/MacNowPlayingAdapter.{h,mm}  # MPNowPlayingInfoCenter + MPRemoteCommandCenter
    │   ├── linux/MprisAdapter.{h,cpp} + MprisAdaptors.h  # MPRIS D-Bus（QtDBus）
    │   ├── windows/SmtcAdapter.{h,cpp}  # SMTC（C++/WinRT，仅 MSVC；mingw 回退 Stub）
    │   └── stub/StubAdapter.{h,cpp}    # 空实现（无平台实现时的回退）
└── tests/                    # QtTest：QueueLogic / LyricsParser / MediaRepository / PlayerService
```

日志：Qt 的 `qDebug/qWarning/qCritical` 经 `qInstallMessageHandler` 转发到 `yc_log`，写到数据目录下 `logs/miniplayer.log`（2MB 滚动、保留 5 份、异步落盘），控制台同时输出。

## 快捷键

| 键 | 功能 |
|----|------|
| Space | 播放 / 暂停 |
| ← / → | 后退 / 前进 5 秒 |
| ↑ / ↓ | 音量 ±5% |
| M | 静音切换 |
| N / P | 下一首 / 上一首 |
| F | 视频全屏切换（视频区双击同样生效） |
| Ctrl/⌘ + F | 跳到媒体库并聚焦搜索框 |
| Tab + ←→ | 聚焦进度条后微调 5% |

## 质量保证

v0.1 代码落定后做了一次完整**静态核查**（见文档 §01 "工程纪实"卡片），修复了：

- 🔴 `LibraryPage.h` 槽签名用 `mp::MediaItem` 却未 include（AUTOMOC 会直接炸）
- 🟡 `qRegisterMetaType<QVector<mp::MediaItem>>` 补齐（跨线程 payload 容器）
- 🟡 `ThemeManager.cpp` Qt 6.4 回退分支补 `#include <QColor> <QPalette>`
- 🟡 CMake `if(LINUX)` → `if(CMAKE_SYSTEM_NAME STREQUAL "Linux")`（兼容 3.21-3.24）
- 🟡 `PlayerBar` 手型光标 UX 一致性
- 🟡 `SettingsPage::m_uiTick` 死代码清理
- 🟢 `ProgressSlider` unused `QFontMetrics` → 用它决定气泡宽
- 🟢 `LyricsParser` 支持 `[offset:+200]` 加号前缀
- 🟢 `MediaRepository::removeById` 冗余三目简化

本机 `cmake -S . -B build` configure 全程无错，走到 `find_package(Qt6)` 后因未装 Qt 退出（预期行为）。

## 关键设计（对照文档）

### 1. 为什么用 Qt Widgets 而不是 QML？
- Widgets 是 **"桌面级"** 设计语言：原生菜单、键盘导航、无障碍、焦点管理都免费
- 代码量更少、启动更快、调试更直观（没有 JS 引擎）
- QSS 已经够现代化（我们做出了与 Web 端一致的紫粉渐变 + 深浅主题）
- 文档 §01 的架构契约（MediaItem / PlayerService / seek 标志位）在 Widgets 下落地干净

### 2. QMediaPlayer vs ExoPlayer / AVPlayer / `<audio>`
三端信号对照见文档 §01 的"API 映射表"。本工程只用 Qt 6 的新 API：
- `QMediaPlayer::mediaStatusChanged`（替代 Qt 5 的 `stateChanged`）
- `QMediaPlayer::playbackStateChanged`（替代旧 `state()`）
- `QMediaPlayer::errorOccurred`（替代旧 `error()` 信号重载）
- 单独的 `QAudioOutput`（Qt 6 把音量/静音从 player 剥离出去了）

### 3. 后台扫描：QThread + moveToThread
不要继承 QThread（新手陷阱）；而是：
```cpp
auto* worker = new MediaScanner();     // 没 parent
worker->moveToThread(thread);
QMetaObject::invokeMethod(worker, "scanDirectories", Qt::QueuedConnection, Q_ARG(...));
```
这样 `scanner` 的所有槽都在 `thread` 跑，`emit batchFound(...)` 跨线程 autoConnection 自动 QueuedConnection 回到主线程 UI。

### 4. SQL 注入防线
`MediaRepository` 的**所有**查询都用 `QSqlQuery::prepare(":name")` + `bindValue()`，杜绝字符串拼接。见 `search()` 的 LIKE 用法：`q.bindValue(":kw", "%%%1%%".arg(kw.trimmed()))`。

## 平台特化：系统媒体控制（§09）

`main.cpp` 按 CMake 给出的 `MINIPLAYER_MEDIA_ADAPTER` 注入工厂，`SystemMediaAdapter::create()` 取不到实现时回退 `StubAdapter`。

| 平台 | 实现 | 验证状态 |
|------|------|----------|
| macOS | `MPNowPlayingInfoCenter` 发布标题/艺人/专辑/时长/进度/封面；`MPRemoteCommandCenter` 接收播放/暂停/切换/上一首/下一首/拖动进度 | 本机 `-Werror` 编译通过，离屏冒烟启动不崩溃；控制中心实际显示与媒体键响应需在桌面环境人工确认 |
| Linux | MPRIS：`org.mpris.MediaPlayer2.MiniPlayer`，根接口 + Player 接口（属性变更广播 `PropertiesChanged`） | 仅用 Qt6DBus 做了编译与 moc 检查，**未在 Linux 桌面运行** |
| Windows | SMTC（C++/WinRT，`ISystemMediaTransportControlsInterop::GetForWindow` 绑定主窗口 HWND） | 仅 MSVC 构建；**未在 Windows 编译或运行**，mingw 自动回退 Stub |

## 常见问题

**Q：构建报错 `Could not find a package configuration file provided by "Qt6"`？**
A：没传 `-DCMAKE_PREFIX_PATH=<Qt 安装目录>`。或者 Linux 下 `sudo apt install qt6-base-dev qt6-multimedia-dev qt6-tools-dev`。

**Q：MP3/AAC 无法播放？**
A：Qt Multimedia 在 Linux 依赖 GStreamer plugins（`gstreamer1.0-plugins-good/bad/ugly/libav`）；Windows/macOS 由系统解码器承载。

**Q：扫描大目录很慢？**
A：scanner 在后台线程用 `yc_media_read_info` 读每个文件的标签、时长与封面（封面写缓存目录），所以列表直接就有标题/艺人/时长/封面。10 万级目录建议先导入子目录；引擎的 `QMediaMetaData` 只在播放时作为时长回填的补充。

**Q：曲目播不了（文件被删、格式不支持、解码失败）？**
A：界面弹错误 Toast，队列多于 1 首时自动跳到下一首；整队都失败时给出"已停止"提示，不会无限跳歌。

**Q：Mac 窗口关闭 app 还在后台？**
A：QApplication 默认 Mac 下 `quitOnLastWindowClosed = true`，关掉窗口即退出。如需 Dock 常驻改为 `false` 并处理 `aboutToQuit`。

## License

MIT · 仅供配套学习使用。

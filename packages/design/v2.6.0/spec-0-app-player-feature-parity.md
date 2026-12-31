# app_palyer 四端基础播放可靠性补齐（含 Android 后台播放）

> **Story ID**: `0`（无对应需求单号，占位；来源于技术方案 `design-0-ycbookblog-platform-upgrade.md`）
> **Status**: draft
> **Author**: AI（codebuddy，基于设计文档、代码侦察与用户澄清整理，待人 review）
> **Created**: 2026-12-30
> **Updated**: 2026-12-31
> **Sibling Specs**（共享 Story ID `0`，均位于本目录）：`spec-0-app-player-shared-contract.md`（本 spec 依赖的前置 spec）、`spec-0-app-player-electron-packaging.md` / `spec-0-app-player-qt-packaging.md`（可并行），其余见 `design-0-ycbookblog-platform-upgrade.md`「建议的 spec 拆分」表
> **Branch**: `feature/0-app-player-feature-parity`

> 📁 本 spec 存放于 `src/YCBookBlog/packages/design/v2.6.0/`（项目特殊路径约定，详见 `design-0-ycbookblog-platform-upgrade.md` 文件头说明）。
> 🔗 **关联技术方案**：`design-0-ycbookblog-platform-upgrade.md`「建议的 spec 拆分」第 8 项。

## 用户澄清（已确认，约束本 spec 范围）

与用户确认的范围为：**"确保基础音视频播放能正常工作，架构更清晰合理"**（用户原话），并进一步确认 Android 端缺失的后台播放服务 + MediaSession **属于必备项**（用户选择"算必备项（推荐）"），而非可选的锦上添花项。据此，本 spec **不**追求四端功能矩阵的全面拉齐（如 EQ、睡眠定时器等高级功能差异不在本轮范围），聚焦于"基础播放可靠性"与"Android 后台播放这一必备缺口"两个方向。

## 背景

为给本 spec 提供真实依据，对四端（`mini-player-web`/`mini-player-electron`/`mini-player-qt`/`mini-player-android`，均位于 `packages/app_palyer/`）播放核心逻辑做了一次聚焦代码侦察，核实证据如下（均为代码事实，非推测）。

### Android 端：后台播放缺失已证实，且有具体风险点

- `AndroidManifest.xml:29-40` 存在一段**被注释掉**的 `TODO v0.2（§06 后台播放）：PlaybackService` 声明；整个 Manifest 当前只注册了 `MainActivity`，没有 `<service>`，没有 `FOREGROUND_SERVICE`/`FOREGROUND_SERVICE_MEDIA_PLAYBACK` 权限。
- `app/build.gradle.kts:47-49` 只依赖 `androidx.media3:media3-exoplayer:1.5.0` 与 `media3-ui:1.5.0`，**没有** `media3-session`（`MediaSessionService`/`MediaSession` 所在包）。
- 播放器当前挂在 `MainViewModel`（`ui/MainViewModel.java:60-68` 惰性创建 `PlayerManager`，`onCleared()` 才释放），而非独立 `Service`；`PlayerManager.java:22-25` 源码注释自认"v0.1 挂在 ViewModel … v0.2 将整体迁入 PlaybackService"。
- `MainActivity.onStop()`（`MainActivity.java:197-205`）只做播放进度快照，不暂停/释放播放器；但同一处注释也自认"v0.1 限制：划掉进程播放即停"——即没有前台服务保护时，系统随时可能回收进程，这不是可靠的后台播放能力。
- `PlayerManager.java:50` 创建 `ExoPlayer` 时未配置 `AudioAttributes`/音频焦点处理（`setHandleAudioFocus`/`setWakeMode` 全仓零命中），来电或其他应用播放时不会自动暂停/降低音量。
- **潜在崩溃风险**：`PlayerManager.java:185-188` 的 200ms 定时上报逻辑中，`current()` 可能返回 `null`（队列为空或下标越界时，见 `:206-209`），但调用处没有判空保护，一旦队列被清空而播放器仍在 tick，会在主线程抛出空指针异常崩溃。
- `setQueue()`（`PlayerManager.java:59-76`）传入空列表时直接 `return`，不停止当前播放、不清空 `queueIndex`，与上述空指针风险联动。

### 四端"基础播放可靠性"一致性缺口（已证实，均非推测）

| 缺口 | Web | Electron | Qt | Android |
|------|------|------|------|------|
| 播放出错后自动跳到下一首 | ❌ 无（`playerService.ts:130-143` 只设错误态，不跳歌） | ✅ 有 | ✅ 有 | ❌ 无 |
| 播放出错时用户可见的错误文案 | ✅ 有 | ✅ 有 | ✅ 有 | ❌ 无（`PlayerState` 无错误字段） |
| 切换音频/视频或加载失败文件时，正确停止/清空上一个媒体元素 | ❌ 无（`playerService.ts:213-268`、`:233-239`，旧元素未 `pause()`/清空 `src`，可能"双播"） | ❌ 无（`PlayerEngine.tsx:69-78`，`!current.exists` 分支未清空旧元素） | ❌ 无（`PlayerService.cpp:243-249`，文件不存在分支未 `stop()`/清空 source） | — |
| 系统级媒体控制（锁屏/通知栏/媒体键） | ✅ 有 | ⚠️ 部分（缺 `setPositionState`，系统进度条不随播放更新） | ✅ 有（MPRIS/NowPlaying/SMTC） | ❌ 完全没有 |
| 异步操作的未处理 Promise rejection | ⚠️ 有（`playerService.ts:123,356,373,395,403`，IndexedDB 持久化失败会产生 unhandledrejection） | ⚠️ 有（`App.tsx:30-49,55`、`PlayerEngine.tsx:150-151`，无全局兜底） | — | — |

此外还发现两处具体行为缺陷：Electron 的"上一首回到开头"（`usePlayer.ts:91-93`，超过 3 秒时只改 store 的 `positionMs` 而未真正调用 `engine.seek(0)`，下一次 `timeupdate` 会把进度覆盖回去，用户点击无实际效果）；Qt 的一次性 seek 连接在曲目快速切换时可能串台（`PlayerService.cpp:257-267`，等待 `LoadedMedia` 的 lambda 未在新曲加载开始时清理旧连接）。

**总体架构结论**：四端分层骨架总体清晰（状态管理/纯函数队列决策/事件转译模式一致），**未发现大规模架构混乱或硬编码 hack**，"架构更清晰合理"的诉求主要体现为上表所列的错误处理路径不统一、资源清理不完整，以及 Android 端播放逻辑内联在 `PlayerManager`（无独立可单测的 `QueueLogic`，其余三端均有）。

## 目标

- **Android 后台播放（必备项）**：新增 `PlaybackService`（`MediaSessionService`），把播放器从 `MainViewModel` 迁移到该 Service 宿主，接入 `MediaSession`（支持锁屏/通知栏控制、媒体键），声明前台服务类型 `mediaPlayback`，配置音频焦点处理（获得焦点才播放、失去焦点暂停/降音量、来电等短暂焦点丢失时 duck）。
- **修复 Android 已证实的崩溃风险**：`PlayerManager`（迁移后为 Service 内部逻辑）的空队列/越界访问路径补齐判空保护；`setQueue()` 传入空列表时正确停止当前播放。
- **统一四端"播放出错"行为**：Web、Android 补齐"出错自动跳下一首"（对齐 Electron/Qt 现有行为）；Android 补齐错误态的用户可见文案（`PlayerState` 新增错误信息字段）。
- **统一四端"切换媒体/加载失败时清理旧播放资源"行为**：Web、Electron、Qt 三端各自修复"旧媒体元素未停止/清空"的同类缺口（见上表），消除"双播"或"错误态下旧音频继续出声"的用户可感知问题。
- **修复 Electron"上一首回到开头"的实际 seek 缺失**，与"Qt 一次性 seek 连接可能串台"的问题。
- **Android 补充独立可单测的队列决策逻辑**（`QueueLogic` 风格，对齐其余三端已有的纯函数抽取模式），作为"架构更清晰合理"诉求的具体落地。

## 非目标

- 不追求四端功能矩阵全面拉齐（EQ、睡眠定时器、字幕高级功能等差异不在本轮范围，这些属于后续可另立 spec 评估的增量功能，而非"基础播放可靠性"）。
- 不处理 `spec-0-app-player-shared-contract.md` 范围内已覆盖的 `MediaItem`/`LoopMode`/`queueLogic`/`lyricsParser` 统一工作（本 spec 依赖该 spec 先完成，避免重复定义队列逻辑契约）。
- 不处理 Web/Electron 的未处理 Promise rejection 问题中与"持久化失败"相关的部分如果判定优先级较低、与本次"播放可靠性"主线关联不强的子项，留作风险项记录，不强制本轮全部修复（具体取舍见「风险与未决问题」，需实施时评估工作量后与用户确认是否压缩范围）。
- 不涉及打包/安装包产出（`spec-0-app-player-electron-packaging.md`/`spec-0-app-player-qt-packaging.md` 范围）。
- 不修改 Android 现有 UI 布局/交互设计，Service 化迁移应尽量保持现有 `MainActivity`/`MainViewModel` 对外暴露的交互行为不变（除新增的后台播放能力本身）。

## 用户故事

- 作为 Android 播放器用户，我希望退出 App 切到后台后音乐还能继续播放，并且能在通知栏/锁屏上看到当前播放信息、暂停/切歌，就像市面上主流音乐 App 一样。
- 作为任意一端的播放器用户，我希望播放列表中遇到一个损坏/缺失的文件时，播放器能自动跳到下一首并告诉我哪首出了问题，而不是卡住或静默失败。
- 作为 Electron 播放器用户，我希望点击"上一首"在播放超过 3 秒时真的能跳回当前歌曲开头，而不是看起来没反应。
- 作为维护 Android 播放逻辑的开发者，我希望队列的"下一首/上一首/删除后重新定位"逻辑是一个独立可单测的纯函数模块，而不是内联在 `PlayerManager` 里难以验证。

## 功能需求

### FR-1：Android PlaybackService + MediaSession

- 新增 `com.ycbook.miniplayer.service.PlaybackService`，继承 `androidx.media3.session.MediaSessionService`（或等效 Media3 Session 架构），引入 `media3-session` 依赖。
- `AndroidManifest.xml` 取消注释并完善 `<service>` 声明：`android:foregroundServiceType="mediaPlayback"`，声明 `FOREGROUND_SERVICE`/`FOREGROUND_SERVICE_MEDIA_PLAYBACK` 权限，媒体按钮 `intent-filter`。
- 播放核心（当前 `PlayerManager` 持有的 `ExoPlayer` 实例）迁移到 `PlaybackService` 内部生命周期管理，`MainActivity`/`MainViewModel` 改为通过绑定 Service（`MediaController`）与播放核心交互，而非直接持有 `ExoPlayer`。
- 配置音频焦点：`ExoPlayer.Builder` 设置 `AudioAttributes`（媒体类型）+ `setHandleAudioFocus(true)`，验证来电/其他媒体 App 播放时能正确暂停/ducking。
- 通知栏/锁屏控制通过 `MediaSession` + Media3 默认通知自动获得（Media3 Session 架构下系统会自动生成媒体通知，若需要自定义通知样式由实施者视情况决定，非本 FR 强制要求）。

### FR-2：Android 崩溃风险修复

- `current()` 返回 `null` 时，定时上报逻辑（原 `PlayerManager.java:185-188`，迁移后为 Service 内对应逻辑）需要判空跳过本次上报，不崩溃。
- `setQueue()` 传入空列表时，需要先停止当前播放、清空 `queueIndex`/当前曲目状态，而非直接 `return` 留下残留播放状态。

### FR-3：Android 独立 QueueLogic 模块

- 新增 `com.ycbook.miniplayer.service.QueueLogic`（或等效命名，对齐 Qt `QueueLogic.cpp`/`QueueLogic.h`、Web/Electron `queueLogic.ts` 的职责定位），把原内联在 `PlayerManager.nextIndex()`（`PlayerManager.java:136-149`）的"下一首/上一首/删除后重新定位"逻辑抽取为独立、无副作用、可单测的静态方法/纯函数类。
- 新增对应单元测试（JUnit，参考 `mini-player-qt/tests/tst_queueLogic.cpp`/Web `queueLogic.test.ts` 的测试场景覆盖范围：顺序/单曲/随机模式、删除当前播放项、删除后队列为空等边界）。

### FR-4：Web/Android 补齐"出错自动跳下一首"

- Web 端 `playerService.ts` 的 `error` 事件处理（原 `:130-143`）增加自动跳下一首逻辑（参考 Electron `PlayerEngine.tsx:155-159`/Qt `PlayerService.cpp:457-478` 的"整队列都失败则停止跳歌"保护机制，避免死循环）。
- Android 端（迁移后的 Service 内播放错误处理）同样补齐自动跳下一首 + 整队列失败保护。

### FR-5：Android 补齐错误态用户可见文案

- `PlayerState`（或迁移后的等效状态类）新增错误信息字段（参考 Web `errorMessage`/Qt 对应字段的命名风格）。
- `MainActivity`（或迁移后的 UI 观察逻辑）在错误态展示该文案（Toast 或界面内提示，具体交互形式由实施者参考现有 UI 风格决定）。

### FR-6：三端统一"切换媒体/加载失败时清理旧播放资源"

- Web `playerService.ts`：`activeElement()`/`loadIntoElement()` 切换音频↔视频时，对另一类型的元素执行 `pause()` + 清空 `src`；文件失效分支（原 `:233-239`）在 `return` 前补上述清理。
- Electron `PlayerEngine.tsx`：`!current.exists` 分支（原 `:69-78`）补充 `el.removeAttribute('src'); el.load()` 等同于 `!current` 分支已有的清理逻辑。
- Qt `PlayerService.cpp`：文件不存在分支（原 `:243-249`）在 `handlePlaybackError()` 之后补充 `m_player->stop()` / 清空 source。

### FR-7：Electron "上一首回到开头" seek 修复

- `usePlayer.ts` 的 `prev()`（原 `:91-93`）在 `positionMs > 3000` 分支中，除了 `setPosition(0)` 更新 store 状态外，需要同步调用播放引擎的实际 `seek(0)`（参考 Web `playerService.ts:363-365`/Qt `PlayerService.cpp:328` 的真实 seek 实现），确保用户点击后播放进度真正跳回开头。

### FR-8：Qt 一次性 seek 连接清理

- `PlayerService.cpp` 的 `loadIntoEngine`（涉及原 `:257-267` 的一次性 seek 连接逻辑）在开始加载新曲目时，需要先清理/断开任何尚未触发的旧 seek 连接，避免旧连接在新曲 `LoadedMedia` 时意外触发，把进度跳到错误的位置。

## 非功能需求

- **性能**：Android Service 化迁移后，播放核心响应延迟（播放/暂停/切歌）不应相比 ViewModel 方案有可感知劣化。
- **安全**：音频焦点处理需遵循 Android 官方推荐的 `AudioFocusRequest` 用法，避免长期占用焦点或处理不当导致系统资源异常。
- **兼容性**：Android `MainActivity`/`MainViewModel` 改为通过 `MediaController` 与 `PlaybackService` 交互后，现有 UI 交互行为（播放/暂停/进度条/收藏等）对用户表现需保持不变，仅新增后台播放能力；`minSdk=24` 的兼容性需确认 Media3 Session 相关 API 在该版本可用。
- **可维护性**：FR-3 新增的 `QueueLogic` 需要有清晰单测覆盖，作为后续维护 Android 播放逻辑时的回归保护网。

## 数据结构 / API / 接口影响

```
# 新增
mini-player-android/app/src/main/java/com/ycbook/miniplayer/service/PlaybackService.java
mini-player-android/app/src/main/java/com/ycbook/miniplayer/service/QueueLogic.java
mini-player-android/app/src/test/java/com/ycbook/miniplayer/service/QueueLogicTest.java

# 修改
mini-player-android/app/build.gradle.kts（新增 media3-session 依赖）
mini-player-android/app/src/main/AndroidManifest.xml（取消注释并完善 <service> 声明 + 新增前台服务权限）
mini-player-android/app/src/main/java/com/ycbook/miniplayer/service/PlayerManager.java（迁移播放核心逻辑到 PlaybackService，或改造为 Service 内部类/被 Service 持有；修复空指针与空队列风险）
mini-player-android/app/src/main/java/com/ycbook/miniplayer/service/PlayerState.java（新增错误信息字段）
mini-player-android/app/src/main/java/com/ycbook/miniplayer/ui/MainActivity.java（错误态文案展示；改为与 PlaybackService 交互）
mini-player-android/app/src/main/java/com/ycbook/miniplayer/ui/MainViewModel.java（改为通过 MediaController 与 PlaybackService 交互）

mini-player-web/src/service/playerService.ts（出错自动跳歌；切换媒体类型/失效文件时清理旧元素）
mini-player-electron/src/renderer/store/usePlayer.ts（prev() 补充真实 seek(0)）
mini-player-electron/src/renderer/components/PlayerEngine.tsx（!current.exists 分支补充元素清理）
mini-player-qt/src/service/PlayerService.cpp（一次性 seek 连接清理；文件不存在分支补充 stop()/清空 source）
```

## 状态流转 / 业务流程

```
Android 后台播放（新增）：
App 在前台播放 → 用户切到后台/划掉任务
  → PlaybackService 持续运行（前台服务保活）
  → 通知栏/锁屏展示当前播放信息，支持暂停/切歌/媒体键控制
  → 来电或其他 App 请求音频焦点 → PlaybackService 暂停/ducking → 焦点归还后恢复

四端统一错误恢复（修复后）：
播放当前曲目 → 加载失败/文件不存在
  → 停止并清空旧媒体资源（不再"双播"或残留播放）
  → 展示错误文案（各端统一有此反馈，含 Android）
  → 自动跳到队列下一首（各端统一有此行为，含 Web/Android）
  → 若整队列均失败 → 停止自动跳歌，避免死循环
```

## 边界情况

| 场景 | 预期行为 |
|------|----------|
| Android 队列为空时 Service 仍在运行 | 不崩溃，播放器进入空闲态，不触发定时上报逻辑中的空指针访问 |
| Android 来电打断播放 | 音频焦点丢失，播放器暂停（或根据焦点丢失类型 duck 音量），来电结束焦点归还后恢复播放 |
| 四端队列仅剩最后一首且该首播放失败 | 自动跳歌逻辑检测到"整队列已尝试一轮仍失败"后停止，不陷入死循环重复尝试同一首 |
| Electron"上一首"在曲目刚开始播放（< 3 秒）时点击 | 保持现有行为（跳到真正的上一首，而非回到开头），本 FR 只修复 > 3 秒分支的 seek 缺失 |
| Qt 快速连续切歌（上一次 seek 连接尚未触发） | 旧连接被正确清理，不会在新曲加载完成后被错误地 seek 到旧曲目的续播位置 |

## 验收标准

- [ ] Android 播放器在划掉任务/App 切后台后，音乐继续播放，通知栏/锁屏出现媒体控制（播放/暂停/上一首/下一首），媒体键可控制播放。（代码/清单/权限已落地并出包，真机点验待用户）
- [ ] Android 播放器在来电时自动暂停或降低音量，通话结束后恢复播放（或至少验证音频焦点请求/释放的调用链路正确，若设备环境无法模拟真实来电，可用 `AudioManager` 的焦点请求 API 模拟验证）。（`handleAudioFocus=true` 已配置，真机点验待用户）
- [x] Android 队列为空/清空队列场景下不再出现空指针崩溃（`setQueue` 空表 stop+清状态、tick 判空跳过已落地；单测受 Robolectric 缺失限制，以 QueueLogic 空队列 -1 契约用例 + 逻辑评审兜底）
- [x] Android 新增 `QueueLogic` 单测通过，覆盖顺序/单曲/随机/删除当前播放项/删除后队列为空等场景。（16/16 绿）
- [x] Web 播放出错后自动跳下一首，整队列失败后停止跳歌；Android 同样具备此行为。（Web vitest 回归绿；Android 与 Electron reportError 同口径：队列>1 && streak ≤ 队列长 && streak ≤ 50）
- [x] Android 播放出错时界面有用户可见的错误提示。（`PlayerState.errorMessage` + ERROR 态 Toast，hash 去重防轰炸）
- [x] Web/Electron/Qt 三端在切换媒体类型或加载失败文件时，旧媒体元素被正确停止/清空，不再出现"双播"或错误态下旧音频继续播放的现象。（Qt 有 MissingFile_StopsAndClearsEngine 回归用例；Web/Electron 代码落地+回归绿）
- [x] Electron"上一首"按钮在播放超过 3 秒时点击，播放进度真正跳回当前曲目开头（而非仅 UI 显示跳回但实际播放进度未变）。（`engine.seek(0)` 已补，回归绿；真机点验可选）
- [x] Qt 快速连续切歌场景下，不再出现 seek 到错误曲目续播位置的现象。（挂起 seek 连接随新曲装载清理 + RapidSwitch 回归用例绿）

## 测试点

- **正常路径**：Android Service 化后基础播放（播放/暂停/切歌/进度条拖动）行为与改动前一致。
- **正常路径**：Android 后台播放场景（App 切后台、锁屏）下音乐持续播放、通知栏控制有效。
- **边界条件**：Android 空队列、队列清空、来电打断等场景行为符合「边界情况」表预期。
- **边界条件**：四端"整队列文件均损坏"场景下自动跳歌逻辑能正确停止，不死循环。
- **回归**：`spec-0-app-player-shared-contract.md` 迁移后的 `queueLogic`/`lyricsParser` 行为在本 spec 的修复中不应被破坏（两个 spec 若交叉涉及相同文件，需在 plan 阶段确认修改顺序/合并方式）。
- **错误处理**：Web/Android 新增的自动跳歌逻辑在故意构造"全部文件均不存在"的测试队列下验证不会无限循环。

## 风险与未决问题

| 项目 | 描述 | 状态 |
|------|------|------|
| Android Service 化迁移的改动面较大 | `PlayerManager`/`MainViewModel`/`MainActivity` 均涉及改造，需要在 plan 阶段仔细梳理现有调用链，确保 UI 交互行为不因架构调整而回归 | open |
| `minSdk=24` 对 Media3 Session API 的兼容性 | 需要在实施前确认 `media3-session` 1.5.0 版本对 API 24 的实际支持情况（理论上 Media3 库本身对 minSdk 要求通常低于 24，但需要实测确认无运行时问题） | open |
| Web/Electron 的未处理 Promise rejection（持久化失败类）是否纳入本轮 | 代码侦察发现但本 spec 判定优先级低于"播放出错自动跳歌"等主线问题，是否压缩出本轮范围需与用户确认，当前暂定不在本轮强制修复，仅记录 | open |
| 本 spec 与 `spec-0-app-player-shared-contract.md` 存在文件交叉（如 Web `playerService.ts` 消费的 `queueLogic`） | 需要在 plan 阶段确定两个 spec 的实施顺序或合并实施，避免同一批文件被两份 plan 各自独立修改导致冲突 | open |

## 实施备注

- 建议 Android 端的 Service 化迁移参考官方 Media3 `MediaSessionService` 示例代码的标准模式（`onGetSession`/`MediaSession.Callback` 等），而非自行设计全新架构，降低踩坑概率。
- FR-3 的 `QueueLogic` 抽取建议直接参考 Qt 端 `QueueLogic.cpp`/`QueueLogic.h` 的方法签名与测试用例设计思路（Qt 端已有单测覆盖，可作为"同构关系"最直接的对照物）。
- FR-6/FR-7/FR-8 属于三端独立的小范围 bug 修复，建议作为本 spec 内相对独立、可并行推进的子任务，不强制要求与 Android Service 化（FR-1~FR-5）按同一顺序实施。

## 修订记录

> 实施过程中如有偏离需要回流到 spec，在此处追加记录。
> 详细流程见 `rules/10-spec-workflow.md` 阶段三补「偏离与回流」。

| 日期 | 修订点 | 关联 tasks 偏离记录 | 修订人 |
|------|--------|---------------------|--------|
| 2026-12-30 | 初始版本：基于 `design-0-ycbookblog-platform-upgrade.md`「建议的 spec 拆分」第 8 项、用户澄清（范围="确保基础播放正常+架构清晰"，Android 后台播放为必备项）与四端代码侦察（Android 后台播放缺失证据、四端错误处理一致性缺口、Electron/Qt 具体 bug）整理成稿 | — | AI |
| 2026-12-30 | plan 阶段侦察回流（关联 `plan-0-app-player-feature-parity.md`）：①新发现 Android `REPEAT_ONE` 语义分叉——`nextIndex()` 手动切歌也停在当前（L138 无 auto 判断），三端均为"仅自动 advance 时停留"，plan 按 D2 统一为三端口径（轻微行为变化，需评审知悉）；②Android 迁移取向补充：倾向 ExoPlayer 由 MediaSession 托管、PlayerManager 收缩为适配层（实施按实际耦合度定）；③架构澄清：Electron 无 utilityProcess（FR-7 上下文不受影响） | — | AI |
| 2026-12-31 | 实施回流（关联 tasks 偏离记录）：①FR-1 落地为 plan 首选取向——ExoPlayer 播放列表托管（`setMediaItems`+`seekTo(index)`），PlayerManager 收缩为队列/状态适配层；通知栏 next/prev 用 `ForwardingPlayer` 接管（恒可用 + 转 QueueLogic 决策），解决原生按钮在队首/队尾不可见问题；UI 接线用同进程 Binder + LiveData 替代 MediaController 字面要求（单进程应用，镜像无收益），FR-1 的"绑定 Service 交互"实质满足、字面偏离待评审。②REPEAT_ONE 之外的第二处语义修复：Android `previous()` 在 SHUFFLE 下原为随机跳，按契约 `pickPrevIndex` 统一为顺序回退。③断点上报 reporter 改由 PlaybackService 自持 MediaRepository 注入（v0.1 由 ViewModel 注入，onCleared shutdown 后后台上报会撞 RejectedExecutionException，属迁移中发现并修复的 v0.1 缺陷）。④Web 错误自动跳歌对 `MEDIA_ERR_ABORTED(1)` 不跳（加载中断属切换/清理副作用）。⑤环境修复：`settings.gradle.kts` 的 `groupByRegex{}` 为非法 DSL（该工程从未成功编译过）修正为 `includeGroupByRegex(...)`；补 gradle wrapper(8.9)。⑥自动化验证基线：Android 单测 16/16 + assembleDebug 出包、Web 31/31、Electron typecheck+35/35、Qt ctest 22 用例（含 3 个新回归）、shared-contract 18/18；后台播放/通知栏/锁屏/焦点为真机点验项（本机无可 Android 设备与模拟器）。Qt D3（失败计数 off-by-one）维持待确认未动。 | tasks-0-app-player-feature-parity 偏离记录 2026-12-31 各行 | AI |

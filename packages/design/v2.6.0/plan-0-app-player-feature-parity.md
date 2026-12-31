# Plan — app_palyer 四端基础播放可靠性补齐（含 Android 后台播放）

> **Story ID**: `0`（占位；关联 spec：`spec-0-app-player-feature-parity.md`，Status: draft）
> **Plan Status**: draft（依赖 `plan-0-app-player-shared-contract.md` 先行）
> **Author**: AI（codebuddy，基于 spec 与 2026-12-30 四端播放核心定向代码侦察整理）
> **Created**: 2026-12-30
> **涉及仓库**: `src/YCBookBlog`（包 `packages/app_palyer/`：android/web/electron/qt 四端）
> **Branch**: `feature/0-app-player-feature-parity`
> 📁 本 plan 存放于 `src/YCBookBlog/packages/design/v2.6.0/`（项目特殊路径约定，`plan-` 前缀）。

## 设计概述

Android Service 化迁移是主体工程（必备项），Web/Electron/Qt 三端是各自独立的小修复包。实施顺序：先锁 Android 方案（Phase A 的两个前置确认），A/B/C/D 四个阶段可并行推进（不同端零文件交叉），最后统一回归。范围口径 = 用户已拍板的"基础播放可靠 + 架构清晰"，不含 EQ/睡眠定时等功能拉齐。

### 侦察核实的关键事实（修复点全部锁定到行号）

**Android（`mini-player-android/`，纯 Java + Media3 ExoPlayer 1.5.0 + minSdk 24）**
- 后台播放缺失实锤：`AndroidManifest.xml:29-40` 注释态 `TODO v0.2 PlaybackService`；无 `<service>`、无 FOREGROUND_SERVICE 权限；`build.gradle.kts:47-49` 无 `media3-session`；播放器挂在 `MainViewModel.java:60-68`（`onCleared()` L99-104 才释放）；`MainActivity.java:204-205` 自认"划掉进程播放即停"。
- 崩溃风险：`PlayerManager.java:185-188` 定时 tick 中 `reporter.accept(current().id, ...)` 而 `current()`（L206-209）可返回 null。
- `setQueue()` 空列表直接 return（L59-76），旧曲继续播、queueIndex 失效。
- `ExoPlayer.Builder`（L50）未设 AudioAttributes/handleAudioFocus（grep 零命中）。
- 队列决策内联：`nextIndex(dir)` L136-149（注意：REPEAT_ONE 手动切歌也停在当前，L138 无 auto 判断——与三端语义不同，抽取时一并修正）；`onPlayerError` 仅置 ERROR 态无文案无跳歌（L169-172）。

**Web（`mini-player-web/src/service/playerService.ts`，455 行）**
- B1/B2：`activeElement()`/`loadIntoElement()`（L213-268）切换 audio↔video 与文件失效分支（L233-239）均不停旧元素（grep `pause()` 仅 L291 一处）→ "双播"。
- B3：`error` 事件（L130-143）不自动跳歌（四端唯一）。
- （B4/B5 未处理 rejection 本轮不做，见 spec 风险项。）

**Electron（`mini-player-electron/`）**
- C1：`usePlayer.ts:91-93` `prev()` >3s 分支只 `setPosition(0)` 未调 `engine.seek(0)`，被下一次 timeupdate 覆盖。
- C2：`PlayerEngine.tsx:69-78` `!current.exists` 分支未清空旧元素（对比 `!current` 分支有 `removeAttribute('src')+load()`）。

**Qt（`mini-player-qt/src/service/PlayerService.cpp`，515 行）**
- D1：一次性 seek 连接（L257-267）未在新曲加载时清理，快速切歌可能把进度跳到旧曲续播位。
- D3：文件不存在分支（L243-249）`handlePlaybackError()` 后直接 return，未 `stop()`/清 source。
- （D2 失败计数重复/差一问题为低危，本轮顺手修复可选项，登记待确认。）

## 改动范围

```
# Android（Phase A）
mini-player-android/app/build.gradle.kts                          # + androidx.media3:media3-session:1.5.0
mini-player-android/app/src/main/AndroidManifest.xml              # <service> + FOREGROUND_SERVICE(_MEDIA_PLAYBACK) 权限
mini-player-android/.../service/PlaybackService.java              # 新增（MediaSessionService）
mini-player-android/.../service/QueueLogic.java                   # 新增（纯函数抽取）
mini-player-android/.../service/PlayerManager.java                # 改造迁入 Service；崩溃修复；AudioFocus；错误跳歌
mini-player-android/.../service/PlayerState.java                  # + errorMessage 字段
mini-player-android/.../ui/{MainViewModel,MainActivity}.java      # 改 MediaController 接线；错误文案展示
mini-player-android/app/src/test/.../QueueLogicTest.java          # 新增 JUnit

# Web（Phase B）
mini-player-web/src/service/playerService.ts                      # error 自动跳歌；切换媒体/失效清旧元素

# Electron（Phase C）
mini-player-electron/src/renderer/store/usePlayer.ts              # prev() 真实 seek(0)
mini-player-electron/src/renderer/components/PlayerEngine.tsx     # !current.exists 清空旧元素

# Qt（Phase D）
mini-player-qt/src/service/PlayerService.cpp                      # seek 连接清理；文件不存在 stop()/清 source
mini-player-qt/tests/tst_playerService.cpp                        # 对应回归用例
```

## 实施步骤

### Phase A：Android Service 化 + 必备项（2.5-3 天，主体）

A0. 前置确认（半天）：
- `media3-session 1.5.0` 对 minSdk 24 的支持确认（Media3 官方 minSdk 21+，实测为准）；
- 目标设备/模拟器可用性（通知栏控制需真机或 API 33+ 模拟器验证）。

A1. 队列决策抽取（先行，降低后续迁移风险）：
- 新增 `QueueLogic.java`：`pickNextIndex(size, current, mode, autoAdvance)`/`pickPrevIndex`/`pickAfterRemove(sizeBefore, removedIndex, current)`（3 参，对齐 Electron/Qt 契约与 shared-contract 决策）；**修正 REPEAT_ONE 手动切歌应前进的语义差异**（L138 现状）；
- `PlayerManager.nextIndex()` 改调 QueueLogic；JUnit 单测覆盖顺序/单曲/随机/删除当前/空队列（参照 `tst_queueLogic.cpp` 场景）。

A2. 崩溃与空队列修复：
- tick 回调（L185-188）对 `current() == null` 判空跳过；`setQueue()` 空列表时 stop + 清 queueIndex/当前曲（L59-76）。

A3. PlaybackService 迁移：
- 引入 `media3-session`；`PlaybackService extends MediaSessionService`，`onGetSession()` 返回 `MediaSession(player, ...)`；
- `PlayerManager` 改造为 Service 内部持有（或直接复用 ExoPlayer 实例挂到 MediaSession——按 Media3 官方模式，倾向后者简化：**ExoPlayer 直接由 MediaSession 托管，PlayerManager 收缩为"队列/状态适配层"**，实施时按代码实际耦合度定）；
- Manifest：取消注释并完善 `<service android:foregroundServiceType="mediaPlayback">` + 权限 + MEDIA_BUTTON intent-filter；
- `MainViewModel`/`MainActivity` 改 `MediaController`（`MediaController.Builder(context, sessionToken).build()`）接线；`onStop` 快照逻辑保留；
- AudioFocus：`ExoPlayer.Builder.setAudioAttributes(AudioAttributes(mediaUsage=MEDIA, contentType=MUSIC/VIDEO), handleAudioFocus=true)`；
- 通知栏：Media3 默认媒体通知（`MediaSessionService` 自动提供），自定义样式非必须。

A4. 错误体验对齐：
- `onPlayerError` → `PlayerState.errorMessage`（错误码映射文案）+ 自动跳下一首 + 整队失败保护（参考 Electron `usePlayer.ts:139-145` 的 MAX_ERROR_STREAK 模式）；UI 侧 `MainActivity.observeState()` 展示文案（Toast 或内嵌提示）。

A5. 真机验证：后台播放、划掉任务续播、通知栏/锁屏控制、媒体键、来电暂停恢复（用 `AudioManager` 焦点请求模拟）。

### Phase B：Web 修复（半天）
B1. `loadIntoElement()`/`activeElement()` 切换类型时对另一元素 `pause()` + `removeAttribute('src')`；失效分支（L233-239）return 前同清理。
B2. error 事件（L130-143）加自动跳歌 + 整队失败保护（对齐 Electron 行为）。
B3. `vitest run` 回归 + 手测双播消除。

### Phase C：Electron 修复（半天）
C1. `usePlayer.ts:91-93`：`positionMs > 3000` 分支补 `engine.seek(0)`（engine 桥已有 seek 能力）。
C2. `PlayerEngine.tsx:69-78`：`!current.exists` 分支补与 `!current` 分支一致的 `removeAttribute('src') + el.load()`。
C3. `vitest run` 回归。

### Phase D：Qt 修复（半天-1 天）
D1. `loadIntoEngine` 开头断开/清理未触发的一次性 seek 连接（L257-267 的 `QMetaObject::Connection` 成员化管理或改用单发定时器方案）。
D2. 文件不存在分支（L243-249）补 `m_player->stop()` + `setSource(QUrl())`。
D3.（可选）D2 失败计数重复/差一（L435-471）顺手修复。
D4. `tst_playerService.cpp` 补回归用例 + `ctest` 全绿。

### Phase E：统一回归（半天）
- 三端自动化测试全绿 + Android 冒烟；对照 spec 验收标准逐条勾选；确认 shared-contract 产出的 queueLogic 契约未被破坏。

## 依赖关系

- **前置**：`plan-0-app-player-shared-contract.md`（LoopMode 新枚举、QueueLogic 3 参契约、`usePlayer.ts`/`playerService.ts` 均会被其先行改动——本 plan 在新契约基线上做行为修复）。
- 四个 Phase 相互独立（不同端零文件交叉），可并行；A1（QueueLogic）应在 A3（Service 迁移）之前。

## 风险与应对

| 风险 | 应对 |
|---|---|
| Service 化迁移回归面大（UI 交互行为变化） | A1→A2→A3 渐进式（每步可独立验证）；迁移前后各跑一轮基础操作冒烟清单 |
| media3-session 对 minSdk 24 的实际兼容 | A0 实测；不兼容则评估 `compat` 变体或提升 minSdk（后者需用户拍板） |
| ExoPlayer 由 MediaSession 托管后 PlayerManager 职责边界模糊 | 实施时按实际耦合度决定"收缩适配层"或"整体迁入"，偏离即回流 spec 修订记录 |
| Android 无现成单测基建 | QueueLogic 为纯 Java 无 Android 依赖，标准 `src/test` JUnit 即可（无需 Robolectric） |
| Web 自动跳歌与现有 error toast 交互（连续坏文件连续 toast） | 参照 Electron 的"整队失败即停"防抖；toast 内容含曲目名即可接受 |
| Qt seek 连接清理方案改动核心播放路径 | 用 `tst_playerService.cpp` 现有桩件补"快速连切"用例先行验证 |

## 关键技术决策

- **D1**：Android 采用 Media3 `MediaSessionService` 官方架构（spec 实施备注），不自造 Service+通知方案。
- **D2**：QueueLogic 抽取对齐 Electron/Qt 的 5 函数契约（shared-contract 已定 3 参 `pickAfterRemove`），并修正 Android REPEAT_ONE 手动切歌的语义分叉（回流 spec 修订记录）。
- **D3**：错误自动跳歌的"整队失败保护"统一采用 Electron 现有 MAX_ERROR_STREAK 计数模式（Web/Android 复刻），不引入新的机制。
- **D4**：Web/Electron/Qt 三端修复均为小改，各自独立 commit，便于按端回滚。

## 待确认项

- [x] media3-session minSdk 24 兼容（A0）：`testDebugUnitTest`/`assembleDebug` manifest merger 实测通过（库 minSdk ≤ 24，Media3 官方下限 API 21）；真机运行时点验另登记（本机无可 Android 设备与模拟器，A5 待用户）。
- [ ] Qt D3（失败计数修复）是否纳入本轮（低危可选项）——维持待用户拍板。
- [x] Web/Electron 未处理 Promise rejection（B4/B5/C4）维持本轮不做（spec 风险项已登记），用户未指示纳入。
- [x] spec 回流：Android `REPEAT_ONE` 手动切歌语义分叉已按 D2 统一并回流 spec 修订记录；实施中另发现第二处分叉（SHUFFLE 下 `previous()` 随机跳 → 按契约统一为顺序回退）一并回流，需评审知悉。

## 预估复杂度

偏高（本批之最）。约 4.5-5.5 个工作日：Android 3-3.5 天（迁移为主）+ 三端小修各 0.5-1 天；风险集中度也在 Android（架构迁移 + 真机依赖）。

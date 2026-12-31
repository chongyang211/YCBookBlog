# Tasks — app_palyer 四端基础播放可靠性补齐（含 Android 后台播放）

> **Story ID**: `0`（占位）
> **关联**：`spec-0-app-player-feature-parity.md` + `plan-0-app-player-feature-parity.md`
> **Branch**：沿用 `feature/v2.0.2`（用户拍板不单开分支）
> **Created**: 2026-12-31

## 进度概览

| Phase | 内容 | 状态 |
|---|---|---|
| A | Android Service 化 + 必备项（主体） | 进行中 |
| B | Web 修复（双播消除 + 出错自动跳歌） | 未开始 |
| C | Electron 修复（prev seek + 元素清理） | 未开始 |
| D | Qt 修复（seek 连接清理 + 失败分支 stop） | 未开始 |
| E | 统一回归 + 文档回流 | 未开始 |

## 任务清单

### Phase A：Android Service 化 + 必备项
- [ ] A0.1 确认 `media3-session:1.5.0` 对 minSdk 24 兼容（依赖元数据 + 编译实测）
- [x] A0.2 设备/模拟器可用性确认（真机 `A4O400NPG11000973QZLTEZ` 在线）
- [ ] A1.1 新增 `QueueLogic.java`：`pickNextIndex(size, current, mode, autoAdvance)` / `pickPrevIndex` / `pickAfterRemove(3 参)`，修正 REPEAT_ONE 手动切歌语义分叉（对齐三端口径：仅 autoAdvance 停留）
- [ ] A1.2 新增 `QueueLogicTest.java`（JUnit：顺序/单曲/随机/删除当前/空队列），`PlayerManager.nextIndex()` 改调 QueueLogic
- [ ] A2.1 tick 回调（L185-188）对 `current() == null` 判空跳过
- [ ] A2.2 `setQueue()` 空列表时 stop + 清 queueIndex/当前曲
- [ ] A3.1 `build.gradle.kts` + `media3-session:1.5.0`
- [ ] A3.2 新增 `PlaybackService.java`（extends MediaSessionService，onGetSession 包 ExoPlayer）
- [ ] A3.3 Manifest：取消注释 `<service android:foregroundServiceType="mediaPlayback">` + FOREGROUND_SERVICE(_MEDIA_PLAYBACK) 权限 + MEDIA_BUTTON intent-filter
- [ ] A3.4 `MainViewModel`/`MainActivity` 改 `MediaController` 接线；onStop 快照保留
- [ ] A3.5 `ExoPlayer.Builder` 设 `AudioAttributes` + `handleAudioFocus=true`（+ setWakeMode）
- [ ] A4.1 `onPlayerError` → `PlayerState.errorMessage` + 自动跳下一首 + 整队失败保护（MAX_ERROR_STREAK 模式）
- [ ] A4.2 UI 错误文案展示（MainActivity observeState）
- [ ] A5 真机验证：后台播放 / 划掉任务续播 / 通知栏与锁屏控制 / 媒体键 / 焦点打断（需用户配合点验）
- [ ] A6 `./gradlew assembleDebug` + `testDebugUnitTest` 编译与单测全绿

### Phase B：Web 修复
- [ ] B1 `loadIntoElement()`/`activeElement()` 切换类型时对另一元素 `pause()` + `removeAttribute('src')`；失效分支（L233-239）同清理
- [ ] B2 error 事件（L130-143）自动跳歌 + 整队失败保护
- [ ] B3 `pnpm test` 回归全绿

### Phase C：Electron 修复
- [ ] C1 `usePlayer.ts` prev() `positionMs > 3000` 分支补 `engine.seek(0)`
- [ ] C2 `PlayerEngine.tsx` `!current.exists` 分支补 `removeAttribute('src') + load()`
- [ ] C3 `pnpm typecheck && pnpm test` 回归全绿

### Phase D：Qt 修复
- [ ] D1 `loadIntoEngine` 开头清理未触发的一次性 seek 连接
- [ ] D2 文件不存在分支补 `m_player->stop()` + `setSource(QUrl())`
- [ ] D3 （待用户确认）失败计数重复/差一顺手修复
- [ ] D4 `tst_playerService.cpp` 回归用例 + `ctest` 全绿

### Phase E：统一回归
- [ ] E1 三端自动化测试全绿（web/electron/qt）+ Android 编译单测全绿
- [ ] E2 确认 shared-contract `queueLogic` 契约未被破坏
- [ ] E3 spec 验收逐条勾选 + 修订记录回流 + tasks/plan 状态同步

## 偏离记录

| 日期 | 状态 | 描述 | 决策 |
|---|---|---|---|
| 2026-12-31 | accepted-as-is | 不新建 `feature/0-app-player-feature-parity` 分支，沿用 `feature/v2.0.2` | 用户拍板（既有惯例） |

## 阻塞记录

（无）

## 完成定义（DoD）

- Android：QueueLogic 单测全绿 + Service 化编译通过 + 真机后台播放/通知栏/锁屏点验（用户配合）；崩溃与空队列修复有单测或复现验证。
- Web/Electron/Qt：各自修复落地 + 自动化测试全绿；shared-contract 契约不破坏。
- spec 验收标准逐条勾选/标注待点验；偏离回流 spec 修订记录；变更摘要输出。

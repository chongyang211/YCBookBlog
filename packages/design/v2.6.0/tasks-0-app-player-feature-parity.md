# Tasks — app_palyer 四端基础播放可靠性补齐（含 Android 后台播放）

> **Story ID**: `0`（占位）
> **关联**：`spec-0-app-player-feature-parity.md` + `plan-0-app-player-feature-parity.md`
> **Branch**：沿用 `feature/v2.0.2`（用户拍板不单开分支）
> **Created**: 2026-12-31

## 进度概览

| Phase | 内容 | 状态 |
|---|---|---|
| A | Android Service 化 + 必备项（主体） | 代码完成：单测 16/16 + assembleDebug 过；A5 真机点验待用户 |
| B | Web 修复（双播消除 + 出错自动跳歌） | 完成（31/31 绿） |
| C | Electron 修复（prev seek + 元素清理） | 完成（typecheck + 35/35 绿） |
| D | Qt 修复（seek 连接清理 + 失败分支 stop） | 完成（ctest 22 用例全绿，D3 待用户确认） |
| E | 统一回归 + 文档回流 | 完成（四端全绿；A5 点验与 D3 拍板留用户） |

## 任务清单

### Phase A：Android Service 化 + 必备项
- [x] A0.1 确认 `media3-session:1.5.0` 对 minSdk 24 兼容（manifest merger 实测通过：库 minSdk ≤ 24；Media3 官方下限 API 21）
- [x] A0.2 设备/模拟器可用性确认（本机 adb "真机"实为伪装 Nexus_4 的 Linux 板，无 Android 运行时；无 AVD/系统镜像 → 后台播放点验登记待用户真机）
- [x] A1.1 新增 `QueueLogic.java`：`pickNextIndex(size, current, mode, autoAdvance[, Random])` / `pickPrevIndex` / `pickAfterRemove(3 参)`，逐字对齐 shared-contract 契约
- [x] A1.2 新增 `QueueLogicTest.java`（16 用例：顺序/单曲 auto+manual/随机分布/prev 回退/删除三态/非法输入全绿）
- [x] A2.1 tick 回调对 `current() == null` 判空跳过
- [x] A2.2 `setQueue()` 空列表时 stop + clearMediaItems + 清 queueIndex
- [x] A3.1 `build.gradle.kts` + `media3-session:1.5.0`
- [x] A3.2 新增 `PlaybackService.java`（extends MediaSessionService；ForwardingPlayer 接管 next/prev 可用性并转 QueueLogic 决策；自持 MediaRepository 承担断点上报）
- [x] A3.3 Manifest：`<service android:exported="true" android:foregroundServiceType="mediaPlayback">` + `androidx.media3.session.MediaSessionService` intent-filter + FOREGROUND_SERVICE(_MEDIA_PLAYBACK)/POST_NOTIFICATIONS/WAKE_LOCK 权限
- [x] A3.4 `MainViewModel` 改绑 PlaybackService（同进程 Binder + 挂起操作队列 + 主线程 dispatch + 状态中继反注册）；MainActivity seekBar 透传改走 `viewModel.setUserSeeking`
- [x] A3.5 `ExoPlayer.Builder` 设 `AudioAttributes(USAGE_MEDIA/MUSIC) + handleAudioFocus=true + setWakeMode(LOCAL)`
- [x] A4.1 `onPlayerError` → `PlayerState.errorMessage` + 自动跳歌（口径=Electron：队列>1 && streak ≤ 队列长 && streak ≤ 50）+ 播放成功清零
- [x] A4.2 UI 错误文案：MainActivity ERROR 态 Toast（hash 去重防轰炸）
- [ ] A5 真机验证：后台播放 / 划掉任务续播 / 通知栏与锁屏控制 / 媒体键 / 焦点打断（本机无可 Android 设备/模拟器；apk 已产出待用户真机安装点验）
- [x] A6 `./gradlew testDebugUnitTest`（16/16 绿）+ `assembleDebug`（apk 9.5MB）全过

### Phase B：Web 修复
- [x] B1 `loadIntoElement()`/`activeElement()` 切换类型时对另一元素 `pause()` + `removeAttribute('src')`；失效分支（L233-239）同清理（releaseElement/stopOtherElements/stopAllElements 三助手）
- [x] B2 error 事件（L130-143）自动跳歌 + 整队失败保护（口径=Electron reportError；code 1 中断不跳）
- [x] B3 `pnpm test` 回归全绿（31/31）

### Phase C：Electron 修复
- [x] C1 `usePlayer.ts` prev() `positionMs > 3000` 分支补 `engine.seek(0)`（经 engineBridge，运行时解引用避免循环导入）
- [x] C2 `PlayerEngine.tsx` `!current.exists` 分支补 `removeAttribute('src') + load()`
- [x] C3 `pnpm typecheck && pnpm test` 回归全绿（typecheck 通过 + 35/35）

### Phase D：Qt 修复
- [x] D1 `loadIntoEngine` 开头清理未触发的一次性 seek 连接（m_pendingSeekConn 成员化管理）
- [x] D2 文件不存在分支补 `m_player->stop()` + `setSource(QUrl())`
- [ ] D3 （待用户确认）失败计数重复/差一顺手修复
- [x] D4 `tst_playerService.cpp` 补 3 个回归用例（MissingFile_StopsAndClearsEngine / RapidSwitch_PendingSeekCleanedOnNextLoad / 原 MissingFile_EmitsErrorAndStops 保留）+ `ctest` 全绿（22 用例）

### Phase E：统一回归
- [x] E1 四端自动化全绿：Web 31/31、Electron typecheck+35/35、Qt ctest 22 用例（含 3 新回归）、Android 单测 16/16 + assembleDebug 出包
- [x] E2 确认 shared-contract `queueLogic`/`lyricsParser` 契约未被破坏（18/18 绿；Android QueueLogic 与契约逐字对齐）
- [x] E3 spec 验收勾选（后台播放/焦点两条留真机点验）+ 修订记录回流 + tasks/plan 状态同步

## 偏离记录

| 日期 | 状态 | 描述 | 决策 |
|---|---|---|---|
| 2026-12-31 | accepted-as-is | 不新建 `feature/0-app-player-feature-parity` 分支，沿用 `feature/v2.0.2` | 用户拍板（既有惯例） |
| 2026-12-31 | plan-updated | Android 架构落地取 plan 首选取向：ExoPlayer 播放列表托管（setMediaItems + seekTo(index)），PlayerManager 收缩为"队列/状态适配层"；通知栏 next/prev 按钮可用性用 ForwardingPlayer 接管（恒可用 + 转 QueueLogic 决策），避免原生按钮在队首/队尾消失 | 按 plan A3 既有授权（按耦合度定），回流 spec 修订记录 |
| 2026-12-31 | plan-updated | UI 接线未用 MediaController（FR-1 字面），改为同进程 Binder + LiveData：单进程应用 MediaController 镜像无收益且需重写状态翻译；FR-1"通过绑定 Service 交互"满足 | 偏离 FR-1 字面，回流 spec 修订记录待评审 |
| 2026-12-31 | plan-updated | QueueLogic 三函数全部按契约实现并有 JUnit；因 ExoPlayer 原生托管自动续播，pickNextIndex 实际消费方为"错误跳歌/手动切歌"两路（pickPrevIndex/pickAfterRemove 全量对齐契约备查） | 回流 spec 修订记录 |
| 2026-12-31 | plan-updated | 断点上报 reporter 改由 PlaybackService 自持 MediaRepository 注入（v0.1 由 ViewModel 注入）：ViewModel onCleared 会 shutdown 自己的 io 线程池，后台播放继续上报会撞 RejectedExecutionException | 迁移中发现的 v0.1 缺陷，记录于 spec 修订记录 |
| 2026-12-31 | plan-updated | settings.gradle.kts 的 `groupByRegex { ... }` 为非法 Kotlin DSL（该工程从未成功编译过），修正为 `includeGroupByRegex(...)`；补 gradle wrapper（8.9）与 local.properties（本地文件不入库） | 环境修复，回流 spec 修订记录 |
| 2026-12-31 | pending-decision | Android previous() 在 SHUFFLE 下 v0.1 为"随机跳上一首"，本次按契约统一为"顺序回退"（pickPrevIndex）——plan 只点名了 REPEAT_ONE 分叉，此为第二处语义修复 | 需评审知悉，回流 spec |
| 2026-12-31 | pending-decision | Web 错误自动跳歌对 MEDIA_ERR_ABORTED(code 1) 不跳（加载中断属切换/清理副作用，跳歌会误触发）；Electron/Qt 无此码型 | 实施取舍，登记待确认 |
| 2026-12-31 | pending-decision | Qt D3（失败计数 off-by-one）未动，待用户确认是否纳入 | plan 待确认项遗留 |

## 阻塞记录

| 日期 | 描述 | 状态 |
|---|---|---|
| 2026-12-31 | A5 真机点验（后台播放/划掉任务续播/通知栏锁屏/媒体键/焦点打断）：本机唯一 adb 设备实为伪装 Nexus_4 的 Linux 板（无 Android 运行时），无 AVD/系统镜像 | 待用户真机安装 `app-debug.apk`（9.5MB）点验 |

## 完成定义（DoD）

- Android：QueueLogic 单测全绿 ✅ + Service 化编译出包 ✅ + 真机后台播放/通知栏/锁屏点验（待用户）；崩溃与空队列修复已落地（代码 + 契约级单测）。
- Web/Electron/Qt：各自修复落地 + 自动化测试全绿 ✅；shared-contract 契约不破坏 ✅。
- spec 验收标准逐条勾选/标注待点验 ✅；偏离回流 spec 修订记录 ✅；变更摘要已输出 ✅。

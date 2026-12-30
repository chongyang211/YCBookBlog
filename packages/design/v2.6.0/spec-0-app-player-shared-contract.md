# app_palyer 共享契约包（Web + Electron 队列/歌词/类型统一）

> **Story ID**: `0`（无对应需求单号，占位；来源于技术方案 `design-0-ycbookblog-platform-upgrade.md`）
> **Status**: draft
> **Author**: AI（codebuddy，基于设计文档、代码侦察与用户澄清整理，待人 review）
> **Created**: 2026-12-30
> **Updated**: 2026-12-30
> **Sibling Specs**（共享 Story ID `0`，均位于本目录）：`spec-0-app-player-electron-packaging.md`、`spec-0-app-player-qt-packaging.md`、`spec-0-app-player-feature-parity.md`（均已起草，依赖关系见 `design-0-ycbookblog-platform-upgrade.md`「建议的 spec 拆分」表）
> **Branch**: `feature/0-app-player-shared-contract`

> 📁 本 spec 存放于 `src/YCBookBlog/packages/design/v2.6.0/`（项目特殊路径约定，详见 `design-0-ycbookblog-platform-upgrade.md` 文件头说明）。
> 🔗 **关联技术方案**：`design-0-ycbookblog-platform-upgrade.md`「建议的 spec 拆分」第 5 项 + 决策点 3。

## 背景

`app_palyer` 下四端播放器（`mini-player-web`、`mini-player-electron`、`mini-player-qt`、`mini-player-android`）里，Web 与 Electron 两端各自用 TypeScript 重复实现了队列逻辑（`queueLogic.ts`）、歌词解析（`lyricsParser.ts` / `lyrics.ts`）与媒体项类型（`MediaItem`），且代码侦察证实这些"重复实现"**已经发生了语义漂移、并不等价**：

- **循环模式枚举值不统一**：Web 为 `'order' | 'single' | 'random'`，Electron 为 `'sequence' | 'single' | 'shuffle'`，Qt 为 `enum class LoopMode { Order, Single, Random }`（已与 Web 口径基本同构），Android 用 `PlayMode { SEQUENCE, REPEAT_ONE, SHUFFLE }`。
- **`pickAfterRemove`（删除当前播放项后重新定位下一首）语义不一致**：Web 版只有 2 个参数、不感知 `currentIndex`，返回 `Math.min(removedIndex, lenAfter-1)`；Electron 版有 3 个参数，会按 `removedIndex` 与 `currentIndex` 的关系做分支处理，语义更完整。
- **`lyricsParser` 实现路径完全不同**：Web 端是纯 TS 自实现的 LRC 解析器（`src/service/lyricsParser.ts`，返回 `LyricLine{time,text}` + `LyricsDocument{lines,meta,offset}`）；Electron 端走 `common_abi` 的 C ABI 原生 FFI（`main/native/bindings.ts` → `yc.media.parseLrc` → IPC `lyrics:parse` 异步调用），返回结构也不同（`LrcLine{timeMs,text,translation}`，无 `meta`/`offset`）。
- **`MediaItem` 字段命名四端均不同**：如时长字段 Web 叫 `duration`，Electron/Qt/Android 叫 `durationMs`；文件路径 Web 用 `File`/`fileHandleKey`，Electron/Qt 叫 `path`/`filePath`，Android 叫 `uri`。
- 当前 `app_palyer` 下没有任何 TS workspace/monorepo 共享包机制（无 `workspaces` 配置、无 `shared-contract` 目录），Web 与 Electron 各自独立的 `pnpm-lock.yaml` + `node_modules`，两端的构建工具（Vite / electron-vite）都已经是纯 ESM + `moduleResolution: Bundler`，具备直接消费一个纯 TS 源码共享包的条件。

本 spec 对齐 `design-0-ycbookblog-platform-upgrade.md` 决策点 3（选定方案 A：Web+Electron 建 TS 共享包真正消除重复，Qt/Android 只做文档映射不强制代码复用）与已经过用户确认的三项统一方向：

1. **LoopMode 枚举命名以 Web 口径为准**（`order`/`single`/`random`），因为 Qt 已基本同构，改动集中在 Electron 一端最小。
2. **`pickAfterRemove` 以 Electron 版（3 参数、感知 `currentIndex`）语义为准**，因为该语义更完整。
3. **`lyricsParser` 以 Web 纯 TS 实现为唯一真源**，Electron 改为调用共享包里的 TS 实现，放弃原生 FFI 解析路径；字段合并为并集（含 `translation`/`meta`/`offset`）。

## 目标

- 新建 `packages/app_palyer/shared-contract` TS 共享包，导出统一后的 `MediaItem`/`LoopMode`/`PlaybackState` 类型、`queueLogic`（`pickNextIndex`/`pickPrevIndex`/`pickAfterRemove`/`moved`/`indexOfId`）、`lyricsParser`（`parseLrc`/`findLineIndex`）三类能力。
- Web 与 Electron 两端迁移为消费该共享包，删除/替换各自原有的重复实现文件。
- Electron 端的歌词解析改为调用共享包的纯 TS 实现，不再经过 `common_abi` 原生 FFI 的 `parseLrc` 路径（该 FFI 接口本身保留在 `common_abi`，只是 `app_palyer` 不再消费它做歌词解析）。
- 产出一份 Qt(C++)/Android(Java) 的字段映射文档，说明各自现有类型与共享包统一类型的对应关系，不要求 Qt/Android 改代码。

## 非目标

- 不要求 Qt、Android 迁移为消费该 TS 共享包（跨语言不现实），只产出映射文档。
- 不在本 spec 内做 Electron 的 FFI `parseLrc`/IPC `lyrics:parse` 接口的删除（保留接口以防其他调用方依赖，只是 `app_palyer` 侧不再使用它解析歌词；是否彻底移除该接口留待后续评估，记录为风险项）。
- 不处理四端功能差距补齐（EQ、睡眠定时、后台播放等），那是 `spec-0-app-player-feature-parity.md` 的范围。
- 不涉及打包/安装包产出（`spec-0-app-player-electron-packaging.md`/`spec-0-app-player-qt-packaging.md` 的范围）。

## 用户故事

- 作为 Electron 播放器的维护者，我希望队列切歌逻辑和 Web 端共用同一份实现，以便修一个 bug 不用改两处。
- 作为新加入 app_palyer 的开发者，我希望看一份字段映射文档就知道 Qt 的 `LoopMode::Order` 对应 Web/Electron 共享包里的 `'order'`，以便跨端排查问题时不用来回猜。
- 作为 Electron 播放器用户，我希望切换到共享包的歌词解析后，双语歌词（`translation`）依然能正常显示，不因为改用 TS 实现而丢失现有能力。

## 功能需求

### FR-1：新建共享契约包骨架

- 新建 `packages/app_palyer/shared-contract/`，作为一个独立的 TS 包（`package.json` + `tsconfig.json`），不依赖 Node 运行时特性（纯函数 + 类型，Web/Electron 均可直接编译）。
- Web 与 Electron 以源码相对路径或路径别名方式引用该包（参考 Electron 现有对 `common_abi/bindings/typescript/yc_common.ts` 的相对路径引用先例），不强制发布为 npm 包。

### FR-2：统一 MediaItem / LoopMode / PlaybackState 类型

- `types.ts` 定义合并后的 `MediaItem`（字段取并集并统一命名，核心字段对齐：`id`、`type`、`title`、`artist?`、`album?`、`durationMs`——**改用 Electron/Qt/Android 口径的 `durationMs`，不用 Web 现有的 `duration`**、`addedAt`、`coverPath?`）；路径类字段（Web 的 `file`/`fileHandleKey`/`externalUrl`、Electron/Qt 的 `path`/`filePath`、Android 的 `uri`）保留各端差异化字段作为可选扩展字段，不强行统一（因为底层资源定位方式本质不同：File 对象 vs 文件路径 vs content URI）。
- `LoopMode` 统一为 `'order' | 'single' | 'random'`（Web 口径，用户已确认）。
- `PlaybackState` 参考 Qt 的 `enum class PlaybackState { Idle, Loading, Playing, Paused, Ended, Error }`，在 TS 侧定义等价的字符串联合类型。

### FR-3：统一 queueLogic

- `queueLogic.ts` 导出 `pickNextIndex`、`pickPrevIndex`、`pickAfterRemove`、`moved`、`indexOfId`，以 Electron 现有实现为基础（更完整），`pickAfterRemove` 保留 3 参数签名（`lengthBefore`、`removedIndex`、`currentIndex`）与分支语义（用户已确认以 Electron 版为准）。
- 非法下标处理需在共享包内统一定义一种行为并写入注释说明（Web 现状返回 `0`，Electron 现状返回 `-1`，二者不一致；**本 FR 要求实现者在 plan/实施阶段选定一种并记录原因**，不能悄悄保留两种行为分叉，标记为 `[TBD]` 待实施时确认）。
- 随机播放的 `rand` 注入参数保留（Web 现有能力，便于测试），Electron 迁移后也应支持可注入 `rand`。

### FR-4：统一 lyricsParser

- `lyricsParser.ts` 以 Web 现有 `parseLrc`/`findLineIndex` 纯 TS 实现为基础，扩展 `LyricLine` 类型字段为并集：`{ time, text, translation?: string }`，`LyricsDocument` 保留 `{ lines, meta, offset }`。
- Electron 端的歌词解析调用路径从"IPC → 主进程 → `yc.media.parseLrc` FFI"改为"渲染进程/共享逻辑直接调用共享包 `parseLrc`"（去掉 IPC 异步调用的必要性，解析改为同步本地执行）；双语歌词（`translation`）需要确认当前 LRC 文件来源里 `translation` 字段是如何产生的（原 FFI 实现可能有特定解析规则），迁移时需保证双语歌词显示能力不丢失。

### FR-5：Web 端迁移消费共享包

- `mini-player-web/src/service/queueLogic.ts`、`mini-player-web/src/service/lyricsParser.ts` 替换为从 `shared-contract` 导入，删除本地重复实现（保留 re-export 兼容层或直接改调用方 import 路径，二选一由实施者决定）。
- `mini-player-web/src/types/index.ts` 中的 `MediaItem`/`LoopMode` 改为从共享包导入或与共享包定义保持一致；涉及字段改名（`duration` → `durationMs`）需要同步修改所有消费方（`playerService.ts` 等）。

### FR-6：Electron 端迁移消费共享包

- `mini-player-electron/src/shared/queueLogic.ts`、`mini-player-electron/src/shared/lyrics.ts` 中与共享包重叠的函数替换为从 `shared-contract` 导入，删除本地重复实现。
- `mini-player-electron/src/shared/types.ts` 中的 `MediaItem`/`LoopMode` 改为从共享包导入；`LoopMode` 取值从 `sequence/shuffle` 改为 `order/random`，需要同步修改所有消费方（`usePlayer.ts`、设置界面等显示文案、持久化的用户设置数据迁移逻辑——**如果已有用户的设置文件里存了旧枚举值，需要有迁移/兼容读取逻辑**，见边界情况）。
- 歌词解析调用方（`ipc.ts` 的 `lyrics:parse`、调用它的渲染进程代码）改为直接使用共享包 `parseLrc`，评估是否还需要保留 IPC 通道（如果不再需要可以移除该 IPC handler，但需确认没有其他调用方依赖）。

### FR-7：Qt / Android 字段映射文档

- 新增 `packages/app_palyer/shared-contract/docs/protocol-mapping.md`，表格列出共享包统一类型的每个字段，与 Qt `mp::MediaItem`（`MediaItem.h`）、Android `com.ycbook.miniplayer.data.MediaItem`（`MediaItem.java`）对应字段的映射关系，以及 `LoopMode`（共享包 `order/single/random`）与 Qt `enum class LoopMode{Order,Single,Random}`、Android `PlayMode{SEQUENCE,REPEAT_ONE,SHUFFLE}` 的取值映射表。
- 文档只做映射说明，不要求 Qt/Android 修改任何代码。

## 非功能需求

- **性能**：Electron 歌词解析从异步 IPC+FFI 改为同步 TS 调用，预期解析耗时在可接受范围内（LRC 文件通常几 KB~几十 KB 文本，纯 TS 正则/逐行解析耗时应为毫秒级）；如实测发现超大歌词文件（如长篇有声书字幕）解析耗时明显劣化，需在风险项中登记。
- **安全**：无特殊要求。
- **兼容性**：Electron 端 `LoopMode` 枚举值变更（`sequence/shuffle` → `order/random`）如果已持久化到用户设置文件，必须提供读取旧值时的兼容映射，避免升级后已有用户的循环模式设置丢失或报错（见边界情况）。
- **可维护性**：共享包需要有自己的单元测试（迁移现有 `queueLogic.test.ts`/`lyrics.test.ts`/`subtitleParser.test.ts` 中仍然适用的用例到共享包下），覆盖 Web 与 Electron 两端原有测试已验证过的行为。

## 数据结构 / API / 接口影响

```
# 新增
packages/app_palyer/shared-contract/package.json
packages/app_palyer/shared-contract/tsconfig.json
packages/app_palyer/shared-contract/src/types.ts        # MediaItem / LoopMode / PlaybackState
packages/app_palyer/shared-contract/src/queueLogic.ts    # pickNextIndex / pickPrevIndex / pickAfterRemove / moved / indexOfId
packages/app_palyer/shared-contract/src/lyricsParser.ts  # parseLrc / findLineIndex
packages/app_palyer/shared-contract/docs/protocol-mapping.md

# 修改（删除重复实现，改为导入共享包）
mini-player-web/src/service/queueLogic.ts
mini-player-web/src/service/lyricsParser.ts
mini-player-web/src/types/index.ts（MediaItem.duration → durationMs）
mini-player-web/src/service/playerService.ts（同步字段改名）

mini-player-electron/src/shared/queueLogic.ts
mini-player-electron/src/shared/lyrics.ts
mini-player-electron/src/shared/types.ts（LoopMode 取值变更）
mini-player-electron/src/renderer/store/usePlayer.ts（同步枚举值改名）
mini-player-electron/src/main/ipc.ts（评估是否保留 lyrics:parse IPC handler）
mini-player-electron/src/main/native/bindings.ts / library.ts（歌词解析调用路径调整，common_abi 的 parseLrc FFI 接口本身不删除）
```

## 状态流转 / 业务流程

不适用（本 spec 不涉及状态机），但涉及"用户已持久化的旧 LoopMode 枚举值"的一次性兼容读取逻辑，示意：

```
读取用户设置文件
  → 发现 loopMode 字段值为 'sequence' / 'shuffle'（旧 Electron 口径）
  → 映射为 'order' / 'random'（新统一口径）
  → 正常使用
```

## 边界情况

| 场景 | 预期行为 |
|------|----------|
| Electron 用户设置文件中持久化了旧枚举值 `sequence`/`shuffle` | 读取时做一次兼容映射（`sequence`→`order`、`shuffle`→`random`），写回时统一用新值；不能导致已有用户播放器启动报错或循环模式被重置为默认值 |
| `pickAfterRemove` 的非法下标行为（Web 现状返回 0，Electron 现状返回 -1）在共享包中如何统一 | 标记为 `[TBD]`，实施阶段需明确选定一种行为并在共享包注释与 spec 修订记录中说明理由（倾向参考 Electron 的 `-1`"无有效索引"语义更能让调用方感知异常，但最终需实现者确认不会导致 Web 端原有调用方出现未处理的负数下标访问） |
| LRC 文件含有原 FFI 实现才能解析的特殊格式（如特定的双语标记语法） | 实施前需对比现有 Electron FFI 解析结果与 Web TS 实现解析同一批真实歌词文件的结果，如发现 FFI 支持但 TS 实现不支持的语法，需要先补齐 TS 实现再切换，不能静默丢失能力 |
| 共享包被 Web/Electron 同时引用后，其中一端升级了共享包但另一端的 lockfile/缓存未同步 | 两端各自独立的 pnpm lockfile 需要在 CI/本地验证流程中都重新安装验证，避免因为共享包是"源码相对引用"而非"发布的 npm 包"导致构建工具缓存不一致 |

## 验收标准

- [x] `packages/app_palyer/shared-contract/` 存在，导出统一的 `MediaItem`/`LoopMode`/`PlaybackState`/`queueLogic`/`lyricsParser`。
- [x] `mini-player-web` 与 `mini-player-electron` 的 `queueLogic`/`lyricsParser` 本地重复实现文件已删除或改为纯 re-export，二者的单元测试（迁移后）均通过。
- [x] Electron 端歌词解析不再经过 `common_abi` 原生 FFI 的 `parseLrc` 路径（可通过检查 `ipc.ts`/`bindings.ts` 调用链确认）。
- [x] 双语歌词（`translation` 字段）在 Electron 端迁移后依然能正常解析并显示（人工或自动化用现有真实歌词样本验证）。
- [x] Electron 端旧版本持久化的 `loopMode: 'sequence'|'shuffle'` 设置值，升级后能被正确兼容映射为 `'order'|'random'`，不丢失用户设置。
- [x] `packages/app_palyer/shared-contract/docs/protocol-mapping.md` 存在，覆盖 MediaItem 全部核心字段与 LoopMode 全部取值在 Qt/Android 侧的映射关系。

## 测试点

- **正常路径**：共享包 `pickNextIndex`/`pickPrevIndex` 在顺序/单曲/随机三种模式下的行为与迁移前 Electron 版本一致（复用现有 `queueLogic.test.ts` 用例）。
- **正常路径**：共享包 `parseLrc` 解析现有 Web 端测试样本 LRC 文件，结果与迁移前一致；再用 Electron 端曾经依赖 FFI 解析的真实歌词样本（含双语）验证解析结果正确。
- **边界条件**：`pickAfterRemove` 在队列仅剩 1 首、删除的是最后一首、删除的恰好是当前播放项等边界场景下的行为验证。
- **边界条件**：旧版本 `loopMode: 'sequence'` 设置文件升级后的兼容映射验证。
- **回归**：Web 端 `MediaItem.duration` 改名为 `durationMs` 后，全量搜索确认没有遗漏的消费方仍在读取旧字段名。

## 风险与未决问题

| 项目 | 描述 | 状态 |
|------|------|------|
| `pickAfterRemove` 非法下标统一行为未最终确定 | 标记 `[TBD]`，需实施阶段明确（见边界情况） | open |
| Electron FFI `parseLrc`/IPC `lyrics:parse` 接口是否彻底移除 | 本 spec 只要求 `app_palyer` 侧不再调用，接口本身保留；是否需要在 `common_abi`/Electron 主进程彻底删除该路径，留待后续评估 | open |
| 原生 FFI 歌词解析是否支持 TS 实现尚不支持的特殊语法 | 需要用真实歌词样本做一次解析结果对比，如发现能力缺口需先补齐 TS 实现（见边界情况） | open |
| Web 端 `MediaItem.duration` → `durationMs` 改名的影响面 | 需要在 plan 阶段先做全量 grep 确认所有消费方（含测试文件、UI 组件格式化时长显示逻辑） | open |

## 实施备注

- 建议先写共享包的单元测试（迁移现有测试用例），再做 Web/Electron 两端的接入改造，确保共享包本身行为先被验证正确。
- Qt 端 `mini-player-qt/src/service/QueueLogic.h/.cpp` 已经和 Web 端"同构"（文件注释自称），字段映射文档可以直接参考它的实现作为"Qt 读者最容易理解的对照物"。
- Electron 迁移歌词解析路径时，参考 `mini-player-electron/src/main/ipc.ts:87` 现有 `lyrics:parse` handler 的调用方，确认改动后渲染进程侧的调用代码也要同步简化（去掉等待 IPC 响应的异步逻辑，改为本地同步调用）。

## 修订记录

> 实施过程中如有偏离需要回流到 spec，在此处追加记录。
> 详细流程见 `rules/10-spec-workflow.md` 阶段三补「偏离与回流」。

| 日期 | 修订点 | 关联 tasks 偏离记录 | 修订人 |
|------|--------|---------------------|--------|
| 2026-12-30 | 初始版本：基于 `design-0-ycbookblog-platform-upgrade.md` 决策点 3、代码侦察（app_palyer 四端现状）与用户三项澄清（LoopMode 以 Web 口径为准、pickAfterRemove 以 Electron 口径为准、lyricsParser 以 Web TS 实现为唯一真源）整理成稿 | — | AI |
| 2026-12-30 | plan 阶段侦察回流（关联 `plan-0-app-player-shared-contract.md`），三项新发现待评审确认后落 Phase 0 决策：①`addedAt` 字段 Web 为毫秒、Electron/Qt/Android 为 Unix 秒（spec 未覆盖，plan 建议统一秒）；②`LyricLine` 时间字段 Web 叫 `time`、其余三端为 `timeMs`（FR-4 原文按 Web 写 `time`，plan 建议统一 `timeMs`）；③Web `PlaybackStatus` 比其余端多 `ready` 态（plan 建议共享类型取 7 值全集）；④非法下标语义 `[TBD]` 建议关闭为 `-1`（多数派） | — | AI |
| 2026-12-30 | 实施完成回流（用户已拍板 Phase 0 五项全按建议锁定）：①FR-4 的 `LyricLine` 字段名按拍板修订为 `{ timeMs, text, translation? }`（原文 `time` 作废），FR-3 的非法下标 `[TBD]` 关闭为「一律 -1」；②新增口径（spec 原未覆盖）：`MediaItem.addedAt` 统一 Unix 秒、`PlaybackState` 取 Web 7 值全集（含 ready）；③实施结果——shared-contract 包落盘（types/queueLogic/lyricsParser + 自测 18/18 + README + docs/protocol-mapping.md），Web 迁移 typecheck 净/31 测试绿，Electron 迁移 typecheck 净/35 测试绿 + smoke/build 绿，Electron `lyrics:parse` IPC 与 FFI parseLrc 调用链已下线（FFI 接口在 common_abi 保留），loopMode 旧持久化值由 `normalizeLoopMode` 兼容映射（单测覆盖），native vs TS 歌词解析逐行对比一致；④偏离 4 条见 tasks 偏离记录（paths 深度笔误、native <9 字节护栏退化差异、Web Dexie 旧 addedAt 不迁移、smoke 直测 FFI 保留） | tasks 偏离记录 | AI |

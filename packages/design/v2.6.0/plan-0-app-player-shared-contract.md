# Plan — app_palyer 共享契约包（Web + Electron 统一）

> **Story ID**: `0`（占位；关联 spec：`spec-0-app-player-shared-contract.md`，Status: draft）
> **Plan Status**: draft（待 spec 评审通过后实施）
> **Author**: AI（codebuddy，基于 spec 与 2026-12-30 四端定向代码侦察整理）
> **Created**: 2026-12-30
> **涉及仓库**: `src/YCBookBlog`（包 `packages/app_palyer/`：新建 shared-contract，改 web 与 electron 两端）
> **Branch**: `feature/0-app-player-shared-contract`
> 📁 本 plan 存放于 `src/YCBookBlog/packages/design/v2.6.0/`（项目特殊路径约定，`plan-` 前缀）。

## 设计概述

先建包、后迁两端、终产出映射文档。侦察已把四端契约差异逐字段核实（见下表），实施阶段按 Phase 0 决策清单锁定口径后即可机械推进。两端均为独立 pnpm 安装（无 workspace），沿用 Electron 引用 `common_abi/bindings/typescript/yc_common.ts` 的**相对路径跨包引用先例**。

### 四端契约差异实测表（plan 的对齐依据）

| 维度 | Web（mini-player-web） | Electron（mini-player-electron） | Qt（文档映射） | Android（文档映射） |
|---|---|---|---|---|
| LoopMode | `'order'\|'single'\|'random'`（types/index.ts:12） | `'sequence'\|'single'\|'shuffle'`（shared/types.ts:27） | `Order/Single/Random`（MediaItem.h:57-61） | `SEQUENCE/REPEAT_ONE/SHUFFLE`（PlayerState.java:13） |
| 时长字段 | `duration`（ms） | `durationMs` | `durationMs` qint64 | `durationMs` long |
| **addedAt 单位** | 毫秒（`Date.now()` 风格） | **Unix 秒**（types.ts:17） | **Unix 秒**（MediaItem.h:39） | Unix 秒（MediaItem.java:39） |
| MediaItem 特有字段 | `filename/size/mime/coverUrl/cover:Blob/source/file/fileHandleKey/externalUrl`，`artist/album` 必填 | `path/sizeBytes/favorite/lastPlayedAt/lastPositionMs/exists` | `filePath/sizeBytes/coverPath/exists` | `uri/bitrateKbps/rating/coverPath/lastPlayedAt/fallbackName` |
| 播放状态 | `PlaybackStatus` **7 值含 `ready`** | `PlaybackState` 6 值 | 6 值 | 5 值（IDLE/PREPARING/PLAYING/PAUSED/ERROR） |
| queueLogic 导出 | 3 函数（pickNextIndex 含 `rand` 参数；越界返回 **0**；pickAfterRemove **2 参**） | 5 函数（含 moved/indexOfId；越界返回 **-1**；pickAfterRemove **3 参**） | 5 函数（`indexOf` 命名略异） | 内联 nextIndex（PlayerManager.java:136-149） |
| 歌词行结构 | `LyricLine{time,text}`，parseLrc 纯 TS（86 行，含 meta/offset） | `LrcLine{timeMs,text,translation}`，解析走 native FFI（bindings.ts:45） | `LyricLine{timeMs,text,translation}` + LyricsDocument | 未核查 |
| loopMode 持久化 | Dexie Settings | yc_kv `setting:loopMode`（library.ts:82-84，默认 `'sequence'`） | — | — |

## 改动范围

```
# 新增
packages/app_palyer/shared-contract/
  package.json、tsconfig.json
  src/types.ts               # MediaItem/LoopMode/PlaybackState/LyricLine/LyricsDocument/SubtitleCue
  src/queueLogic.ts          # pickNextIndex/pickPrevIndex/pickAfterRemove/moved/indexOfId（+可选 rand）
  src/lyricsParser.ts        # parseLrc/findLineIndex（timeMs + translation 可选 + meta/offset）
  src/__tests__/{queueLogic,lyricsParser}.test.ts
  docs/protocol-mapping.md

# 修改（Web）
mini-player-web/src/types/index.ts          # MediaItem 改引共享包；duration→durationMs
mini-player-web/src/data/scanner.ts         # 46/63/78 行字段适配
mini-player-web/src/service/playerService.ts# 109/242 行 + import 改共享包
mini-player-web/src/service/queueLogic.ts   # 删除，re-export 共享包
mini-player-web/src/service/lyricsParser.ts # 删除，re-export 共享包
mini-player-web/src/ui/components/{MediaList.vue:73,QueueDrawer.vue:59}
mini-player-web/src/data/__tests__/repository.test.ts:8
mini-player-web/src/service/__tests__/queueLogic.test.ts          # 迁入共享包后本地保留回归引用
mini-player-web/src/service/__tests__/subtitleParser.test.ts      # parseLrc 用例迁入共享包
mini-player-web/tsconfig.json               # paths 增加 @contract/*

# 修改（Electron）
mini-player-electron/src/shared/types.ts            # MediaItem/LoopMode/LrcLine/PlaybackState 改引共享包
mini-player-electron/src/shared/queueLogic.ts       # 删除重复实现，re-export
mini-player-electron/src/shared/lyrics.ts           # findLineIndex 收编共享包；保留 sidecar/字幕系函数
mini-player-electron/src/shared/__tests__/{queueLogic,lyrics}.test.ts
mini-player-electron/src/renderer/store/usePlayer.ts        # 初始 'sequence'→'order' + 旧值兼容读取
mini-player-electron/src/renderer/components/PlayerBar.tsx  # LOOP_ORDER 改新枚举
mini-player-electron/src/renderer/lib/format.ts:35-36       # LOOP_LABEL/LOOP_ICON key 同步
mini-player-electron/src/main/library.ts:26                 # DEFAULT_SETTINGS.loopMode='order'
mini-player-electron/src/main/ipc.ts:87                     # lyrics:parse handler 评估移除
mini-player-electron/src/main/{library.ts:372-374, native/bindings.ts:45}  # parseLrc 调用路径下线
mini-player-electron/src/renderer/components/PlayingPage.tsx:37,73  # 改本地共享 parseLrc
mini-player-electron/tsconfig.json + tsconfig.node.json     # paths 增加 @contract/*
```

## 实施步骤

### Phase 0：契约细节定版（前置决策，本 plan 已给出建议，实施前确认）
1. **addedAt 单位统一为 Unix 秒**（三端多数派；Web scanner.ts 写入点唯一，改造一处）。⚠️ spec 未覆盖此差异，属本 plan 新发现。
2. **LyricLine 字段统一 `timeMs`**（多数派；spec FR-4 写的是 Web 的 `time`，需按此回流修正 spec 措辞）。
3. **非法下标语义统一为 `-1`**（Electron/Qt 多数派；spec FR-3 的 `[TBD]` 就此关闭）。Web 现有"越界返回 0"的调用方核查：`pickNextIndex` 越界分支在 Web 内属防御分支，改 -1 后需在 playerService 调用处确认无未处理负数下标。
4. **PlaybackState 取 Web 全集 7 值（含 `ready`）**：超集无害，Qt/Android 映射表注明"无此态"。
5. **queueLogic 函数集 = Electron 5 函数 + 共享 `pickNextIndex` 追加可选第 5 参 `rand`**（默认 `Math.random`，Web 现有能力保留供测试）。

### Phase 1：建包与测试迁移（1 天）
6. 创建 `shared-contract` 包骨架；按 Phase 0 决策实现 `types.ts`/`queueLogic.ts`/`lyricsParser.ts`。
7. 迁移测试：Web `queueLogic.test.ts`（70 行）与 `subtitleParser.test.ts` 中 parseLrc 回归段（L109-124）→ 共享包；Electron `queueLogic.test.ts`（63 行）枚举值改新口径后合入。两端本地测试文件改为引用共享包（保持各自 `pnpm test` 可跑）。

### Phase 2：Web 端迁移（1 天）
8. `tsconfig.json` 加 `@contract/*` 别名指向 `../../shared-contract/src/*`；types/queueLogic/lyricsParser 三处改为 re-export 或直引。
9. `duration → durationMs` 改名：影响面已锁定（scanner.ts×4、playerService.ts×2、MediaList.vue:73、QueueDrawer.vue:59、repository.test.ts:8；**toast.ts 与 ProgressBar.vue 的同名 prop 与实体无关，不动**）。
10. `addedAt` 毫秒→秒换算点在 scanner.ts 构造处（写入统一秒，展示层 `new Date(x*1000)` 若有）——实施时 grep `addedAt` 全部消费点核对。

### Phase 3：Electron 端迁移（1-1.5 天）
11. types/queueLogic 迁移 + **LoopMode 枚举值变更**（`sequence→order`、`shuffle→random`）全消费点同步：usePlayer:61/84/86/134、PlayerBar:9/42、format.ts:35-36、library.ts:26。
12. **旧持久化兼容**：`getSetting('loopMode')` 读取处加映射（`sequence→order`、`shuffle→random`，其余原样），写入统一新值——落点在渲染层 App.tsx:33 读取后或 library.ts getSetting 内（选后者集中处理，二选一实施时定，倾向后者）。
13. 歌词路径切换：PlayingPage.tsx:37/73 改为"取 LRC 文本（现有 lyrics:get）→ 共享包 parseLrc 本地解析"；下线 `ipc.ts:87` lyrics:parse、`library.ts:372-374`、`bindings.ts:45` 调用（common_abi 的 `yc_lrc_parse` FFI 本身不删）。
14. **双语歌词能力验证**：用真实双语 .lrc 样本对比 native 解析与共享 TS 解析结果，确认 `translation` 字段来源（native 实现的双语规则）在 TS 实现中等效；若有语法缺口先补 TS 实现（spec 边界情况已列）。

### Phase 4：映射文档（半天）
15. `docs/protocol-mapping.md`：按侦察差异表逐字段展开 Qt（MediaItem.h:29-44、MediaItem.h:57-61）与 Android（MediaItem.java:14-46、PlayerState.java:12-13）的取值映射，含 addedAt 单位、PlaybackState 对照（Android PREPARING↔loading、无 ready）、pickAfterRemove 参数差异说明。

## 依赖关系

- 无前置 spec 依赖（本包是被依赖方：electron-packaging、feature-parity 两个 plan 依赖本 plan 产出的契约形态）。
- 与 `plan-0-app-player-feature-parity.md` 存在文件交叉（playerService.ts/usePlayer.ts），**建议本 plan 先行**，feature-parity 在新契约基线上做行为修复。

## 风险与应对

| 风险 | 应对 |
|---|---|
| 双语歌词（translation）TS 实现能力缺口 | Phase 3 步骤 14 前置对比验证；缺口补齐后才切换调用路径 |
| LoopMode 旧持久化值导致升级后设置丢失 | 集中在 library.ts getSetting 兼容映射 + 单测覆盖三个旧值 |
| `duration→durationMs` 改名遗漏消费方 | 影响面已全量 grep 锁定（11 文件中仅 8 处实体相关）；提交前再跑一次 `\bduration\b` 复核 |
| 两端独立 lockfile 下共享包构建缓存不一致 | 共享包为纯 TS 源码引用（无构建产物），两端 vitest/electron-vite 直读源码，无缓存问题；两端测试均须本地跑通 |
| Electron `smoke-test.mjs:15` 直接 import `yc_common.ts`（.ts 后缀） | 与本 plan 无关但注意 fetch-native 路径不受 types 迁移影响 |

## 关键技术决策

- **D1**：共享包以**纯 TS 源码 + 相对路径/`@contract` 别名**消费，不建 workspace、不发包（对齐现有 `common_abi` 跨包引用先例与两端无 workspace 现状）。
- **D2**：契约取值全部采用**多数派口径**（durationMs/timeMs/Unix 秒/-1 语义），迁移成本集中在 Web 一端。
- **D3**：共享包测试随包走（`shared-contract/src/__tests__/`），两端本地测试文件保留为"re-export 冒烟"，避免删除断言历史。
- **D4**：歌词解析唯一真源 = 共享包 TS 实现（spec 拍板），Electron 彻底下线 `lyrics:parse` IPC 与 FFI 调用（接口在 common_abi 保留）。

## 待确认项

- [x] Phase 0 五项决策（2026-12-30 用户拍板全部按建议锁定，已回流 spec 修订记录）（addedAt 秒 / timeMs / -1 / 7 值状态 / 5+rand 函数集）请评审确认，其中 addedAt 与 7 值状态两项需回流 spec 修订记录。
- [x] `lyrics:parse` IPC handler 移除后（已实施：Api.parseLrc 已从 window.api 类型收窄，grep 确认无其他调用方） `window.api` 类型（shared/types.ts:90）同步收窄，确认无其他调用方。
- [x] 双语歌词样本（用户拍板自造覆盖性样本：双语对/多时间戳/offset/精度，native vs TS 逐行对比一致，退化差异已登记）

## 预估复杂度

中等。约 3.5-4.5 个工作日；难点不在代码量（两端重复实现各 <150 行）而在枚举改名与持久化兼容的全消费点覆盖，依赖 Phase 0 口径先行锁死。

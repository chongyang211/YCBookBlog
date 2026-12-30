# Tasks — app_palyer 共享契约包（Web + Electron 统一）

> **Story ID**: `0`（占位）
> **关联**：`spec-0-app-player-shared-contract.md` + `plan-0-app-player-shared-contract.md`
> **Branch**：沿用 `feature/v2.0.2`（用户拍板不单开分支）
> **Created**: 2026-12-30

## 进度概览

| Phase | 内容 | 状态 |
|---|---|---|
| P0 | 契约细节定版（五项口径） | 完成（用户 2026-12-30 拍板全部按建议） |
| P1 | 建包与测试迁移 | 完成（共享包自测 18/18） |
| P2 | Web 端迁移 | 完成（typecheck 净 + 31/31） |
| P3 | Electron 端迁移 | 完成（typecheck 净 + 35/35 + smoke/build 绿） |
| P4 | 映射文档 | 完成 |

## 任务清单

### Phase 0：契约细节定版
- [x] T0.1 五项口径用户拍板：addedAt=Unix 秒 / timeMs / 非法下标=-1 / PlaybackState 7 值含 ready / Electron 5 函数+pickNextIndex 可选 rand
- [x] T0.2 addedAt 与 7 值状态两项回流 spec 修订记录（实施完成时一并）

### Phase 1：建包与测试迁移
- [x] T1.1 创建 `shared-contract` 包骨架（package.json/tsconfig.json）
- [x] T1.2 实现 `src/types.ts`（MediaItem/LoopMode/PlaybackState/LyricLine/LyricsDocument/SubtitleCue）
- [x] T1.3 实现 `src/queueLogic.ts`（5 函数，非法下标 -1，pickNextIndex 可选 rand）
- [x] T1.4 实现 `src/lyricsParser.ts`（parseLrc/findLineIndex，timeMs+translation+meta/offset）
- [x] T1.5 迁移测试：Web queueLogic/subtitleParser(parseLrc 段) + Electron queueLogic（枚举改新口径）→ 共享包 `src/__tests__/`；两端本地保留回归引用

### Phase 2：Web 端迁移
- [x] T2.1 `tsconfig.json` 加 `@contract/*` 别名
- [x] T2.2 types/index.ts 改引共享包；`duration→durationMs` 全消费点（scanner×4/playerService×2/MediaList.vue:73/QueueDrawer.vue:59/repository.test.ts:8）
- [x] T2.3 `addedAt` 毫秒→秒（scanner.ts 构造处）+ grep 全部消费点核对展示层
- [x] T2.4 service/queueLogic.ts、lyricsParser.ts 改 re-export；本地测试文件改引共享包
- [x] T2.5 Web `pnpm test` 全绿

### Phase 3：Electron 端迁移
- [x] T3.1 shared/types.ts、queueLogic.ts、lyrics.ts 改引共享包（lyrics 保留 sidecar/字幕系函数）
- [x] T3.2 LoopMode 枚举变更全消费点：usePlayer/PlayerBar/format.ts/library.ts DEFAULT_SETTINGS
- [x] T3.3 旧持久化兼容：library.ts getSetting 内 sequence→order、shuffle→random 映射 + 单测
- [x] T3.4 歌词路径切换：PlayingPage 本地 parseLrc；下线 ipc.ts lyrics:parse、library.ts:372-374、bindings.ts:45 调用；window.api 类型收窄
- [x] T3.5 双语歌词对比验证（自造覆盖性样本：双语标记/offset/meta）
- [x] T3.6 Electron `pnpm typecheck` + `pnpm test` + `pnpm smoke` 全绿

### Phase 4：映射文档
- [x] T4.1 `docs/protocol-mapping.md`：Qt/Android 逐字段映射（addedAt 单位、PlaybackState 对照、pickAfterRemove 参数差异）

## 偏离记录

| 日期 | 状态 | 描述 | 决策 |
|---|---|---|---|
| 2026-12-30 | accepted-as-is | 不新建 `feature/0-app-player-shared-contract` 分支，沿用 `feature/v2.0.2` | 用户拍板（既有惯例） |
| 2026-12-30 | plan-updated | plan 中 `@contract/*` 别名相对深度笔误（写 `../../shared-contract/src/*`）：mini-player-web/electron 与 shared-contract 同级，实际为 `../shared-contract/src/*` | 已按实际路径落地，两端 tsconfig/vite/electron-vite/vitest 四处 alias 均实测通过 |
| 2026-12-30 | accepted-as-is | native 与 TS 解析的退化差异：native `ParseTimestamp` 有「行剩余 <9 字节即失败」护栏，纯 `[mm:ss]`（无小数位）独占行被误判为 meta 标签；TS 按时间戳行解析（行为更合理）。真实歌词不受影响，双语/多时间戳/offset/精度主路径已逐行对比一致 | 接受 TS 行为，已记入 protocol-mapping.md §5 |
| 2026-12-30 | accepted-as-is | Web 端 Dexie 旧数据的 `addedAt`（毫秒）不做迁移，仅新写入统一秒（混排时旧条目排后；UI 无 addedAt 展示点） | 影响可接受，不加迁移逻辑 |
| 2026-12-30 | accepted-as-is | `smoke-test.mjs` 仍直测 `yc.media.parseLrc` FFI（对 native 库本身的自检，非 app 歌词路径）；FFI 接口按 spec 保留在 common_abi | 保留 |

## 阻塞记录

（无）

## 完成定义（DoD）

- 共享包导出统一类型与两逻辑，非法下标/addedAt/timeMs 三口径与 Phase 0 拍板一致；两端重复实现删除或纯 re-export；Electron 歌词不再走 FFI/IPC 且双语能力保持；旧 loopMode 持久化兼容映射有单测；映射文档覆盖 Qt/Android；两端 `pnpm test` 全绿；spec 验收全勾 + 修订记录回流。

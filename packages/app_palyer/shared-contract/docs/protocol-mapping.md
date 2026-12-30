# 共享契约 × Qt / Android 字段映射

> 共享契约单一事实来源：`shared-contract/src/types.ts`（Web 与 Electron 直接消费）。
> 本文档面向 Qt(C++) 与 Android(Java) 的读者：不改代码，只给「现有类型 ↔ 契约类型」的对照。
> 口径基线：2026-12-30 拍板（时长毫秒 / addedAt Unix 秒 / LoopMode order·single·random / 非法下标 -1）。

## 1. MediaItem

| 契约字段（TS） | Qt `mp::MediaItem`（MediaItem.h） | Android `data.MediaItem`（Room 实体） | 备注 |
|---|---|---|---|
| `id: string` | `QString id`（path hash） | `String id`（SHA1(uri+size+mtime)） | 各端稳定主键，算法同族 |
| `type: 'audio'\|'video'` | `MediaType{Audio,Video}` | `MediaType{AUDIO,VIDEO}` | Qt 有 `mediaTypeFromString` 互转 |
| `title` | `QString title` | `String title` | 缺省取文件名 |
| `artist?` / `album?` | `QString artist` / `album` | `String artist` / `album` | 契约可选；Web 端恒填 `'Unknown'` |
| `durationMs: number` | `qint64 durationMs` | `long durationMs` | 毫秒；Web 端旧名 `duration` 已统一改名 |
| `addedAt: number` | `qint64 addedAt`（Unix 秒） | `long addedAt`（Unix 秒） | **契约 = Unix 秒**；Web 端旧值曾存毫秒（Date.now()），新写入统一秒 |
| `coverPath?` | `QString coverPath` | `String coverPath` | Electron 走 `media://`；Web 端用 `coverUrl`（blob URL）+ `cover`(Blob)，语义对应 |

各端差异化扩展字段（契约不收编，底层资源定位方式本质不同）：

| 端 | 字段 | 说明 |
|---|---|---|
| Web | `filename/size/mime/source/file/fileHandleKey/externalUrl` | File 对象体系，持久化靠 fileHandleKey |
| Electron | `path/sizeBytes/favorite/lastPlayedAt/lastPositionMs/exists` | 文件路径体系 |
| Qt | `filePath/sizeBytes/exists` | 文件路径体系 |
| Android | `uri/bitrateKbps/rating/lastPlayedAt/fallbackName` | content URI 体系（Scoped Storage） |

## 2. LoopMode

| 契约（TS） | Qt `mp::LoopMode` | Android `PlayMode` |
|---|---|---|
| `'order'` | `LoopMode::Order` | `PlayMode.SEQUENCE` |
| `'single'` | `LoopMode::Single` | `PlayMode.REPEAT_ONE` |
| `'random'` | `LoopMode::Random` | `PlayMode.SHUFFLE` |

⚠️ Electron 端 2.6.0 前的持久化值为 `'sequence' | 'single' | 'shuffle'`：读取时由
`@shared/persistence` 的 `normalizeLoopMode` 兼容映射（sequence→order、shuffle→random），写回统一新值。

## 3. PlaybackState

| 契约（TS，7 值全集） | Qt `mp::PlaybackState` | Android `PlayerState.State`（5 值） |
|---|---|---|
| `'idle'` | `Idle` | `IDLE` |
| `'loading'` | `Loading` | `PREPARING` |
| `'ready'` | —（无此态，映射注释「未就绪前不消费」） | —（无此态） |
| `'playing'` | `Playing` | `PLAYING` |
| `'paused'` | `Paused` | `PAUSED` |
| `'ended'` | `Ended` | —（Android 无 ENDED，播完回 IDLE/保持 PAUSED 由播放器实现决定） |
| `'error'` | `Error` | `ERROR` |

`ready` 为 Web 端历史全集保留值：媒体元数据就绪、尚未起播。

## 4. 队列逻辑（queueLogic）

契约导出 `pickNextIndex / pickPrevIndex / pickAfterRemove / moved / indexOfId`。

- **`pickNextIndex(length, currentIndex, mode, auto, rand?)`**：`rand` 可注入（默认 `Math.random`），
  Web 端测试依赖该参数；Qt/Android 内联实现无此参数（`PlayerManager.java` 的 `nextIndex`）。
- **`pickAfterRemove(lengthBefore, removedIndex, currentIndex)`（3 参）**：感知当前曲下标——
  移除当前曲之前的项则当前下标前移、之后的项不变、恰为当前曲则落到原位置下一首。
  Web 端 2.6.0 前为 2 参版本（不感知 currentIndex，`Math.min(removedIndex, lenAfter-1)`），
  已迁移到 3 参口径；Android `PlayerManager.java` 内联实现与 3 参语义一致。
- **非法下标一律返回 `-1`**（空队列 / currentIndex 越界）。Web 端旧实现返回 `0`，已统一为 -1；
  Qt `QueueLogic` 同为 -1 口径。调用方拿 -1 视为「无有效索引」，不得用作数组下标。

## 5. 歌词（LyricLine / LyricsDocument）

| 契约（TS） | Qt `LyricLine` | native（common_core `media/lrc.cpp`） |
|---|---|---|
| `timeMs: number` | `qint64 timeMs` | `int64_t time_ms` |
| `text: string` | `QString text` | `std::string text` |
| `translation?: string` | `QString translation` | `std::string translation` |

- **双语规则**：同一时间戳的连续行合并为一行（首行原文，后续行进 translation），对齐 native。
- **`offset`**：`LyricsDocument.offset` 独立存放（毫秒，正值整体提前），使用方对比位置用
  `positionMs - offset`；native 是解析期烘进 `time_ms`（`ms - offset`），语义等效。
- 解析唯一真源 = 共享包 `@contract/lyricsParser`（纯 TS）；Electron 2.6.0 起不再经
  `yc.media.parseLrc` FFI / `lyrics:parse` IPC 解析歌词（FFI 接口在 common_abi 保留）。
- 已知退化差异：native `ParseTimestamp` 有「行剩余 < 9 字节即失败」护栏，纯 `[mm:ss]`（无小数位）
  的独占行会被误判为 meta 标签；TS 实现按时间戳行解析。真实歌词文件不受影响。

## 6. 字幕（SubtitleCue）

契约 `{ startMs, endMs, text }`。Web 端本地实现沿用 `{ start, end, text }` 命名（字幕解析
未纳入共享契约），语义一一对应：start↔startMs、end↔endMs。

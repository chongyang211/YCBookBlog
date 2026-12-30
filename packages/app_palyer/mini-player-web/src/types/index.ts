// 全局类型定义。
// 对应书中 §01 架构篇 §1.3 数据模型，Web 端的"物理约束"落地：
//  - id 用 string（JS number 不能安全表达 >2^53 的时间戳组合）
//  - 枚举用联合类型，比 TS enum 更贴近 Pinia 的序列化心智
//  - 时间单位一律毫秒（addedAt 例外：随共享契约统一为 Unix 秒）
//
// MediaItem / LoopMode / PlaybackState / LyricLine 等契约类型以 shared-contract 为单一事实来源
// （@contract），本文件 extends 契约类型补 Web 端差异化字段（File / fileHandleKey 等）。

import type { MediaItem as ContractMediaItem, PlaybackState, LoopMode } from '@contract/types'

export type { LoopMode, LyricLine, LyricsDocument, PlaybackState } from '@contract/types'

export type MediaType = 'audio' | 'video'

/** 架构篇 §1.4 PlayerState 的 Web 端落地（与契约 PlaybackState 同一 7 值全集） */
export type PlaybackStatus = PlaybackState

/** 一条媒体条目：契约核心字段 + Web 端扩展（File 体系） */
export interface MediaItem extends ContractMediaItem {
  /* 继承契约：id/type/title/artist?/album?/durationMs/addedAt(Unix 秒)/coverPath? */

  /* Web 端 artist/album 恒有值（扫描时填 'Unknown'），收窄为必填 */
  artist: string
  album: string

  /** 文件名（含扩展名），用来做扩展名/格式识别 */
  filename: string
  /** 文件大小字节 */
  size: number
  /** 文件 MIME，用于按文件头而非扩展名识别 */
  mime: string
  /** 封面的 blob URL（内存里；下次打开会在仓库层按需重建） */
  coverUrl?: string
  /** 封面二进制 (Blob)，持久化字段 */
  cover?: Blob
  /** 来源：选目录 vs 拖拽 vs URL */
  source: 'directory' | 'dropped' | 'url'
  /** File 对象（内存里，关页面即失效）；持久化靠 fileHandleKey */
  file?: File
  /** File System Access API 的句柄 ID（关联 Dexie 的 fileHandles 表） */
  fileHandleKey?: string
  /** 如果是 URL 来源，这里存 URL */
  externalUrl?: string
}

/** 播放历史记录 */
export interface PlayRecord {
  id: string
  mediaId: string
  position: number  // 毫秒
  playedAt: number
}

export interface Favorite {
  id: string         // 等于 mediaId
  addedAt: number
}

export interface Playlist {
  id: string
  name: string
  mediaIds: string[]
  createdAt: number
}

export interface Rating {
  mediaId: string
  score: 1 | 2 | 3 | 4 | 5
  updatedAt: number
}

/** 持久化的全局设置（EQ 曲线、主题、音量…） */
export interface Settings {
  id: 'global'
  theme: 'auto' | 'light' | 'dark'
  volume: number        // 0-1
  loopMode: LoopMode
  playbackRate: number
  eqEnabled: boolean
  eqGains: number[]     // 10 频段，单位 dB，范围 -12..+12
  eqPreset: string      // 'flat'/'pop'/'rock'/...
  locale: 'zh-CN' | 'en-US'
  lastQueueIds: string[]
  lastMediaId?: string
}

/** 一条字幕（SRT / WebVTT 解析结果）。Web 端沿用 start/end 命名（字幕解析未纳入共享契约） */
export interface SubtitleCue {
  start: number  // 毫秒
  end: number    // 毫秒
  text: string
}

/** 架构篇 §1.4 PlayerState 的完整快照（Pinia store state 的类型） */
export interface PlayerStateSnapshot {
  current: MediaItem | null
  queue: MediaItem[]
  status: PlaybackStatus
  position: number     // 毫秒
  duration: number     // 毫秒
  playbackRate: number
  volume: number       // 0-1
  muted: boolean
  loopMode: LoopMode
  errorMessage: string
}

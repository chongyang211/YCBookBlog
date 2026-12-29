// 同名附件：导入时把 .lrc / .srt / .vtt 按文件名（去扩展名，忽略大小写）与音视频配对，
// 例如 《song.mp3》 ↔ 《song.lrc》《song.srt》。内存池，关页面即清空；
// 重新授权目录恢复时再次注册即可。

import type { MediaItem, SubtitleCue } from '@/types'
import { parseSubtitle } from './subtitleParser'

export const LYRICS_EXT = new Set(['lrc'])
export const SUBTITLE_EXT = new Set(['srt', 'vtt'])

/** 去扩展名并小写，作为配对键 */
export function sidecarKey(filename: string): string {
  const dot = filename.lastIndexOf('.')
  const base = dot > 0 ? filename.slice(0, dot) : filename
  return base.toLowerCase()
}

export function extOf(filename: string): string {
  const dot = filename.lastIndexOf('.')
  return dot >= 0 ? filename.slice(dot + 1).toLowerCase() : ''
}

export function isLyricsFile(file: File): boolean {
  return LYRICS_EXT.has(extOf(file.name))
}

export function isSubtitleFile(file: File): boolean {
  return SUBTITLE_EXT.has(extOf(file.name))
}

export interface SidecarSplit {
  media: File[]                       // 音视频
  lyrics: Map<string, File>           // key → .lrc
  subtitles: Map<string, File[]>      // key → 字幕（.srt 排在 .vtt 前）
}

/** 把一批文件分成音视频与可配对的附件；非媒体也非附件的文件丢弃 */
export function splitSidecars(files: File[], isMedia: (f: File) => boolean): SidecarSplit {
  const out: SidecarSplit = { media: [], lyrics: new Map(), subtitles: new Map() }
  for (const f of files) {
    if (isMedia(f)) out.media.push(f)
    else if (isLyricsFile(f)) {
      const k = sidecarKey(f.name)
      if (!out.lyrics.has(k)) out.lyrics.set(k, f)
    } else if (isSubtitleFile(f)) {
      const k = sidecarKey(f.name)
      const list = out.subtitles.get(k) ?? []
      // 同名时优先 .srt：放在列表前面
      if (extOf(f.name) === 'srt') list.unshift(f)
      else list.push(f)
      out.subtitles.set(k, list)
    }
  }
  return out
}

// ------------------------------------------------------------------ 内存池

const lyricsMap = new Map<string, string>()            // key → 歌词文本
const subtitlesMap = new Map<string, SubtitleCue[]>()  // key → 解析后的字幕

export const sidecarCache = {
  /** 注册附件（已读取文本）；返回配对到的歌词数与字幕数 */
  async register(split: Pick<SidecarSplit, 'lyrics' | 'subtitles'>): Promise<{ lyrics: number; subtitles: number }> {
    let nLyrics = 0, nSubs = 0
    for (const [k, f] of split.lyrics) {
      lyricsMap.set(k, await f.text())
      nLyrics++
    }
    for (const [k, list] of split.subtitles) {
      for (const f of list) {
        const cues = parseSubtitle(await f.text(), f.name)
        if (!cues.length) continue
        subtitlesMap.set(k, cues)
        nSubs++
        break   // 同名只取优先级最高且能解析的那一份
      }
    }
    return { lyrics: nLyrics, subtitles: nSubs }
  },

  lyricsFor(media: Pick<MediaItem, 'filename'>): string | null {
    return lyricsMap.get(sidecarKey(media.filename)) ?? null
  },

  subtitlesFor(media: Pick<MediaItem, 'filename'>): SubtitleCue[] {
    return subtitlesMap.get(sidecarKey(media.filename)) ?? []
  },

  clear(): void {
    lyricsMap.clear()
    subtitlesMap.clear()
  },

  get size(): number {
    return lyricsMap.size + subtitlesMap.size
  },
}

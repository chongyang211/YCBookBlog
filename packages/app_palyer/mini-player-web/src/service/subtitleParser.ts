// 字幕解析：SRT 与 WebVTT → 按开始时间排序的字幕条目。纯函数，不依赖 DOM。
//
//   SRT：序号行 / `00:00:20,000 --> 00:00:24,400` / 文本（可多行）/ 空行分块
//   VTT：`WEBVTT` 头（可带样式块 NOTE/STYLE）、`00:00:20.000 --> 00:00:24.400`（毫秒用点，时间可省略小时）
// 两种格式都容忍 BOM、CRLF、行首尾空白与 "HH:MM:SS.mmm" / "MM:SS.mmm" 混写。

import type { SubtitleCue } from '@/types'

export type { SubtitleCue }

const TIMING_RE = /-->/
const CLOCK_RE = /^(?:(\d{1,2}):)?(\d{1,2}):(\d{1,2})[.,](\d{1,3})$/

/** 解析 "HH:MM:SS,mmm" / "MM:SS.mmm" 为毫秒；格式不对返回 NaN */
export function parseTimeStamp(ts: string): number {
  const m = CLOCK_RE.exec(ts.trim())
  if (!m) return NaN
  const h = Number(m[1] ?? 0)
  const min = Number(m[2])
  const s = Number(m[3])
  const ms = Number(m[4].padEnd(3, '0'))
  return ((h * 60 + min) * 60 + s) * 1000 + ms
}

/** 一行时间轴 `a --> b [位置设置]` → [start, end]；解析失败返回 null */
export function parseTimingLine(line: string): [number, number] | null {
  if (!TIMING_RE.test(line)) return null
  const [left, right] = line.split(TIMING_RE)
  const start = parseTimeStamp(left)
  // 右侧去掉 VTT 的位置设置（如 "00:00:24.400 line:0 position:50%"）
  const end = parseTimeStamp(right.trim().split(/\s+/)[0])
  if (Number.isNaN(start) || Number.isNaN(end)) return null
  return [start, end]
}

function normalizeText(block: string[]): string {
  // 去掉行首的 "- " 连续对话标记与基本的 VTT/SRT 标签，保留换行
  return block
    .map(l => l.replace(/<[^>]+>/g, '').trim())
    .join('\n')
    .trim()
}

function pushCue(cues: SubtitleCue[], start: number, end: number, text: string[]) {
  const t = normalizeText(text)
  if (!t) return
  cues.push({ start, end: Math.max(end, start), text: t })
}

/** 解析 SRT 文本 */
export function parseSrt(text: string): SubtitleCue[] {
  const lines = text.replace(/^\uFEFF/, '').replace(/\r\n?/g, '\n').split('\n')
  const cues: SubtitleCue[] = []
  let i = 0
  while (i < lines.length) {
    const line = lines[i].trim()
    // 空行：跳过；序号行：跳过；时间轴行：开始一个块
    if (!line) { i++; continue }
    let timing = parseTimingLine(line)
    if (!timing && /^\d+$/.test(line) && i + 1 < lines.length) {
      i++
      timing = parseTimingLine(lines[i].trim())
    }
    if (!timing) { i++; continue }
    const textLines: string[] = []
    i++
    while (i < lines.length && lines[i].trim() !== '') {
      textLines.push(lines[i])
      i++
    }
    pushCue(cues, timing[0], timing[1], textLines)
  }
  return cues.sort((a, b) => a.start - b.start)
}

/** 解析 WebVTT 文本（没有 WEBVTT 头也按时间轴块尽力解析） */
export function parseVtt(text: string): SubtitleCue[] {
  const lines = text.replace(/^\uFEFF/, '').replace(/\r\n?/g, '\n').split('\n')
  const cues: SubtitleCue[] = []
  let i = 0
  // 跳过文件头与其后的元数据 / 样式块
  if (lines[0]?.startsWith('WEBVTT')) {
    i = 1
    while (i < lines.length && lines[i].trim() !== '') i++
  }
  while (i < lines.length) {
    const line = lines[i].trim()
    if (!line) { i++; continue }
    if (line.startsWith('NOTE') || line.startsWith('STYLE') || line.startsWith('REGION')) {
      // 块注释 / 样式：读到下一个空行
      while (i < lines.length && lines[i].trim() !== '') i++
      continue
    }
    let timing = parseTimingLine(line)
    if (!timing) {
      // 可能是字幕条目 id 行，时间轴在下一行
      i++
      if (i >= lines.length) break
      timing = parseTimingLine(lines[i].trim())
      if (!timing) continue
    }
    const textLines: string[] = []
    i++
    while (i < lines.length && lines[i].trim() !== '') {
      textLines.push(lines[i])
      i++
    }
    pushCue(cues, timing[0], timing[1], textLines)
  }
  return cues.sort((a, b) => a.start - b.start)
}

/** 按文件名挑解析器：.srt → SRT，其他（.vtt / 未知）→ 先按 VTT，空结果再按 SRT */
export function parseSubtitle(text: string, filename = ''): SubtitleCue[] {
  const lower = filename.toLowerCase()
  if (lower.endsWith('.srt')) return parseSrt(text)
  const vtt = parseVtt(text)
  return vtt.length ? vtt : parseSrt(text)
}

/** 当前时间应显示的字幕下标：最后一个 start <= ms 且 ms < end 的条目，没有返回 -1 */
export function findCueIndex(cues: SubtitleCue[], ms: number): number {
  // cues 已按 start 排序：二分找最后一个 start <= ms，再校验 end
  let lo = 0, hi = cues.length
  while (lo < hi) {
    const mid = (lo + hi) >>> 1
    if (cues[mid].start <= ms) lo = mid + 1
    else hi = mid
  }
  for (let i = lo - 1; i >= 0; i--) {
    if (cues[i].end > ms) return i
    // start 相同的条目可能有重叠，继续向前找；相差超过一条还没有就停
    if (lo - 1 - i > 1) break
  }
  return -1
}

// video-studio/store —— 视频工坊历史（DEV-16 批二）
// tb.videostudio.history ≤20 条，仅元信息（文件名/op/前后体积/模式），不持久化媒体内容

import type { VideoOp } from './engine/types'

const KEY = 'tb.videostudio.history'
const MAX = 20

export interface VideoHistoryItem {
  ts: number
  name: string
  op: VideoOp
  inputBytes: number
  outputBytes: number
  /** 实际路径：remux / encode / frame */
  mode: string
}

let lastTs = 0

function readRaw(): VideoHistoryItem[] {
  try {
    const raw = localStorage.getItem(KEY)
    if (!raw) return []
    const parsed = JSON.parse(raw) as unknown
    return Array.isArray(parsed) ? (parsed as VideoHistoryItem[]) : []
  } catch {
    return []
  }
}

export function readHistory(): VideoHistoryItem[] {
  return readRaw()
}

export function pushHistory(name: string, op: VideoOp, inputBytes: number, outputBytes: number, mode: string): void {
  try {
    // 同毫秒 ts 相同会导致顺序错乱：lastTs 单调递增
    const ts = Math.max(Date.now(), lastTs + 1)
    lastTs = ts
    const list = [{ ts, name, op, inputBytes, outputBytes, mode }, ...readRaw()].slice(0, MAX)
    localStorage.setItem(KEY, JSON.stringify(list))
  } catch {
    // 隐私模式/配额：静默降级
  }
}

export function clearHistory(): void {
  try {
    localStorage.removeItem(KEY)
  } catch {
    // 同上
  }
}

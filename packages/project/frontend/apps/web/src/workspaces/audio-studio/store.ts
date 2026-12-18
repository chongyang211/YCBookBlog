// audio-studio/store —— 音频工坊历史（DEV-14 批二）
// tb.audiostudio.history ≤20 条，仅元信息（文件名/op/前后体积），不持久化音频内容

import type { AudioOp } from './engine/types'

const KEY = 'tb.audiostudio.history'
const MAX = 20

export interface AudioHistoryItem {
  ts: number
  name: string
  op: AudioOp
  inputBytes: number
  outputBytes: number
  format: string
}

let lastTs = 0

function readRaw(): AudioHistoryItem[] {
  try {
    const raw = localStorage.getItem(KEY)
    if (!raw) return []
    const parsed = JSON.parse(raw) as unknown
    return Array.isArray(parsed) ? (parsed as AudioHistoryItem[]) : []
  } catch {
    return []
  }
}

export function readHistory(): AudioHistoryItem[] {
  return readRaw()
}

export function pushHistory(name: string, op: AudioOp, inputBytes: number, outputBytes: number, format: string): void {
  try {
    // 同毫秒 ts 相同会导致顺序错乱：lastTs 单调递增
    const ts = Math.max(Date.now(), lastTs + 1)
    lastTs = ts
    const list = [{ ts, name, op, inputBytes, outputBytes, format }, ...readRaw()].slice(0, MAX)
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

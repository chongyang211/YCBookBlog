// audio-studio/store —— 音频工坊历史（DEV-14 批二；DEV-19 收敛为 createHistoryStore 薄封装）
// tb.audiostudio.history ≤20 条，仅元信息（文件名/op/前后体积），不持久化音频内容
import { createHistoryStore } from '../../media/core/history'
import type { AudioOp } from './engine/types'

export interface AudioHistoryItem {
  ts: number
  name: string
  op: AudioOp
  inputBytes: number
  outputBytes: number
  format: string
}

const store = createHistoryStore<AudioHistoryItem>('tb.audiostudio.history')

export function readHistory(): AudioHistoryItem[] {
  return store.read()
}

export function pushHistory(name: string, op: AudioOp, inputBytes: number, outputBytes: number, format: string): void {
  store.push({ name, op, inputBytes, outputBytes, format })
}

export function clearHistory(): void {
  store.clear()
}

// video-studio/store —— 视频工坊历史（DEV-16 批二；DEV-19 收敛为 createHistoryStore 薄封装）
// tb.videostudio.history ≤20 条，仅元信息（文件名/op/前后体积/模式），不持久化媒体内容
import { createHistoryStore } from '../../media/core/history'
import type { VideoOp } from './engine/types'

export interface VideoHistoryItem {
  ts: number
  name: string
  op: VideoOp
  inputBytes: number
  outputBytes: number
  /** 实际路径：remux / encode / frame */
  mode: string
}

const store = createHistoryStore<VideoHistoryItem>('tb.videostudio.history')

export function readHistory(): VideoHistoryItem[] {
  return store.read()
}

export function pushHistory(name: string, op: VideoOp, inputBytes: number, outputBytes: number, mode: string): void {
  store.push({ name, op, inputBytes, outputBytes, mode })
}

export function clearHistory(): void {
  store.clear()
}

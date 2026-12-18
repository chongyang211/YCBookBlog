// video-studio/tabs/common —— P1 各 tab 公共小工具（DEV-18 批三）
// 单文件交互模型：取首个视频文件 / 体积格式化 / 重编码能力懒探测

import type { VideoCaps } from '../engine/capabilities'
import { canReEncode, probeVideoCaps } from '../engine/capabilities'

/** 取首个视频类型文件（P1 tab 单文件交互） */
export function firstVideoFile(list: FileList | File[]): File | null {
  const arr = Array.from(list)
  return arr.find((f) => f.type.startsWith('video/') || /\.(mp4|mov|webm|mkv|m4v)$/i.test(f.name)) ?? null
}

export function fmtBytes(n: number): string {
  if (n >= 1024 * 1024 * 1024) return `${(n / 1024 / 1024 / 1024).toFixed(2)} GB`
  if (n >= 1024 * 1024) return `${(n / 1024 / 1024).toFixed(1)} MB`
  if (n >= 1024) return `${(n / 1024).toFixed(1)} KB`
  return `${n} B`
}

let capsCache: VideoCaps | null = null

/** 重编码能力（缓存探测；异常环境按不可用） */
export async function reEncodeAvailable(): Promise<boolean> {
  try {
    if (!capsCache) capsCache = await probeVideoCaps()
    return canReEncode(capsCache)
  } catch {
    return false
  }
}

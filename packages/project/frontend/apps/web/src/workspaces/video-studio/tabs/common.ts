// video-studio/tabs/common —— P1 各 tab 公共小工具（DEV-18 批三）
// 单文件交互模型：重编码能力懒探测（DEV-19 起文件由统一文件槽提供；fmtBytes 改用 media/core/format）

import type { VideoCaps } from '../engine/capabilities'
import { canReEncode, probeVideoCaps } from '../engine/capabilities'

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

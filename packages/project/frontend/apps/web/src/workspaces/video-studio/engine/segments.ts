// video-studio/engine/segments —— 分段切割引擎（DEV-18 批二）
// 按段数/段长切分时间轴 → 每段复用 DEV-16 trim 路径（fast=关键帧对齐重封装；precise=重编码）
// 上限（spec §8.1 Q9 拍板）：≤20 段；fast 返回 actualStart 提示
// 纯函数（切分计划）单测覆盖；编排复用 runTrimOp

import type { VideoResultItem, VideoRunHooks } from './types'
import { runTrimOp } from './operations'

export const SPLIT_MAX_SEGMENTS = 20

export type SplitBasis = 'count' | 'seconds'

export interface SplitParams {
  basis: SplitBasis
  /** count=段数（2–20）；seconds=段长（秒，>0） */
  value: number
  /** false=极速（关键帧对齐重封装，默认）；true=精确（重编码） */
  precise: boolean
}

export interface SplitRange {
  start: number
  end: number
}

/**
 * 纯函数：切分计划。
 * count：等分（段数钳到 2–20）；
 * seconds：按段长切，末段 < 段长一半时并入前段（避免碎尾段）；
 * 超 20 段返回 null（由调用方报错）。
 */
export function segmentRanges(durationSec: number, basis: SplitBasis, value: number, maxSegments = SPLIT_MAX_SEGMENTS): SplitRange[] | null {
  if (!(durationSec > 0)) return null
  const D = durationSec
  if (basis === 'count') {
    const n = Math.min(maxSegments, Math.max(2, Math.floor(value)))
    const step = D / n
    const ranges: SplitRange[] = []
    for (let i = 0; i < n; i++) ranges.push({ start: round3(step * i), end: round3(step * (i + 1)) })
    return ranges
  }
  if (!(value > 0)) return null
  const raw: SplitRange[] = []
  for (let s = 0; s < D - 1e-6; s += value) raw.push({ start: round3(s), end: round3(Math.min(D, s + value)) })
  if (raw.length === 0) return null
  // 碎尾段并入前段
  const last = raw[raw.length - 1]
  if (raw.length > 1 && last.end - last.start < value / 2) {
    raw.pop()
    raw[raw.length - 1].end = round3(D)
  }
  return raw.length > maxSegments ? null : raw
}

function round3(x: number): number {
  return Math.round(x * 1000) / 1000
}

/** 纯函数：输出文件名（基名-分段序号） */
export function splitOutputName(input: string, index: number, ext: string): string {
  const dot = input.lastIndexOf('.')
  const base = dot > 0 ? input.slice(0, dot) : input
  return `${base}-split-${index + 1}.${ext}`
}

/** 分段切割执行：逐段复用 runTrimOp（fast=keep×3 重封装；precise=mp4/avc 重编码） */
export async function runSplitOp(file: File, params: SplitParams, durationSec: number, hooks?: VideoRunHooks): Promise<VideoResultItem[]> {
  hooks?.signal?.throwIfAborted()
  const ranges = segmentRanges(durationSec, params.basis, params.value)
  if (!ranges) throw new Error(`切分结果超过 ${SPLIT_MAX_SEGMENTS} 段上限，请调大段长或减少段数`)
  const results: VideoResultItem[] = []
  for (let i = 0; i < ranges.length; i++) {
    hooks?.signal?.throwIfAborted()
    const r = ranges[i]
    const inner: VideoRunHooks = {
      signal: hooks?.signal,
      onProgress: (frac, text) => hooks?.onProgress?.((i + frac) / ranges.length, `第 ${i + 1}/${ranges.length} 段：${text}`),
    }
    const item = await runTrimOp(
      file,
      params.precise
        ? { start: r.start, end: r.end, mode: 'precise', format: 'mp4', videoCodec: 'avc', audio: 'keep' }
        : { start: r.start, end: r.end, mode: 'fast', format: 'keep', videoCodec: 'keep', audio: 'keep' },
      inner,
    )
    item.outName = splitOutputName(file.name, i, params.precise ? 'mp4' : item.outName.split('.').pop() || 'mp4')
    results.push(item)
  }
  hooks?.onProgress?.(1, '完成')
  return results
}

// video-studio/engine/gif —— GIF 导出（DEV-18 批二）
// 稀疏解码抽帧（CanvasSink.canvasesAtTimestamps）→ gifenc 全局调色板量化 → 逐帧 writeFrame
// 上限（spec §8.1 Q6 拍板）：宽 ≤800 / fps 5–25 默认 10 / 片段 ≤60s / >20MB 提示
// 纯函数（时间戳/延迟/尺寸）单测覆盖；编码依赖 Canvas（真机路径）

import { GIFEncoder, applyPalette, quantize } from 'gifenc'
import { disposeMedia, loadMediabunny, openInput } from './media-engine'

export const GIF_MAX_WIDTH = 800
export const GIF_MAX_DURATION_SEC = 60
export const GIF_MIN_FPS = 5
export const GIF_MAX_FPS = 25
export const GIF_DEFAULT_FPS = 10
export const GIF_SIZE_WARN_BYTES = 20 * 1024 * 1024

export interface GifParams {
  /** 秒，0 ≤ start < end ≤ duration */
  start: number
  end: number
  /** 5–25，默认 10 */
  fps: number
  /** 目标宽度（≤800；0=跟随源宽并钳到上限） */
  width: number
  /** true=无限循环；false=只播一次 */
  loop: boolean
}

/** GIF 帧延迟（毫秒）：1000/fps 向上取整到 10ms 栅格，下限 20ms（fps 钳到 5–25） */
export function gifDelayMs(fps: number): number {
  const safe = Math.min(Math.max(fps, GIF_MIN_FPS), GIF_MAX_FPS)
  const raw = 1000 / safe
  return Math.max(20, Math.ceil(raw / 10) * 10)
}

/** 抽帧时间戳：均匀采样含入点，帧数 = round(时长×fps)（≥1） */
export function gifTimestamps(start: number, end: number, fps: number): number[] {
  const dur = Math.max(0, end - start)
  const count = Math.max(1, Math.round(dur * Math.min(Math.max(fps, 1), GIF_MAX_FPS)))
  const step = dur / count
  const stamps: number[] = []
  for (let i = 0; i < count; i++) stamps.push(Math.round((start + step * i) * 1000) / 1000)
  return stamps
}

/** 输出尺寸：等比缩到目标宽（≤800），取偶数（部分播放器对奇数 GIF 尺寸不友好） */
export function gifSize(srcW: number, srcH: number, targetW: number): { w: number; h: number } {
  if (srcW <= 0 || srcH <= 0) return { w: 2, h: 2 }
  const want = targetW > 0 ? Math.min(targetW, GIF_MAX_WIDTH) : Math.min(srcW, GIF_MAX_WIDTH)
  const scale = Math.min(1, want / srcW)
  const w = Math.max(2, Math.round(srcW * scale / 2) * 2)
  const h = Math.max(2, Math.round(srcH * scale / 2) * 2)
  return { w, h }
}

/** 纯函数：体积预估（spec §3.2 经验口径：帧数 × 宽 × 高 × 约 0.5Byte） */
export function gifEstimateBytes(width: number, height: number, frameCount: number): number {
  if (width <= 0 || height <= 0 || frameCount <= 0) return 0
  return Math.round(frameCount * width * height * 0.5)
}

export interface GifResult {
  blob: Blob
  frameCount: number
  width: number
  height: number
  elapsedMs: number
  /** 体积提示（>20MB），null=无需提示 */
  warn: string | null
}

/** GIF 导出执行：全局调色板（首帧 quantize，全部帧 applyPalette） */
export async function runGifOp(file: Blob, params: GifParams, hooks?: import('./types').VideoRunHooks): Promise<GifResult> {
  hooks?.signal?.throwIfAborted()
  const started = performance.now()
  const m = await loadMediabunny()
  const input = await openInput(file)
  try {
    const video = await input.getPrimaryVideoTrack()
    if (!video) throw new Error('该文件没有视频轨，无法导出 GIF')
    if (!(await video.canDecode())) throw new Error('当前环境无法解码该视频编码（可尝试换端或换浏览器）')
    const srcW = video.displayWidth
    const srcH = video.displayHeight
    const { w, h } = gifSize(srcW, srcH, params.width)
    const sink = new m.CanvasSink(video as never, { width: w, poolSize: 0 })
    const timestamps = gifTimestamps(params.start, params.end, params.fps)
    const delay = gifDelayMs(params.fps)
    const enc = GIFEncoder()
    let palette: number[][] | null = null
    let frames = 0
    for await (const wrapped of sink.canvasesAtTimestamps(timestamps)) {
      hooks?.signal?.throwIfAborted()
      if (!wrapped) continue
      const ctx = (wrapped.canvas as HTMLCanvasElement).getContext('2d')!
      const { data } = ctx.getImageData(0, 0, w, h)
      if (!palette) palette = quantize(data, 256, { format: 'rgb565' })
      const index = applyPalette(data, palette, 'rgb565')
      enc.writeFrame(index, w, h, {
        palette: frames === 0 ? palette : undefined,
        delay,
        repeat: frames === 0 ? (params.loop ? 0 : -1) : undefined,
      })
      frames++
      hooks?.onProgress?.(0.1 + Math.min(0.85, frames / timestamps.length) * 0.85, '生成 GIF 帧中…')
    }
    if (frames === 0) throw new Error('未解码出任何帧，请检查起止时间')
    enc.finish()
    const bytes = enc.bytes()
    const blob = new Blob([bytes as unknown as BlobPart], { type: 'image/gif' })
    hooks?.onProgress?.(1, '完成')
    return {
      blob,
      frameCount: frames,
      width: w,
      height: h,
      elapsedMs: Math.round(performance.now() - started),
      warn: blob.size > GIF_SIZE_WARN_BYTES ? `GIF 体积 ${(blob.size / 1024 / 1024).toFixed(1)}MB 偏大，可降低帧率或宽度` : null,
    }
  } finally {
    disposeMedia(input)
  }
}

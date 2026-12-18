// video-studio/engine/filmstrip —— 时间线胶片条抽帧（DEV-16 批一）
// 按间隔计算时间戳 → canvasesAtTimestamps 稀疏解码（逐包至多解一次）→ 渐进批次推送
// 目标张数上限（spec §7 风险口径：间隔自适应 ≤30 张）

import { disposeMedia, loadMediabunny, openInput } from './media-engine'

export interface FilmstripFrame {
  time: number
  canvas: HTMLCanvasElement | OffscreenCanvas
}

export interface FilmstripOptions {
  /** 目标张数上限，默认 24（≥2） */
  maxFrames?: number
  /** 缩略宽度（横屏）；竖屏自动转为限高。0=不缩放 */
  thumbWidth?: number
  signal?: AbortSignal
  /** 每解出一帧回调（渐进渲染） */
  onFrame?: (frame: FilmstripFrame) => void
}

/** 纯函数：抽帧时间戳序列（均匀分布，含 0 不含 duration；单测覆盖点） */
export function filmstripTimestamps(durationSec: number, maxFrames: number): number[] {
  const n = Math.max(2, Math.min(30, Math.floor(maxFrames)))
  if (!(durationSec > 0)) return [0]
  const step = durationSec / n
  const stamps: number[] = []
  for (let i = 0; i < n; i++) stamps.push(Math.round(step * (i + 0.5) * 1000) / 1000)
  return stamps
}

/**
 * 抽取胶片条帧（渐进回调）。
 * 完成后返回全部帧；取消时抛 AbortError 并停止解码。
 */
export async function extractFilmstrip(
  file: Blob,
  durationSec: number,
  opts: FilmstripOptions = {},
): Promise<FilmstripFrame[]> {
  const { maxFrames = 24, thumbWidth = 160, signal, onFrame } = opts
  signal?.throwIfAborted()
  const input = await openInput(file)
  try {
    const video = await input.getPrimaryVideoTrack()
    if (!video) throw new Error('该文件没有视频轨，无法生成胶片条')
    const m = await loadMediabunny()
    const landscape = video.displayWidth >= video.displayHeight
    const sinkOpts = thumbWidth > 0
      ? landscape ? { width: thumbWidth } : { height: thumbWidth }
      : {}
    const sink = new m.CanvasSink(video as never, { ...sinkOpts, poolSize: 0 })
    const timestamps = filmstripTimestamps(durationSec, maxFrames)
    const frames: FilmstripFrame[] = []
    for await (const wrapped of sink.canvasesAtTimestamps(timestamps)) {
      if (signal?.aborted) throw new DOMException('已取消', 'AbortError')
      if (!wrapped) continue
      const frame: FilmstripFrame = { time: wrapped.timestamp, canvas: wrapped.canvas }
      frames.push(frame)
      onFrame?.(frame)
    }
    return frames
  } finally {
    disposeMedia(input)
  }
}

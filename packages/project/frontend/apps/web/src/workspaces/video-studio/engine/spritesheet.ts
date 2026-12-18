// video-studio/engine/spritesheet —— 雪碧图（拼板预览图）引擎（DEV-18 批二）
// 均匀抽帧 → 网格拼合单张大图导出
// 上限（spec §8.1 Q8 拍板）：≤100 帧、单边 ≤8192px
// 纯函数（布局/时间戳）单测覆盖；绘制依赖 Canvas（真机路径）

import { disposeMedia, loadMediabunny, openInput } from './media-engine'

export const SPRITESHEET_MAX_EDGE = 8192
export const SPRITESHEET_MAX_FRAMES = 100

export interface SpritesheetParams {
  /** 秒，0 ≤ start < end ≤ duration */
  start: number
  end: number
  /** 帧数 2–100 */
  count: number
  /** 列数；0=自动（≈√count） */
  cols: number
  format: 'png' | 'jpeg' | 'webp'
  jpegQuality: number
  /** 单元格叠加时间戳（mm:ss，spec G6 可选） */
  labelTimestamps?: boolean
  /** 同时导出逐帧 PNG（供打包 zip，spec G6） */
  perFrame?: boolean
}

/** 纯函数：秒 → mm:ss（≥1h 进位 h:mm:ss，spec G6 口径） */
export function mmss(sec: number): string {
  if (!Number.isFinite(sec) || sec < 0) return '--:--'
  const total = Math.floor(sec)
  const m = Math.floor(total / 60)
  const s = total % 60
  const h = Math.floor(m / 60)
  const mm = String(m % 60).padStart(2, '0')
  const ss = String(s).padStart(2, '0')
  return h > 0 ? `${h}:${mm}:${ss}` : `${mm}:${ss}`
}

/** 纯函数：网格布局（列数钳制、单元格等比缩放使单边 ≤8192） */
export function spritesheetLayout(count: number, cellW: number, cellH: number, cols: number): { cols: number; rows: number; cellW: number; cellH: number } {
  const n = Math.max(1, Math.floor(count))
  let c = cols > 0 ? Math.min(Math.floor(cols), n) : Math.ceil(Math.sqrt(n))
  if (c < 1) c = 1
  const rows = Math.ceil(n / c)
  if (cellW <= 0 || cellH <= 0) return { cols: c, rows, cellW: 0, cellH: 0 }
  // 单边上限：等比缩小单元格
  const scale = Math.min(1, SPRITESHEET_MAX_EDGE / (c * cellW), SPRITESHEET_MAX_EDGE / (rows * cellH))
  return { cols: c, rows, cellW: Math.max(1, Math.floor(cellW * scale)), cellH: Math.max(1, Math.floor(cellH * scale)) }
}

/** 纯函数：抽帧时间戳（均匀含两端；count=1 取 start） */
export function spritesheetTimestamps(start: number, end: number, count: number): number[] {
  const n = Math.max(1, Math.floor(count))
  if (n === 1) return [Math.round(start * 1000) / 1000]
  const span = Math.max(0, end - start)
  const stamps: number[] = []
  for (let i = 0; i < n; i++) stamps.push(Math.round((start + (span * i) / (n - 1)) * 1000) / 1000)
  return stamps
}

export interface SpritesheetResult {
  blob: Blob
  mime: string
  width: number
  height: number
  count: number
  elapsedMs: number
  /** perFrame=true 时逐帧 PNG（name 含序号与时间戳），供打包 zip */
  frames?: Array<{ name: string; blob: Blob }>
}

function canvasToBlob(canvas: HTMLCanvasElement | OffscreenCanvas, mime: string, quality?: number): Promise<Blob> {
  if ('convertToBlob' in canvas) return (canvas as OffscreenCanvas).convertToBlob({ type: mime, quality })
  return new Promise<Blob>((resolve, reject) => {
    ;(canvas as HTMLCanvasElement).toBlob((b) => (b ? resolve(b) : reject(new Error('图片编码失败'))), mime, quality)
  })
}

function spritesheetMime(format: SpritesheetParams['format']): string {
  return format === 'png' ? 'image/png' : format === 'webp' ? 'image/webp' : 'image/jpeg'
}

/** 雪碧图执行：抽帧 → 网格绘制 → 单图导出 */
export async function runSpritesheetOp(file: Blob, params: SpritesheetParams, hooks?: import('./types').VideoRunHooks): Promise<SpritesheetResult> {
  hooks?.signal?.throwIfAborted()
  const started = performance.now()
  const count = Math.floor(params.count)
  if (count < 1 || count > SPRITESHEET_MAX_FRAMES) throw new Error(`帧数须在 1–${SPRITESHEET_MAX_FRAMES} 之间`)
  const m = await loadMediabunny()
  const input = await openInput(file)
  try {
    const video = await input.getPrimaryVideoTrack()
    if (!video) throw new Error('该文件没有视频轨，无法生成雪碧图')
    if (!(await video.canDecode())) throw new Error('当前环境无法解码该视频编码（可尝试换端或换浏览器）')
    const srcW = video.displayWidth
    const srcH = video.displayHeight
    const layout0 = spritesheetLayout(count, srcW, srcH, params.cols)
    const { cols, rows } = layout0
    const canvas = document.createElement('canvas')
    canvas.width = cols * layout0.cellW
    canvas.height = rows * layout0.cellH
    const ctx = canvas.getContext('2d')!
    ctx.fillStyle = '#000000'
    ctx.fillRect(0, 0, canvas.width, canvas.height)
    const sink = new m.CanvasSink(video as never, { width: layout0.cellW, height: layout0.cellH, poolSize: 0 })
    const timestamps = spritesheetTimestamps(params.start, params.end, count)
    let placed = 0
    const frames: Array<{ name: string; blob: Blob }> | null = params.perFrame ? [] : null
    for await (const wrapped of sink.canvasesAtTimestamps(timestamps)) {
      hooks?.signal?.throwIfAborted()
      if (!wrapped) continue
      const cx = (placed % cols) * layout0.cellW
      const cy = Math.floor(placed / cols) * layout0.cellH
      ctx.drawImage(wrapped.canvas as CanvasImageSource, cx, cy)
      if (params.labelTimestamps) {
        const fs = Math.max(12, Math.round(layout0.cellH / 12))
        ctx.save()
        ctx.font = `${fs}px sans-serif`
        ctx.textBaseline = 'top'
        ctx.shadowColor = 'rgba(0,0,0,0.8)'
        ctx.shadowBlur = 4
        ctx.fillStyle = '#ffffff'
        ctx.fillText(mmss(wrapped.timestamp), cx + 6, cy + 6)
        ctx.restore()
      }
      if (frames) {
        frames.push({ name: `frame-${String(placed + 1).padStart(3, '0')}-${mmss(wrapped.timestamp).replace(/:/g, 'm')}s.png`, blob: await canvasToBlob(wrapped.canvas as HTMLCanvasElement, 'image/png') })
      }
      placed++
      hooks?.onProgress?.(0.1 + Math.min(0.85, placed / timestamps.length) * 0.85, '抽取拼板帧中…')
    }
    if (placed === 0) throw new Error('未解码出任何帧，请检查起止时间')
    hooks?.onProgress?.(0.95, '编码图片中…')
    const blob = await new Promise<Blob>((resolve, reject) => {
      canvas.toBlob(
        (b) => (b ? resolve(b) : reject(new Error('图片编码失败'))),
        spritesheetMime(params.format),
        params.format === 'jpeg' ? Math.min(1, Math.max(0, params.jpegQuality / 100)) : undefined,
      )
    })
    hooks?.onProgress?.(1, '完成')
    return { blob, mime: blob.type || spritesheetMime(params.format), width: canvas.width, height: canvas.height, count: placed, elapsedMs: Math.round(performance.now() - started), ...(frames ? { frames } : {}) }
  } finally {
    disposeMedia(input)
  }
}

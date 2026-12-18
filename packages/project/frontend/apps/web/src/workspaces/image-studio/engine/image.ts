// image-studio/engine/image —— 图片操作执行（Canvas 快路径 + 核心 inspect，DEV-13 批次一）
// 约束：全程本机处理不上传；产物 Blob 不进 JSON；取消在阶段边界生效

import type {
  AdjustParams,
  ImageMeta,
  ImageOp,
  ImageResultItem,
  ImageRunHooks,
} from './types'
import { outputName } from './types'

const INSPECT_HEADER_BYTES = 512 * 1024

/* ---- 字节 → base64（去 dataURL 前缀） ---- */
export function fileToBase64(file: Blob): Promise<string> {
  return new Promise((resolve, reject) => {
    const fr = new FileReader()
    fr.onerror = () => reject(new Error('文件读取失败'))
    fr.onload = () => {
      const s = String(fr.result ?? '')
      const comma = s.indexOf(',')
      resolve(comma >= 0 ? s.slice(comma + 1) : s)
    }
    fr.readAsDataURL(file)
  })
}

export function fileToDataUrl(file: Blob): Promise<string> {
  return new Promise((resolve, reject) => {
    const fr = new FileReader()
    fr.onerror = () => reject(new Error('文件读取失败'))
    fr.onload = () => resolve(String(fr.result ?? ''))
    fr.readAsDataURL(file)
  })
}

/* ---- 头部切片送核心 media.image.inspect ---- */
export async function inspectImage(invoke: (id: string, req: Record<string, unknown>) => Promise<unknown>, file: Blob): Promise<ImageMeta> {
  const head = file.size > INSPECT_HEADER_BYTES ? file.slice(0, INSPECT_HEADER_BYTES) : file
  const b64 = await fileToBase64(head)
  return (await invoke('media.image.inspect', { b64 })) as ImageMeta
}

/* ---- 解码（应用 EXIF 方向） ---- */
async function decodeImage(file: Blob, signal?: AbortSignal): Promise<ImageBitmap | HTMLImageElement> {
  if (signal?.aborted) throw new DOMException('已取消', 'AbortError')
  if (typeof createImageBitmap === 'function') {
    try {
      return await createImageBitmap(file, { imageOrientation: 'from-image' })
    } catch {
      // 解码失败回退 <img>
    }
  }
  const url = URL.createObjectURL(file)
  try {
    const img = new Image()
    await new Promise<void>((resolve, reject) => {
      img.onload = () => resolve()
      img.onerror = () => reject(new Error('图片解码失败（格式可能不受当前环境支持）'))
      img.src = url
    })
    return img
  } finally {
    setTimeout(() => URL.revokeObjectURL(url), 1000)
  }
}

interface Decoded {
  width: number
  height: number
  draw: CanvasImageSource
  close(): void
}

async function decode(file: Blob, signal?: AbortSignal): Promise<Decoded> {
  const src = await decodeImage(file, signal)
  if ('close' in src && typeof src.close === 'function') {
    const bmp = src as ImageBitmap
    return { width: bmp.width, height: bmp.height, draw: bmp, close: () => bmp.close() }
  }
  const img = src as HTMLImageElement
  const w = img.naturalWidth || img.width
  const h = img.naturalHeight || img.height
  return { width: w, height: h, draw: img, close: () => {} }
}

/* ---- 自由裁剪矩形 → 源像素矩形（归一化输入，越界钳制，B2-T2） ---- */
export function normCropRect(
  srcW: number,
  srcH: number,
  rect: { x: number; y: number; w: number; h: number },
): { sx: number; sy: number; sw: number; sh: number } {
  const nx = Math.min(1, Math.max(0, rect.x))
  const ny = Math.min(1, Math.max(0, rect.y))
  const nw = Math.min(1 - nx, Math.max(0, rect.w))
  const nh = Math.min(1 - ny, Math.max(0, rect.h))
  if (nw <= 0 || nh <= 0 || srcW <= 0 || srcH <= 0) return { sx: 0, sy: 0, sw: srcW, sh: srcH }
  return {
    sx: Math.round(nx * srcW),
    sy: Math.round(ny * srcH),
    sw: Math.max(1, Math.round(nw * srcW)),
    sh: Math.max(1, Math.round(nh * srcH)),
  }
}

/* ---- 画布绘制：裁切（比例居中裁切）→ 缩放 → 旋转/翻转 ---- */
function renderToCanvas(
  src: Decoded,
  p: AdjustParams,
): HTMLCanvasElement {
  // 1) 源裁切矩形（custom=自由裁剪矩形；其余比例=居中裁切）
  let sx = 0,
    sy = 0,
    sw = src.width,
    sh = src.height
  if (p.cropRatio === 'custom' && p.cropRect) {
    const m = normCropRect(src.width, src.height, p.cropRect)
    if (m.sw > 0 && m.sh > 0 && (m.sx !== 0 || m.sy !== 0 || m.sw !== src.width || m.sh !== src.height)) {
      sx = m.sx
      sy = m.sy
      sw = m.sw
      sh = m.sh
    }
  } else if (p.cropRatio) {
    const [rw, rh] = p.cropRatio.split(':').map(Number)
    if (rw > 0 && rh > 0) {
      const target = rw / rh
      const current = sw / sh
      if (current > target) {
        const nw = Math.round(sh * target)
        sx = Math.round((sw - nw) / 2)
        sw = nw
      } else {
        const nh = Math.round(sw / target)
        sy = Math.round((sh - nh) / 2)
        sh = nh
      }
    }
  }
  // 2) 目标缩放尺寸
  let dw = sw,
    dh = sh
  if (p.resizeMode === 'percent' && p.percent > 0) {
    dw = Math.max(1, Math.round((sw * p.percent) / 100))
    dh = Math.max(1, Math.round((sh * p.percent) / 100))
  } else if (p.resizeMode === 'longEdge' && p.longEdge > 0) {
    const scale = p.longEdge / Math.max(sw, sh)
    if (scale < 1 || p.allowUpscale) {
      dw = Math.max(1, Math.round(sw * scale))
      dh = Math.max(1, Math.round(sh * scale))
    }
  } else if (p.resizeMode === 'custom' && p.width > 0 && p.height > 0) {
    dw = Math.round(p.width)
    dh = Math.round(p.height)
  }
  // 3) 旋转后画布宽高互换
  const swap = p.rotate === 90 || p.rotate === 270
  const canvas = document.createElement('canvas')
  canvas.width = swap ? dh : dw
  canvas.height = swap ? dw : dh
  const ctx = canvas.getContext('2d')
  if (!ctx) throw new Error('无法创建画布上下文')
  ctx.imageSmoothingQuality = 'high'
  ctx.save()
  ctx.translate(canvas.width / 2, canvas.height / 2)
  ctx.rotate((p.rotate * Math.PI) / 180)
  ctx.scale(p.flipH ? -1 : 1, p.flipV ? -1 : 1)
  ctx.drawImage(src.draw, sx, sy, sw, sh, -dw / 2, -dh / 2, dw, dh)
  ctx.restore()
  return canvas
}

function canvasToBlob(canvas: HTMLCanvasElement, mime: string, quality?: number): Promise<Blob> {
  return new Promise((resolve, reject) => {
    canvas.toBlob(
      (b) => (b ? resolve(b) : reject(new Error('编码失败（当前环境可能不支持该格式）'))),
      mime,
      quality,
    )
  })
}

function checkAborted(signal?: AbortSignal): void {
  if (signal?.aborted) throw new DOMException('已取消', 'AbortError')
}

/* ---- 单文件执行一个 op ---- */
export async function runImageOp(
  op: ImageOp,
  file: File,
  params: { compress?: { quality: number; format: string }; convert?: { format: string }; adjust?: AdjustParams },
  hooks?: ImageRunHooks,
): Promise<ImageResultItem> {
  const signal = hooks?.signal
  const started = performance.now()
  checkAborted(signal)
  const src = await decode(file, signal)
  try {
    checkAborted(signal)
    let blob: Blob
    let mime: string
    if (op === 'compress') {
      const target = params.compress?.format ?? 'auto'
      mime = target === 'auto' ? (file.type === 'image/png' ? 'image/png' : 'image/webp') : target
      const quality = Math.min(1, Math.max(0.01, (params.compress?.quality ?? 80) / 100))
      const c = document.createElement('canvas')
      c.width = src.width
      c.height = src.height
      const ctx = c.getContext('2d')
      if (!ctx) throw new Error('无法创建画布上下文')
      if (mime === 'image/jpeg') {
        ctx.fillStyle = '#ffffff'
        ctx.fillRect(0, 0, c.width, c.height)
      }
      ctx.drawImage(src.draw, 0, 0)
      blob = await canvasToBlob(c, mime, quality)
    } else if (op === 'convert') {
      mime = params.convert?.format ?? 'image/png'
      const c = document.createElement('canvas')
      c.width = src.width
      c.height = src.height
      const ctx = c.getContext('2d')
      if (!ctx) throw new Error('无法创建画布上下文')
      // JPEG 不支持透明：白底展平
      if (mime === 'image/jpeg') {
        ctx.fillStyle = '#ffffff'
        ctx.fillRect(0, 0, c.width, c.height)
      }
      ctx.drawImage(src.draw, 0, 0)
      blob = await canvasToBlob(c, mime, mime === 'image/jpeg' ? 0.92 : undefined)
    } else if (op === 'adjust') {
      const c = renderToCanvas(src, params.adjust ?? defaultAdjust())
      mime = file.type === 'image/jpeg' ? 'image/jpeg' : 'image/png'
      if (mime === 'image/jpeg') {
        // JPEG 不支持透明：白底衬底
        const ctx = c.getContext('2d')
        if (ctx) {
          ctx.globalCompositeOperation = 'destination-over'
          ctx.fillStyle = '#ffffff'
          ctx.fillRect(0, 0, c.width, c.height)
          ctx.globalCompositeOperation = 'source-over'
        }
      }
      blob = await canvasToBlob(c, mime)
    } else {
      // clearExif：原格式重编码，元数据自然剥离（方向已在解码时应用）
      mime = file.type === 'image/jpeg' ? 'image/jpeg' : file.type === 'image/webp' ? 'image/webp' : 'image/png'
      const c = document.createElement('canvas')
      c.width = src.width
      c.height = src.height
      const ctx = c.getContext('2d')
      if (!ctx) throw new Error('无法创建画布上下文')
      if (mime === 'image/jpeg') {
        ctx.fillStyle = '#ffffff'
        ctx.fillRect(0, 0, c.width, c.height)
      }
      ctx.drawImage(src.draw, 0, 0)
      blob = await canvasToBlob(c, mime)
    }
    checkAborted(signal)
    return {
      name: file.name,
      outName: outputName(file.name, op, mime),
      blob,
      mime,
      inputBytes: file.size,
      outputBytes: blob.size,
      width: op === 'adjust' ? undefined : src.width,
      height: op === 'adjust' ? undefined : src.height,
      elapsedMs: Math.round(performance.now() - started),
    }
  } finally {
    src.close()
  }
}

export function defaultAdjust(): AdjustParams {
  return {
    resizeMode: 'none',
    percent: 50,
    longEdge: 1920,
    width: 1920,
    height: 1080,
    allowUpscale: false,
    cropRatio: '',
    cropRect: null,
    rotate: 0,
    flipH: false,
    flipV: false,
  }
}

/* ---- 批量顺序执行：单项失败隔离，可取消 ---- */
export async function runImageBatch(
  op: ImageOp,
  files: File[],
  params: { compress?: { quality: number; format: string }; convert?: { format: string }; adjust?: AdjustParams },
  hooks?: ImageRunHooks,
): Promise<void> {
  let done = 0
  for (const f of files) {
    if (hooks?.signal?.aborted) return
    const index = done
    hooks?.onItemStart?.(index, files.length, f.name)
    try {
      const item = await runImageOp(op, f, params, hooks)
      hooks?.onItemDone?.(index, item)
    } catch (e: unknown) {
      if (e instanceof DOMException && e.name === 'AbortError') return
      hooks?.onItemError?.(index, f.name, e instanceof Error ? e.message : String(e))
    }
    done++
  }
}

// image-studio/engine/capabilities —— 画布编码能力实测探针（DEV-13 批次一）

import type { ImageCaps } from './types'

/** 实测：createImageBitmap 可用性 + 各 MIME 能否真正编码出对应 blob */
export async function probeImageCaps(): Promise<ImageCaps> {
  const caps: ImageCaps = { available: false, createImageBitmap: false, encode: [] }
  try {
    caps.createImageBitmap = typeof createImageBitmap === 'function'
    const canvas =
      typeof OffscreenCanvas !== 'undefined'
        ? new OffscreenCanvas(2, 2)
        : Object.assign(document.createElement('canvas'), { width: 2, height: 2 })
    const ctx = (canvas as HTMLCanvasElement).getContext('2d') as
      | CanvasRenderingContext2D
      | OffscreenCanvasRenderingContext2D
      | null
    if (!ctx) return caps
    ctx.fillStyle = '#336699'
    ctx.fillRect(0, 0, 2, 2)
    const candidates = ['image/png', 'image/jpeg', 'image/webp']
    for (const mime of candidates) {
      try {
        let blob: Blob | null = null
        if (typeof OffscreenCanvas !== 'undefined' && canvas instanceof OffscreenCanvas) {
          blob = await canvas.convertToBlob({ type: mime, quality: 0.8 })
        } else {
          blob = await new Promise<Blob | null>((resolve) =>
            (canvas as HTMLCanvasElement).toBlob((b) => resolve(b), mime, 0.8),
          )
        }
        if (blob && blob.type === mime) caps.encode.push(mime)
      } catch {
        // 该 MIME 编码不受支持
      }
    }
    caps.available = caps.encode.includes('image/png')
    return caps
  } catch {
    return caps
  }
}

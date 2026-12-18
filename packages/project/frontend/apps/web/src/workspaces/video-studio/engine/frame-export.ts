// video-studio/engine/frame-export —— 截帧画布 → Blob（DEV-16 批一）
// 兼容主线程 HTMLCanvasElement 与 Worker OffscreenCanvas

import { frameMime, type FrameParams } from './types'

/** canvas → Blob（PNG 无损；JPEG quality 1-100；WebP quality 1-100） */
export async function canvasToBlob(
  canvas: HTMLCanvasElement | OffscreenCanvas,
  format: FrameParams['format'],
  qualityPercent: number,
): Promise<Blob> {
  const type = frameMime(format)
  const quality = format === 'png' ? undefined : Math.max(0.01, Math.min(1, qualityPercent / 100))
  if (typeof OffscreenCanvas !== 'undefined' && canvas instanceof OffscreenCanvas) {
    return canvas.convertToBlob({ type, quality })
  }
  const c = canvas as HTMLCanvasElement
  return new Promise<Blob>((resolve, reject) => {
    c.toBlob(
      (blob) => (blob ? resolve(blob) : reject(new Error('截帧导出失败（画布转 Blob 返回空）'))),
      type,
      quality,
    )
  })
}

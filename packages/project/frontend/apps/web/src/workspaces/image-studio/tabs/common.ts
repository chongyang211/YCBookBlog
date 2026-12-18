// image-studio/tabs/common —— P1 各 tab 公共小工具（DEV-17 批三）
// 解码到画布（可选长边代理）/ 画布下载

interface Loaded {
  canvas: HTMLCanvasElement
  /** 原始绘制源（供 favicon 等需要重复绘制的场景另行取用） */
  source: CanvasImageSource
}

export async function loadToCanvas(file: Blob, maxEdge = 0): Promise<Loaded> {
  let w = 0
  let h = 0
  let source: CanvasImageSource | null = null
  let close = (): void => {}
  if (typeof createImageBitmap === 'function') {
    try {
      const bmp = await createImageBitmap(file, { imageOrientation: 'from-image' })
      w = bmp.width
      h = bmp.height
      source = bmp
      close = () => bmp.close()
    } catch {
      source = null
    }
  }
  if (!source) {
    const url = URL.createObjectURL(file)
    try {
      const img = new Image()
      await new Promise<void>((resolve, reject) => {
        img.onload = () => resolve()
        img.onerror = () => reject(new Error('图片解码失败（格式可能不受当前环境支持）'))
        img.src = url
      })
      w = img.naturalWidth || img.width
      h = img.naturalHeight || img.height
      source = img
    } finally {
      setTimeout(() => URL.revokeObjectURL(url), 1000)
    }
  }
  // 长边代理：等比缩小（预览用）
  if (maxEdge > 0 && Math.max(w, h) > maxEdge) {
    const scale = maxEdge / Math.max(w, h)
    w = Math.max(1, Math.round(w * scale))
    h = Math.max(1, Math.round(h * scale))
  }
  const canvas = document.createElement('canvas')
  canvas.width = w
  canvas.height = h
  const ctx = canvas.getContext('2d')
  if (!ctx) {
    close()
    throw new Error('无法创建画布上下文')
  }
  ctx.imageSmoothingQuality = 'high'
  ctx.drawImage(source, 0, 0, w, h)
  close()
  return { canvas, source }
}

export function canvasToBlob(canvas: HTMLCanvasElement, mime = 'image/png', quality?: number): Promise<Blob> {
  return new Promise((resolve, reject) => {
    canvas.toBlob((b) => (b ? resolve(b) : reject(new Error('编码失败（当前环境可能不支持该格式）'))), mime, quality)
  })
}

export async function downloadCanvas(canvas: HTMLCanvasElement, name: string, mime = 'image/png'): Promise<void> {
  const blob = await canvasToBlob(canvas, mime)
  const url = URL.createObjectURL(blob)
  try {
    const a = document.createElement('a')
    a.href = url
    a.download = name
    a.click()
  } finally {
    setTimeout(() => URL.revokeObjectURL(url), 1000)
  }
}

export function downloadBytes(bytes: Uint8Array, name: string, mime: string): void {
  const blob = new Blob([bytes as BlobPart], { type: mime })
  const url = URL.createObjectURL(blob)
  try {
    const a = document.createElement('a')
    a.href = url
    a.download = name
    a.click()
  } finally {
    setTimeout(() => URL.revokeObjectURL(url), 1000)
  }
}

// qr.decode 识别通道（DEV-9 F1）：BarcodeDetector 优先 + jsQR 兜底（动态 import 懒加载）
// 不占 wasm；图片解码用 createImageBitmap；摄像头走 getUserMedia（spec §8.2/#3）

export type DecodeSource = 'detector' | 'jsqr'

export interface DecodeResult {
  text: string
  source: DecodeSource
}

type JsqrModule = { default: (data: Uint8ClampedArray, w: number, h: number) => { data: string } | null }

let jsqrPromise: Promise<JsqrModule> | null = null

function loadJsqr(): Promise<JsqrModule> {
  jsqrPromise ??= import('jsqr') as Promise<JsqrModule>
  return jsqrPromise
}

export function hasBarcodeDetector(): boolean {
  return typeof window !== 'undefined' && 'BarcodeDetector' in window
}

/* 统一入口：把任一图像源画到临时 canvas 再识别 */
async function decodeFromSource(
  src: CanvasImageSource,
  w: number,
  h: number,
): Promise<DecodeResult | null> {
  if (w <= 0 || h <= 0) return null
  const c = document.createElement('canvas')
  c.width = w
  c.height = h
  const ctx = c.getContext('2d', { willReadFrequently: true })
  if (!ctx) throw new Error('无法创建画布上下文')
  ctx.drawImage(src, 0, 0, w, h)

  if (hasBarcodeDetector()) {
    try {
      const detector = new (window as unknown as { BarcodeDetector: new () => { detect(src: CanvasImageSource): Promise<Array<{ rawValue: string }>> } }).BarcodeDetector()
      const codes = await detector.detect(c)
      if (codes.length > 0 && codes[0].rawValue) {
        return { text: codes[0].rawValue, source: 'detector' }
      }
    } catch {
      // detect 失败（格式不支持等）走 jsQR 兜底
    }
  }

  const jsQR = (await loadJsqr()).default
  const img = ctx.getImageData(0, 0, w, h)
  const found = jsQR(img.data, w, h)
  return found?.data ? { text: found.data, source: 'jsqr' } : null
}

export async function decodeBlob(blob: Blob): Promise<DecodeResult | null> {
  const bitmap = await createImageBitmap(blob)
  try {
    return await decodeFromSource(bitmap, bitmap.width, bitmap.height)
  } finally {
    bitmap.close()
  }
}

export function decodeImageElement(img: HTMLImageElement): Promise<DecodeResult | null> {
  return decodeFromSource(img, img.naturalWidth, img.naturalHeight)
}

export async function decodeFrame(video: HTMLVideoElement): Promise<DecodeResult | null> {
  return decodeFromSource(video, video.videoWidth, video.videoHeight)
}

/* 摄像头流管理：成功拿到流返回 stop 函数；错误文案区分权限/设备/上下文 */
export async function openCamera(): Promise<MediaStream> {
  if (typeof navigator === 'undefined' || !navigator.mediaDevices?.getUserMedia) {
    throw new Error('当前环境不支持摄像头（需 https 或 localhost 等安全上下文）')
  }
  try {
    return await navigator.mediaDevices.getUserMedia({
      video: { facingMode: 'environment' },
    })
  } catch (e: unknown) {
    const name = e instanceof Error ? e.name : ''
    if (name === 'NotAllowedError') throw new Error('摄像头权限被拒绝，请在浏览器地址栏允许摄像头访问')
    if (name === 'NotFoundError' || name === 'OverconstrainedError')
      throw new Error('未找到可用摄像头设备')
    throw new Error('摄像头打开失败：' + (e instanceof Error ? e.message : String(e)))
  }
}

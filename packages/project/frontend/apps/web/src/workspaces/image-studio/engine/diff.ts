// image-studio/engine/diff —— 图片对比（DEV-20）
// 两张图逐像素比较：差异像素数与占比、差异高亮图；尺寸不一致时由调用方先把第二张缩放到第一张尺寸

/** 单像素是否算不同：任一通道差值超过 tolerance（默认 0，即完全相同才算相同） */
export function pixelDiffers(a: Uint8ClampedArray, b: Uint8ClampedArray, i: number, tolerance: number): boolean {
  return (
    Math.abs(a[i] - b[i]) > tolerance ||
    Math.abs(a[i + 1] - b[i + 1]) > tolerance ||
    Math.abs(a[i + 2] - b[i + 2]) > tolerance
  )
}

export interface DiffStats {
  /** 判定为不同的像素数 */
  different: number
  total: number
  /** different / total，0–1 */
  ratio: number
}

/** 逐像素统计；两段像素数据长度必须相同（都含 alpha，每像素 4 字节） */
export function diffStats(a: Uint8ClampedArray, b: Uint8ClampedArray, tolerance = 0): DiffStats {
  if (a.length !== b.length || a.length % 4 !== 0) throw new Error('两张图的像素数据长度不一致，无法逐像素比较')
  const total = a.length / 4
  let different = 0
  for (let i = 0; i < a.length; i += 4) {
    if (pixelDiffers(a, b, i, tolerance)) different++
  }
  return { different, total, ratio: total ? different / total : 0 }
}

/** 差异高亮图：以第一张图为底转为灰度，不同的像素涂红；输出为新的 RGBA 缓冲 */
export function renderDiff(a: Uint8ClampedArray, b: Uint8ClampedArray, tolerance = 0): Uint8ClampedArray {
  diffStats(a, b, tolerance)
  const out = new Uint8ClampedArray(a.length)
  for (let i = 0; i < a.length; i += 4) {
    if (pixelDiffers(a, b, i, tolerance)) {
      out[i] = 220
      out[i + 1] = 38
      out[i + 2] = 38
    } else {
      const g = Math.round(0.299 * a[i] + 0.587 * a[i + 1] + 0.114 * a[i + 2])
      out[i] = g
      out[i + 1] = g
      out[i + 2] = g
    }
    out[i + 3] = 255
  }
  return out
}

/** 第二张图缩放到的目标尺寸（= 第一张图尺寸）；返回是否发生了缩放 */
export function diffTargetSize(aW: number, aH: number, bW: number, bH: number): { width: number; height: number; resized: boolean } {
  return { width: aW, height: aH, resized: aW !== bW || aH !== bH }
}

/** 对比参数校验 */
export function checkDiffTolerance(tolerance: number): string | null {
  if (!Number.isInteger(tolerance) || tolerance < 0 || tolerance > 255) return '容差需为 0–255 的整数'
  return null
}

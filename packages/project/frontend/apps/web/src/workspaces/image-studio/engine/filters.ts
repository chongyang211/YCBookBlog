// image-studio/engine/filters —— 像素级滤镜（DEV-17 批次一）
// 九滤镜：亮度/对比度/饱和度/色相/色温/灰度/反相/褐色/模糊
// 线性像素运算合并为单次遍历（固定顺序）；模糊走 ctx.filter（硬件加速），不支持时降级为跳过
// 预览用低清代理（调用方负责 createImageBitmap 降采样），导出按原分辨率重算同一管线

/** 滤镜参数（全部可重置为默认 0） */
export interface FilterParams {
  /** -100..100，0 为原图 */
  brightness: number
  /** -100..100，0 为原图 */
  contrast: number
  /** -100..100，-100 灰、+100 过饱和 */
  saturation: number
  /** -180..180 度 */
  hue: number
  /** -100..100，正=暖（加红减蓝），负=冷 */
  temperature: number
  /** 0..100 灰度强度 */
  grayscale: number
  /** 0..100 反相强度 */
  invert: number
  /** 0..100 褐色（Sepia）强度 */
  sepia: number
  /** 0..20 px 高斯模糊半径（走 ctx.filter，不参与像素遍历） */
  blur: number
  /** 0..100 锐化强度（反锐化掩模，需邻域，单独一趟处理） */
  sharpen: number
}

export function defaultFilters(): FilterParams {
  return {
    brightness: 0,
    contrast: 0,
    saturation: 0,
    hue: 0,
    temperature: 0,
    grayscale: 0,
    sepia: 0,
    invert: 0,
    blur: 0,
    sharpen: 0,
  }
}

export function isFilterNeutral(p: FilterParams): boolean {
  return (
    p.brightness === 0 &&
    p.contrast === 0 &&
    p.saturation === 0 &&
    p.hue === 0 &&
    p.temperature === 0 &&
    p.grayscale === 0 &&
    p.sepia === 0 &&
    p.invert === 0 &&
    p.blur === 0 &&
    p.sharpen === 0
  )
}

function clamp255(v: number): number {
  const c = v < 0 ? 0 : v > 255 ? 255 : v
  return Math.round(c)
}

/* ---- 单像素线性变换（固定顺序：亮度→色温→对比度→饱和度→色相→灰度→褐色→反相） ---- */
export function applyFilterPixel(r: number, g: number, b: number, p: FilterParams): [number, number, number] {
  // 1) 亮度：±100 → ±255 偏移
  if (p.brightness !== 0) {
    const off = (p.brightness / 100) * 127.5
    r += off
    g += off
    b += off
  }
  // 2) 色温：暖加红减蓝、冷反向（幅度约为亮度一半，避免爆通道）
  if (p.temperature !== 0) {
    const t = (p.temperature / 100) * 60
    r += t
    b -= t
  }
  // 3) 对比度：经典公式，-100..100 → -127.5..127.5
  if (p.contrast !== 0) {
    const c = (p.contrast / 100) * 127.5
    const f = (259 * (c + 255)) / (255 * (259 - c))
    r = f * (r - 128) + 128
    g = f * (g - 128) + 128
    b = f * (b - 128) + 128
  }
  // 4) 饱和度：向亮度插值，-100 → 全灰、+100 → 双倍饱和
  if (p.saturation !== 0) {
    const s = 1 + p.saturation / 100
    const y = 0.299 * r + 0.587 * g + 0.114 * b
    r = y + (r - y) * s
    g = y + (g - y) * s
    b = y + (b - y) * s
  }
  // 5) 色相旋转：SVG feColorMatrix hueRotate 标准矩阵
  if (p.hue !== 0) {
    const rad = (p.hue * Math.PI) / 180
    const cos = Math.cos(rad)
    const sin = Math.sin(rad)
    const nr = r * (0.213 + cos * 0.787 - sin * 0.213) + g * (0.715 - cos * 0.715 - sin * 0.715) + b * (0.072 - cos * 0.072 + sin * 0.928)
    const ng = r * (0.213 - cos * 0.213 + sin * 0.143) + g * (0.715 + cos * 0.285 + sin * 0.14) + b * (0.072 - cos * 0.072 - sin * 0.283)
    const nb = r * (0.213 - cos * 0.213 - sin * 0.787) + g * (0.715 - cos * 0.715 + sin * 0.715) + b * (0.072 + cos * 0.928 + sin * 0.072)
    r = nr
    g = ng
    b = nb
  }
  // 6) 灰度：按强度向 Rec.601 亮度插值
  if (p.grayscale > 0) {
    const a = Math.min(1, p.grayscale / 100)
    const y = 0.299 * r + 0.587 * g + 0.114 * b
    r += (y - r) * a
    g += (y - g) * a
    b += (y - b) * a
  }
  // 7) 褐色（Sepia）：标准 sepia 矩阵按强度插值
  if (p.sepia > 0) {
    const a = Math.min(1, p.sepia / 100)
    const sr = 0.393 * r + 0.769 * g + 0.189 * b
    const sg = 0.349 * r + 0.686 * g + 0.168 * b
    const sb = 0.272 * r + 0.534 * g + 0.131 * b
    r += (sr - r) * a
    g += (sg - g) * a
    b += (sb - b) * a
  }
  // 8) 反相：按强度插值
  if (p.invert > 0) {
    const a = Math.min(1, p.invert / 100)
    r += (255 - 2 * r) * a
    g += (255 - 2 * g) * a
    b += (255 - 2 * b) * a
  }
  return [clamp255(r), clamp255(g), clamp255(b)]
}

/* ---- RGBA 缓冲整体变换（原地） ---- */
export function applyFilterPixels(data: Uint8ClampedArray, p: FilterParams): void {
  for (let i = 0; i < data.length; i += 4) {
    const [r, g, b] = applyFilterPixel(data[i], data[i + 1], data[i + 2], p)
    data[i] = r
    data[i + 1] = g
    data[i + 2] = b
  }
}

/* ---- 锐化（DEV-20）：反锐化掩模 out = in + amount × (in − 3×3 均值)，alpha 不动；amount=0 直接返回 ---- */
export function applySharpen(data: Uint8ClampedArray, width: number, height: number, amount: number): void {
  if (amount <= 0 || width < 1 || height < 1) return
  const k = (Math.min(100, amount) / 100) * 1.5
  const src = new Uint8ClampedArray(data)
  for (let y = 0; y < height; y++) {
    for (let x = 0; x < width; x++) {
      const i = (y * width + x) * 4
      for (let c = 0; c < 3; c++) {
        let sum = 0
        let n = 0
        for (let dy = -1; dy <= 1; dy++) {
          const yy = y + dy
          if (yy < 0 || yy >= height) continue
          for (let dx = -1; dx <= 1; dx++) {
            const xx = x + dx
            if (xx < 0 || xx >= width) continue
            sum += src[(yy * width + xx) * 4 + c]
            n++
          }
        }
        data[i + c] = src[i + c] + k * (src[i + c] - sum / n)
      }
    }
  }
}

/* ---- 模糊的 CSS filter 串（ctx.filter 用；不支持 filter 的环境返回空串） ---- */
export function blurFilterCss(p: FilterParams): string {
  if (p.blur <= 0) return ''
  return `blur(${p.blur}px)`
}

/* ---- 预览代理目标尺寸：长边压到 ≤ maxEdge（0 表示无需缩放） ---- */
export function proxySize(w: number, h: number, maxEdge = 1024): { width: number; height: number } {
  const long = Math.max(w, h)
  if (long <= maxEdge || long <= 0) return { width: w, height: h }
  const scale = maxEdge / long
  return { width: Math.max(1, Math.round(w * scale)), height: Math.max(1, Math.round(h * scale)) }
}

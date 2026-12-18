// image-studio/engine/palette —— 主色提取与点取色（DEV-17 批次一）
// 直方图量化：RGB 各取高 5 位 → 32768 桶 → 计数 top-K → 近色合并（欧氏距离阈值）
// HEX/RGB/HSL 口径与核心 calc.color 一致（标准换算，单测对拍已知值）

export interface PaletteColor {
  r: number
  g: number
  b: number
  /** 占比 0..100（按合并后桶计数） */
  ratio: number
  hex: string
  hsl: { h: number; s: number; l: number }
}

/** 默认主色数量（5–8 区间中值） */
export const PALETTE_DEFAULT_K = 6
export const PALETTE_MAX_K = 8
export const PALETTE_MIN_K = 5

/** 近色合并阈值（RGB 欧氏距离，0..441） */
export const PALETTE_MERGE_DISTANCE = 32

/* ---- RGB → HEX（#RRGGBB） ---- */
export function rgbToHex(r: number, g: number, b: number): string {
  const h = (v: number) => Math.round(Math.min(255, Math.max(0, v))).toString(16).padStart(2, '0')
  return `#${h(r)}${h(g)}${h(b)}`
}

/* ---- RGB → HSL（h 0..360，s/l 0..100，四舍五入到 1 位小数） ---- */
export function rgbToHsl(r: number, g: number, b: number): { h: number; s: number; l: number } {
  const rn = r / 255
  const gn = g / 255
  const bn = b / 255
  const max = Math.max(rn, gn, bn)
  const min = Math.min(rn, gn, bn)
  const l = (max + min) / 2
  let h = 0
  let s = 0
  if (max !== min) {
    const d = max - min
    s = l > 0.5 ? d / (2 - max - min) : d / (max + min)
    if (max === rn) h = ((gn - bn) / d + (gn < bn ? 6 : 0)) * 60
    else if (max === gn) h = ((bn - rn) / d + 2) * 60
    else h = ((rn - gn) / d + 4) * 60
  }
  const round1 = (v: number) => Math.round(v * 10) / 10
  return { h: round1(h), s: round1(s * 100), l: round1(l * 100) }
}

function toColor(r: number, g: number, b: number, count: number, total: number): PaletteColor {
  return {
    r: Math.round(r),
    g: Math.round(g),
    b: Math.round(b),
    ratio: total > 0 ? Math.round((count / total) * 1000) / 10 : 0,
    hex: rgbToHex(r, g, b),
    hsl: rgbToHsl(Math.round(r), Math.round(g), Math.round(b)),
  }
}

/** 跳过几乎全透明像素（alpha < 16） */
const ALPHA_SKIP_BELOW = 16

/* ---- 直方图量化：RGBA 缓冲 → top-K 主色（近色合并后可能少于 K） ---- */
export function extractPalette(data: Uint8ClampedArray, k: number = PALETTE_DEFAULT_K): PaletteColor[] {
  const kk = Math.min(PALETTE_MAX_K, Math.max(PALETTE_MIN_K, Math.round(k)))
  // 32768 桶：R 高 5 位 | G 高 5 位 << 5 | B 高 5 位 << 10
  const buckets = new Uint32Array(32768)
  const sums = new Float64Array(32768 * 3)
  let total = 0
  for (let i = 0; i < data.length; i += 4) {
    if (data[i + 3] < ALPHA_SKIP_BELOW) continue
    const r = data[i]
    const g = data[i + 1]
    const b = data[i + 2]
    const key = ((r >> 3) << 10) | ((g >> 3) << 5) | (b >> 3)
    buckets[key]++
    sums[key * 3] += r
    sums[key * 3 + 1] += g
    sums[key * 3 + 2] += b
    total++
  }
  if (total === 0) return []
  // 取计数 top-K 桶（部分选择：K 通常远小于桶数，用选择法扫 K 轮）
  const picked: number[] = []
  for (let n = 0; n < kk; n++) {
    let best = -1
    let bestCount = 0
    for (let key = 0; key < 32768; key++) {
      if (picked.includes(key)) continue
      if (buckets[key] > bestCount) {
        bestCount = buckets[key]
        best = key
      }
    }
    if (best < 0 || bestCount === 0) break
    picked.push(best)
  }
  // 桶均值 → 近色合并（贪心：按计数降序，逐个并入已保留集合的近邻）
  const merged: Array<{ r: number; g: number; b: number; count: number }> = []
  const order = [...picked].sort((a, b) => buckets[b] - buckets[a])
  for (const key of order) {
    const c = buckets[key]
    if (c === 0) continue
    const r = sums[key * 3] / c
    const g = sums[key * 3 + 1] / c
    const b = sums[key * 3 + 2] / c
    const near = merged.find((m) => (m.r - r) ** 2 + (m.g - g) ** 2 + (m.b - b) ** 2 <= PALETTE_MERGE_DISTANCE ** 2)
    if (near) {
      // 加权并入
      const t = near.count + c
      near.r = (near.r * near.count + r * c) / t
      near.g = (near.g * near.count + g * c) / t
      near.b = (near.b * near.count + b * c) / t
      near.count = t
    } else {
      merged.push({ r, g, b, count: c })
    }
  }
  return merged
    .sort((a, b) => b.count - a.count)
    .map((m) => toColor(m.r, m.g, m.b, m.count, total))
}

/* ---- 点取色：RGBA 缓冲 + 画布坐标 → 像素颜色（越界返回 null） ---- */
export function pickColorAt(data: Uint8ClampedArray, width: number, height: number, x: number, y: number): { r: number; g: number; b: number; a: number } | null {
  const px = Math.round(x)
  const py = Math.round(y)
  if (px < 0 || py < 0 || px >= width || py >= height || width <= 0) return null
  const i = (py * width + px) * 4
  return { r: data[i], g: data[i + 1], b: data[i + 2], a: data[i + 3] }
}

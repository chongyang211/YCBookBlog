// qr-studio 样式渲染纯函数（DEV-9 F1）：矩阵 → 绘制数据；canvas 绘制与 SVG 字符串共用几何口径
// 矩阵由核心 qrcodegen 产出；样式只改渲染层，不影响矩阵（spec §3.2）

export type DotStyle = 'square' | 'dot' | 'rounded'
export type FinderStyle = 'square' | 'circle' | 'rounded'

export interface QrStyle {
  fg: string
  bg: string
  dotStyle: DotStyle
  finderStyle: FinderStyle
  margin: number
}

export const DEFAULT_STYLE: QrStyle = {
  fg: '#000000',
  bg: '#ffffff',
  dotStyle: 'square',
  finderStyle: 'square',
  margin: 2,
}

export interface FinderPos {
  x: number
  y: number
}

/* 三个定位图案左上角（7×7）：左上 / 右上 / 左下 */
export function findersOf(size: number): FinderPos[] {
  return [
    { x: 0, y: 0 },
    { x: size - 7, y: 0 },
    { x: 0, y: size - 7 },
  ]
}

export function isFinderModule(x: number, y: number, size: number): boolean {
  if (size < 21) return false
  return findersOf(size).some(
    (f) => x >= f.x && x < f.x + 7 && y >= f.y && y < f.y + 7,
  )
}

/* 数据模块坐标（排除三个 finder 区域） */
export function collectDots(modules: string, size: number): Array<[number, number]> {
  const out: Array<[number, number]> = []
  for (let y = 0; y < size; y++) {
    for (let x = 0; x < size; x++) {
      if (modules[y * size + x] === '1' && !isFinderModule(x, y, size)) out.push([x, y])
    }
  }
  return out
}

export interface DrawOpts {
  modules: string
  size: number
  scale: number
  style: QrStyle
  logo?: string | null
  logoRatio?: number
}

/* ---- canvas 绘制（QrCanvas.vue 与 PNG 导出共用） ---- */

function roundedRectPath(
  ctx: CanvasRenderingContext2D,
  x: number,
  y: number,
  w: number,
  h: number,
  r: number,
): void {
  const rr = Math.min(r, w / 2, h / 2)
  ctx.beginPath()
  ctx.moveTo(x + rr, y)
  ctx.arcTo(x + w, y, x + w, y + h, rr)
  ctx.arcTo(x + w, y + h, x, y + h, rr)
  ctx.arcTo(x, y + h, x, y, rr)
  ctx.arcTo(x, y, x + w, y, rr)
  ctx.closePath()
}

function drawFinder(
  ctx: CanvasRenderingContext2D,
  f: FinderPos,
  scale: number,
  style: QrStyle,
): void {
  const x = (f.x + style.margin) * scale
  const y = (f.y + style.margin) * scale
  const s = scale * 7
  if (style.finderStyle === 'circle') {
    const cx = x + s / 2
    const cy = y + s / 2
    ctx.fillStyle = style.fg
    ctx.beginPath()
    ctx.arc(cx, cy, 3.5 * scale, 0, Math.PI * 2)
    ctx.fill()
    ctx.fillStyle = style.bg
    ctx.beginPath()
    ctx.arc(cx, cy, 2.5 * scale, 0, Math.PI * 2)
    ctx.fill()
    ctx.fillStyle = style.fg
    ctx.beginPath()
    ctx.arc(cx, cy, 1.5 * scale, 0, Math.PI * 2)
    ctx.fill()
  } else {
    // rounded：外环圆角矩形 + 中心圆角块（square 不走本函数，由调用方逐格绘制）
    ctx.fillStyle = style.fg
    roundedRectPath(ctx, x, y, s, s, 2 * scale)
    ctx.fill()
    ctx.fillStyle = style.bg
    roundedRectPath(ctx, x + scale, y + scale, 5 * scale, 5 * scale, 1.5 * scale)
    ctx.fill()
    ctx.fillStyle = style.fg
    roundedRectPath(ctx, x + 2 * scale, y + 2 * scale, 3 * scale, 3 * scale, scale)
    ctx.fill()
  }
}

export function drawQrCanvas(ctx: CanvasRenderingContext2D, opts: DrawOpts): void {
  const { modules, size, scale, style } = opts
  const total = (size + style.margin * 2) * scale
  ctx.fillStyle = style.bg
  ctx.fillRect(0, 0, total, total)

  // finder：square 走逐格（矩阵原样），其余独立几何
  for (const f of findersOf(size)) {
    if (style.finderStyle === 'square') {
      for (let dy = 0; dy < 7; dy++) {
        for (let dx = 0; dx < 7; dx++) {
          if (modules[(f.y + dy) * size + (f.x + dx)] === '1') {
            ctx.fillStyle = style.fg
            ctx.fillRect(
              (f.x + dx + style.margin) * scale,
              (f.y + dy + style.margin) * scale,
              scale,
              scale,
            )
          }
        }
      }
    } else {
      drawFinder(ctx, f, scale, style)
    }
  }

  ctx.fillStyle = style.fg
  for (const [x, y] of collectDots(modules, size)) {
    const px = (x + style.margin) * scale
    const py = (y + style.margin) * scale
    if (style.dotStyle === 'dot') {
      ctx.beginPath()
      ctx.arc(px + scale / 2, py + scale / 2, scale * 0.45, 0, Math.PI * 2)
      ctx.fill()
    } else if (style.dotStyle === 'rounded') {
      roundedRectPath(ctx, px, py, scale, scale, scale * 0.3)
      ctx.fill()
    } else {
      ctx.fillRect(px, py, scale, scale)
    }
  }

  // Logo 仅 canvas/PNG：居中 + 静区白底
  const ratio = opts.logoRatio ?? 0.22
  if (opts.logo && ratio > 0) {
    const img = new Image()
    img.src = opts.logo
    // 同步绘制要求 img 已解码（调用方通过 drawQrCanvasAsync 预加载 logo）
    if (img.complete && img.naturalWidth > 0) {
      drawLogo(ctx, img, total, ratio)
    }
  }
}

function drawLogo(
  ctx: CanvasRenderingContext2D,
  img: HTMLImageElement,
  total: number,
  ratio: number,
): void {
  const lw = total * ratio
  const pad = lw * 0.12
  ctx.fillStyle = '#ffffff'
  ctx.fillRect((total - lw) / 2 - pad, (total - lw) / 2 - pad, lw + pad * 2, lw + pad * 2)
  ctx.drawImage(img, (total - lw) / 2, (total - lw) / 2, lw, lw)
}

/* 预加载 logo 后再绘制（PNG 导出路径用） */
export function drawQrCanvasAsync(ctx: CanvasRenderingContext2D, opts: DrawOpts): Promise<void> {
  const ratio = opts.logoRatio ?? 0.22
  const logo = opts.logo
  if (!logo || ratio <= 0) {
    drawQrCanvas(ctx, opts)
    return Promise.resolve()
  }
  return new Promise((resolve) => {
    const img = new Image()
    img.onload = () => {
      drawQrCanvas(ctx, opts)
      const total = (opts.size + (opts.style.margin ?? 2) * 2) * opts.scale
      drawLogo(ctx, img, total, ratio)
      resolve()
    }
    img.onerror = () => {
      drawQrCanvas(ctx, opts)
      resolve()
    }
    img.src = logo
  })
}

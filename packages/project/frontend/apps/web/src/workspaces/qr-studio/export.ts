// qr-studio 导出（DEV-9 F1）：SVG 字符串（矢量，含样式不含位图 Logo）与 PNG（canvas，可含 Logo）
import { collectDots, drawQrCanvasAsync, findersOf, type DrawOpts } from './render'

/* SVG 路径工具（与 canvas 几何口径一致） */
function svgCircle(cx: number, cy: number, r: number, fill: string): string {
  return `<circle cx="${cx}" cy="${cy}" r="${r}" fill="${fill}"/>`
}

function svgRoundedRect(
  x: number,
  y: number,
  w: number,
  h: number,
  r: number,
  fill: string,
): string {
  const rr = Math.min(r, w / 2, h / 2)
  return `<rect x="${x}" y="${y}" width="${w}" height="${h}" rx="${rr}" fill="${fill}"/>`
}

export function svgString(opts: Omit<DrawOpts, 'logo' | 'logoRatio'>): string {
  const { modules, size, scale, style } = opts
  const total = (size + style.margin * 2) * scale
  const parts: string[] = [
    `<svg xmlns="http://www.w3.org/2000/svg" width="${total}" height="${total}" viewBox="0 0 ${total} ${total}">`,
  ]
  parts.push(`<rect width="${total}" height="${total}" fill="${style.bg}"/>`)

  // finder：square 逐格（矩阵原样），其余几何绘制
  for (const f of findersOf(size)) {
    const x = (f.x + style.margin) * scale
    const y = (f.y + style.margin) * scale
    const s = scale * 7
    if (style.finderStyle === 'square') {
      for (let dy = 0; dy < 7; dy++) {
        for (let dx = 0; dx < 7; dx++) {
          if (modules[(f.y + dy) * size + (f.x + dx)] === '1') {
            parts.push(
              `<rect x="${x + dx * scale}" y="${y + dy * scale}" width="${scale}" height="${scale}" fill="${style.fg}"/>`,
            )
          }
        }
      }
    } else if (style.finderStyle === 'circle') {
      const cx = x + s / 2
      const cy = y + s / 2
      parts.push(svgCircle(cx, cy, 3.5 * scale, style.fg))
      parts.push(svgCircle(cx, cy, 2.5 * scale, style.bg))
      parts.push(svgCircle(cx, cy, 1.5 * scale, style.fg))
    } else {
      parts.push(svgRoundedRect(x, y, s, s, 2 * scale, style.fg))
      parts.push(svgRoundedRect(x + scale, y + scale, 5 * scale, 5 * scale, 1.5 * scale, style.bg))
      parts.push(svgRoundedRect(x + 2 * scale, y + 2 * scale, 3 * scale, 3 * scale, scale, style.fg))
    }
  }

  for (const [x, y] of collectDots(modules, size)) {
    const px = (x + style.margin) * scale
    const py = (y + style.margin) * scale
    if (style.dotStyle === 'dot') {
      parts.push(svgCircle(px + scale / 2, py + scale / 2, scale * 0.45, style.fg))
    } else if (style.dotStyle === 'rounded') {
      parts.push(svgRoundedRect(px, py, scale, scale, scale * 0.3, style.fg))
    } else {
      parts.push(`<rect x="${px}" y="${py}" width="${scale}" height="${scale}" fill="${style.fg}"/>`)
    }
  }

  parts.push('<!-- 位图 Logo 不入矢量格式；带 Logo 导出请使用 PNG -->')
  parts.push('</svg>')
  return parts.join('\n')
}

/* 离屏 canvas 渲染（PNG 导出用）：scale 按目标像素重推，逐模块对齐不拉伸 */
export async function renderToCanvas(
  opts: DrawOpts,
  targetPixels: number,
): Promise<HTMLCanvasElement> {
  const units = opts.size + opts.style.margin * 2
  const c = document.createElement('canvas')
  c.width = targetPixels
  c.height = targetPixels
  const ctx = c.getContext('2d')
  if (!ctx) throw new Error('无法创建画布上下文')
  await drawQrCanvasAsync(ctx, { ...opts, scale: targetPixels / units })
  return c
}

export async function pngBlob(opts: DrawOpts, targetPixels: number): Promise<Blob> {
  const c = await renderToCanvas(opts, targetPixels)
  return new Promise<Blob>((resolve, reject) => {
    c.toBlob((b) => (b ? resolve(b) : reject(new Error('PNG 编码失败'))), 'image/png')
  })
}

export function downloadBlob(blob: Blob, filename: string): void {
  const url = URL.createObjectURL(blob)
  const a = document.createElement('a')
  a.href = url
  a.download = filename
  a.click()
  setTimeout(() => URL.revokeObjectURL(url), 1000)
}

export function downloadSvg(svg: string, filename: string): void {
  downloadBlob(new Blob([svg], { type: 'image/svg+xml' }), filename)
}

/* 复制 PNG 到剪贴板；能力不支持或失败时降级下载 */
export async function copyOrDownloadPng(opts: DrawOpts, targetPixels: number, fallbackName: string): Promise<string> {
  const blob = await pngBlob(opts, targetPixels)
  try {
    if (typeof ClipboardItem !== 'undefined' && navigator.clipboard?.write) {
      await navigator.clipboard.write([new ClipboardItem({ 'image/png': blob })])
      return '已复制到剪贴板'
    }
  } catch {
    // 剪贴板写入失败降级下载
  }
  downloadBlob(blob, fallbackName)
  return '剪贴板不可用，已改为下载 PNG'
}

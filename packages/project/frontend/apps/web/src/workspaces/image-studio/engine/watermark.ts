// image-studio/engine/watermark —— 文字/图片水印（DEV-17 批次一）
// 九宫格锚点定位 + 偏移像素 + 全局透明度 + 旋转 + 平铺；坐标换算为纯函数可测
// Logo 来源为用户本地选择的 PNG（透明支持），不提供内置素材（版权口径，DEV-17 Q8）

export type NineGrid = 'top-left' | 'top-center' | 'top-right' | 'middle-left' | 'center' | 'middle-right' | 'bottom-left' | 'bottom-center' | 'bottom-right'

export interface WatermarkTextParams {
  text: string
  /** CSS 字号 px（例如 32） */
  fontSize: number
  color: string
  /** 描边颜色（空串=不描边） */
  strokeColor: string
  /** 描边宽度 px */
  strokeWidth: number
  /** 阴影颜色（空串=无阴影） */
  shadowColor: string
  shadowBlur: number
}

export interface WatermarkCommonParams {
  grid: NineGrid
  /** 相对锚点的偏移 px（右/下为正） */
  offsetX: number
  offsetY: number
  /** 0..100 全局不透明度 */
  opacity: number
  /** 旋转角度（度，顺时针） */
  rotation: number
  /** 四周安全边距 px */
  margin: number
  /** 平铺：0=不平铺；>0 时为平铺间距 px（X/Y 同距） */
  tileSpacing: number
}

/* ---- 九宫格基准点（考虑边距） ---- */
function gridBase(grid: NineGrid, imgW: number, imgH: number, margin: number): { bx: number; by: number } {
  const innerW = Math.max(0, imgW - margin * 2)
  const innerH = Math.max(0, imgH - margin * 2)
  const col = grid.endsWith('left') ? 0 : grid.endsWith('right') ? 2 : 1
  const row = grid.startsWith('top') ? 0 : grid.startsWith('bottom') ? 2 : 1
  return {
    bx: margin + (innerW * col) / 2,
    by: margin + (innerH * row) / 2,
  }
}

/* ---- 九宫格 + 偏移 → 水印左上角坐标（水印尺寸 wmW×wmH） ---- */
export function anchorPosition(
  grid: NineGrid,
  imgW: number,
  imgH: number,
  wmW: number,
  wmH: number,
  offsetX: number,
  offsetY: number,
  margin: number,
): { x: number; y: number } {
  const { bx, by } = gridBase(grid, imgW, imgH, margin)
  const alignX = grid.endsWith('left') ? 0 : grid.endsWith('right') ? -wmW : -wmW / 2
  const alignY = grid.startsWith('top') ? 0 : grid.startsWith('bottom') ? -wmH : -wmH / 2
  // 边界钳制：始终留在画面内
  const x = Math.min(Math.max(0, bx + alignX + offsetX), Math.max(0, imgW - wmW))
  const y = Math.min(Math.max(0, by + alignY + offsetY), Math.max(0, imgH - wmH))
  return { x: Math.round(x), y: Math.round(y) }
}

/* ---- 平铺布局：返回全部水印左上角坐标（含首格，间距从首格右下起算） ---- */
export function tilePositions(
  imgW: number,
  imgH: number,
  wmW: number,
  wmH: number,
  spacing: number,
  margin: number,
): Array<{ x: number; y: number }> {
  const stepX = wmW + Math.max(0, spacing)
  const stepY = wmH + Math.max(0, spacing)
  const maxX = imgW - margin
  const maxY = imgH - margin
  const out: Array<{ x: number; y: number }> = []
  for (let y = margin; y + wmH <= maxY + 1 && y <= maxY; y += stepY) {
    for (let x = margin; x + wmW <= maxX + 1 && x <= maxX; x += stepX) {
      out.push({ x: Math.round(x), y: Math.round(y) })
      if (stepX <= 0) break
    }
    if (stepY <= 0) break
  }
  return out.length > 0 ? out : [{ x: Math.round(margin), y: Math.round(margin) }]
}

/* ---- 测量文字水印尺寸（需要 canvas 上下文；jsdom 下返回估算值） ---- */
export function measureTextSize(
  ctx: CanvasRenderingContext2D | null,
  p: WatermarkTextParams,
): { width: number; height: number } {
  const height = Math.ceil(p.fontSize * 1.2)
  if (!ctx) {
    // 粗估：每字符 0.62em（中英文混排折中），仅用于无上下文环境不崩
    return { width: Math.ceil(p.text.length * p.fontSize * 0.62), height }
  }
  ctx.font = `${p.fontSize}px sans-serif`
  return { width: Math.ceil(ctx.measureText(p.text).width), height }
}

/* ---- 绘制一次水印（单实例，坐标由调用方决定） ---- */
function drawOne(
  ctx: CanvasRenderingContext2D,
  x: number,
  y: number,
  w: number,
  h: number,
  rotation: number,
  opacity: number,
  paint: () => void,
): void {
  ctx.save()
  ctx.globalAlpha = Math.min(1, Math.max(0, opacity / 100))
  if (rotation !== 0) {
    ctx.translate(x + w / 2, y + h / 2)
    ctx.rotate((rotation * Math.PI) / 180)
    ctx.translate(-(x + w / 2), -(y + h / 2))
  }
  paint()
  ctx.restore()
}

/* ---- 把文字/Logo 水印画到目标画布（九宫格或平铺） ---- */
export function drawWatermark(
  canvas: HTMLCanvasElement,
  text: WatermarkTextParams | null,
  logo: HTMLImageElement | null,
  common: WatermarkCommonParams,
): void {
  const ctx = canvas.getContext('2d')
  if (!ctx) throw new Error('无法创建画布上下文')
  if (!text && !logo) return
  const wmW = logo ? logo.naturalWidth || logo.width : measureTextSize(ctx, text!).width
  const wmH = logo ? logo.naturalHeight || logo.height : measureTextSize(ctx, text!).height
  const positions =
    common.tileSpacing > 0
      ? tilePositions(canvas.width, canvas.height, wmW, wmH, common.tileSpacing, common.margin)
      : [anchorPosition(common.grid, canvas.width, canvas.height, wmW, wmH, common.offsetX, common.offsetY, common.margin)]
  for (const pos of positions) {
    drawOne(ctx, pos.x, pos.y, wmW, wmH, common.rotation, common.opacity, () => {
      if (text) {
        ctx.font = `${text.fontSize}px sans-serif`
        ctx.textBaseline = 'top'
        if (text.shadowColor) {
          ctx.shadowColor = text.shadowColor
          ctx.shadowBlur = text.shadowBlur
        }
        if (text.strokeColor && text.strokeWidth > 0) {
          ctx.lineWidth = text.strokeWidth
          ctx.strokeStyle = text.strokeColor
          ctx.strokeText(text.text, pos.x, pos.y)
        }
        ctx.fillStyle = text.color
        ctx.fillText(text.text, pos.x, pos.y)
      } else if (logo) {
        ctx.drawImage(logo, pos.x, pos.y, wmW, wmH)
      }
    })
  }
}

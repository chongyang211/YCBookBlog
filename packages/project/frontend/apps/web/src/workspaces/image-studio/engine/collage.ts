// image-studio/engine/collage —— 拼图/长图（DEV-17 批次一）
// 横向/纵向拼接：对齐（主轴外）/间距/圆角/背景色；布局计算为纯函数
// 上限：拼接总像素 ≤ 8000 万（约 1GB 位图，DEV-17 Q5）

export type CollageOrientation = 'horizontal' | 'vertical'
export type CollageAlign = 'start' | 'center' | 'end'

export interface CollageItem {
  width: number
  height: number
}

export interface CollageLayoutResult {
  totalWidth: number
  totalHeight: number
  /** 每项在画布中的左上角位置（含间距与对齐） */
  positions: Array<{ x: number; y: number }>
}

/** 拼接总像素上限（8000 万） */
export const COLLAGE_MAX_PIXELS = 80_000_000

/** 段数上限（防误传大批量） */
export const COLLAGE_MAX_ITEMS = 50

/** 计算拼接布局：总尺寸 = 各段主轴和 + (n-1)*gap；交叉轴按对齐方式定位 */
export function collageLayout(
  orientation: CollageOrientation,
  items: CollageItem[],
  gap: number,
  align: CollageAlign,
): CollageLayoutResult {
  if (items.length === 0) throw new Error('至少需要一张图片')
  if (items.length > COLLAGE_MAX_ITEMS) throw new Error(`拼接段数超过上限（${COLLAGE_MAX_ITEMS}）`)
  const g = Math.max(0, Math.round(gap))
  const crossMax = Math.max(...items.map((it) => (orientation === 'horizontal' ? it.height : it.width)))
  const totalMain = items.reduce((s, it) => s + (orientation === 'horizontal' ? Math.max(1, it.width) : Math.max(1, it.height)), 0) + g * (items.length - 1)
  const totalWidth = orientation === 'horizontal' ? totalMain : Math.max(1, crossMax)
  const totalHeight = orientation === 'horizontal' ? Math.max(1, crossMax) : totalMain
  const positions: Array<{ x: number; y: number }> = []
  let cursor = 0
  for (const it of items) {
    const w = orientation === 'horizontal' ? Math.max(1, it.width) : Math.max(1, it.width)
    const h = orientation === 'horizontal' ? Math.max(1, it.height) : Math.max(1, it.height)
    const crossSize = orientation === 'horizontal' ? h : w
    const slack = Math.max(0, (orientation === 'horizontal' ? totalHeight : totalWidth) - crossSize)
    const crossPos = align === 'start' ? 0 : align === 'center' ? Math.round(slack / 2) : slack
    if (orientation === 'horizontal') {
      positions.push({ x: cursor, y: crossPos })
      cursor += w + g
    } else {
      positions.push({ x: crossPos, y: cursor })
      cursor += h + g
    }
  }
  return { totalWidth, totalHeight, positions }
}

/** 上限校验：总像素 ≤ 8000 万 */
export function checkCollageCap(totalWidth: number, totalHeight: number): void {
  if (totalWidth * totalHeight > COLLAGE_MAX_PIXELS) {
    throw new Error(`拼接结果 ${totalWidth}×${totalHeight} 超过总像素上限（8000 万），请缩小分段或减少间距`)
  }
}

/** 圆角裁剪路径（画到 ctx；半径钳制到短边一半） */
export function roundedClip(ctx: CanvasRenderingContext2D, x: number, y: number, w: number, h: number, radius: number): void {
  const r = Math.max(0, Math.min(radius, Math.min(w, h) / 2))
  ctx.beginPath()
  ctx.moveTo(x + r, y)
  ctx.arcTo(x + w, y, x + w, y + h, r)
  ctx.arcTo(x + w, y + h, x, y + h, r)
  ctx.arcTo(x, y + h, x, y, r)
  ctx.arcTo(x, y, x + w, y, r)
  ctx.closePath()
}

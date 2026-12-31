// image-studio/engine/gridCollage —— 九宫格拼图（spec-0-project-media-studio-enhancement FR-1）
// 多张图合成 N×M 网格大图：每张居中裁方 → 统一目标边长（取输入裁方尺寸的中位数）→ 网格排布
// 纯函数层；上限沿用 collage 的 8000 万总像素口径
import { COLLAGE_MAX_PIXELS } from './collage'

/** 网格块数上限（与切图 SPLIT_MAX_CELLS 同口径） */
export const GRID_COLLAGE_MAX_CELLS = 100

export interface SizeInput {
  width: number
  height: number
}

export interface CropRect {
  x: number
  y: number
  size: number
}

/** 居中裁方：给定原始宽高，返回源图上的正方形裁切矩形（纯函数） */
export function centerCropRect(width: number, height: number): CropRect {
  if (width < 1 || height < 1) throw new Error('图片尺寸无效')
  const size = Math.min(width, height)
  return { x: Math.floor((width - size) / 2), y: Math.floor((height - size) / 2), size }
}

export interface GridCollagePlacement {
  /** 输入序号（0 起，按传入顺序对应格子：左上到右下） */
  index: number
  /** 输出画布上的目标矩形（左上角 + 边长） */
  x: number
  y: number
  size: number
  /** 源图上的居中裁方矩形 */
  crop: CropRect
}

export interface GridCollageLayout {
  /** 统一目标边长（输入裁方尺寸的中位数） */
  cellSize: number
  width: number
  height: number
  cols: number
  rows: number
  /** 仅含实际有图的格子（不足时其余格留白） */
  placements: GridCollagePlacement[]
}

/** 中位数（偶数个取中间两值平均后向下取整），下限 1 */
export function medianSize(sizes: number[]): number {
  if (sizes.length === 0) return 1
  const s = [...sizes].sort((a, b) => a - b)
  const mid = Math.floor(s.length / 2)
  const m = s.length % 2 === 1 ? s[mid] : Math.floor((s[mid - 1] + s[mid]) / 2)
  return Math.max(1, m)
}

/**
 * 网格拼图布局（纯函数）：
 *   - 格子统一边长 = 各输入图居中裁方边长的中位数（预览直观，尺寸折中）
 *   - 输入按顺序填充格子（左上到右下）；多于 cols*rows 的输入被忽略（UI 层提示）
 *   - 不足的格子留白（不生成 placement，输出画布保留空格）
 */
export function gridCollageLayout(
  sizes: SizeInput[],
  cols: number,
  rows: number,
  gap = 0,
): GridCollageLayout {
  if (!Number.isInteger(cols) || !Number.isInteger(rows) || cols < 1 || rows < 1) {
    throw new Error('行列数必须为正整数')
  }
  if (cols * rows > GRID_COLLAGE_MAX_CELLS) {
    throw new Error(`网格块数超过上限（${GRID_COLLAGE_MAX_CELLS}）`)
  }
  const g = Math.max(0, Math.round(gap))
  const usable = Math.min(sizes.length, cols * rows)
  const crops = sizes.slice(0, usable).map((s) => centerCropRect(s.width, s.height))
  const cellSize = medianSize(crops.map((c) => c.size))
  const placements: GridCollagePlacement[] = crops.map((crop, i) => ({
    index: i,
    x: (i % cols) * (cellSize + g),
    y: Math.floor(i / cols) * (cellSize + g),
    size: cellSize,
    crop,
  }))
  const width = cols * cellSize + (cols - 1) * g
  const height = rows * cellSize + (rows - 1) * g
  return { cellSize, width, height, cols, rows, placements }
}

/** 上限校验：输出总像素 ≤ 8000 万（与拼图长图同口径） */
export function checkGridCollageCap(width: number, height: number): void {
  if (width * height > COLLAGE_MAX_PIXELS) {
    throw new Error(`拼图结果 ${width}×${height} 超过总像素上限（8000 万），请缩小图片或减少行列数`)
  }
}

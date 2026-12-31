// image-studio/engine/split —— 九宫格切图（DEV-17 批次一）
// N×M 等分或自定义边距切图；命名 name_1_1.png（行_列，从 1 起）；批量导出或 zip
// 上限：单边 ≤ 10000px、块数 ≤ 100（DEV-17 Q5）

export interface SplitCell {
  /** 源图上的像素矩形 */
  x: number
  y: number
  width: number
  height: number
  /** 行号（从 1 起） */
  row: number
  /** 列号（从 1 起） */
  col: number
  /** 输出文件名（不含扩展）：{base}_{row}_{col} */
  name: string
}

/** 单边像素上限 */
export const SPLIT_MAX_EDGE = 10_000
/** 块数上限（行×列） */
export const SPLIT_MAX_CELLS = 100

/** 输出名：base_1_1.png */
export function splitCellName(base: string, row: number, col: number): string {
  return `${base}_${row}_${col}.png`
}

/** 网格切图矩形计算（纯函数）
 * @param inset 每块四边内缩 px（自定义边距，可为 0）
 * @param options 装饰参数（FR-2/3/4）：不改变源图裁切几何——gap/border/圆角在输出单块画布上生效（见 splitTileGeometry）
 */
export function splitGrid(
  srcW: number,
  srcH: number,
  cols: number,
  rows: number,
  inset: number,
  baseName: string,
  options?: SplitDecorateOptions,
): SplitCell[] {
  if (options) {
    const g = Math.max(0, Math.round(options.gap ?? 0))
    const b = Math.max(0, Math.round(options.border ?? 0))
    if (g < 0 || b < 0 || options.borderRadius !== undefined && options.borderRadius < 0) {
      throw new Error('装饰参数不能为负数')
    }
  }
  if (srcW <= 0 || srcH <= 0) throw new Error('图片尺寸无效')
  if (!Number.isInteger(cols) || !Number.isInteger(rows) || cols < 1 || rows < 1) {
    throw new Error('行列数必须为正整数')
  }
  if (cols * rows > SPLIT_MAX_CELLS) throw new Error(`切图块数超过上限（${SPLIT_MAX_CELLS}）`)
  if (srcW > SPLIT_MAX_EDGE * 8 || srcH > SPLIT_MAX_EDGE * 8) {
    // 源图本身超大（>8 万 px 单边）直接拒绝，避免切出异常块
    throw new Error('源图尺寸异常过大')
  }
  const insetN = Math.max(0, Math.round(inset))
  const cells: SplitCell[] = []
  const cellW = Math.floor(srcW / cols)
  const cellH = Math.floor(srcH / rows)
  if (cellW < 1 || cellH < 1) throw new Error('行列数过大，切出的块小于 1px')
  for (let r = 0; r < rows; r++) {
    for (let c = 0; c < cols; c++) {
      const x = c * cellW
      const y = r * cellH
      // 末行/末列吸收取整余数，保证完整覆盖源图
      const w = c === cols - 1 ? srcW - x : cellW
      const h = r === rows - 1 ? srcH - y : cellH
      // 内缩后仍需 ≥1px，否则跳过该块
      const iw = w - insetN * 2
      const ih = h - insetN * 2
      if (iw < 1 || ih < 1) continue
      cells.push({
        x: x + insetN,
        y: y + insetN,
        width: iw,
        height: ih,
        row: r + 1,
        col: c + 1,
        name: splitCellName(baseName, r + 1, c + 1),
      })
    }
  }
  if (cells.length === 0) throw new Error('边距过大，没有可输出的块')
  return cells
}

/** 块数校验（供 UI 输入即时反馈） */
export function checkSplitCap(cols: number, rows: number, srcW: number, srcH: number): string | null {
  if (!Number.isInteger(cols) || !Number.isInteger(rows) || cols < 1 || rows < 1) return '行列数必须为正整数'
  if (cols * rows > SPLIT_MAX_CELLS) return `切图块数超过上限（${SPLIT_MAX_CELLS}）`
  const cellW = Math.floor(srcW / cols)
  const cellH = Math.floor(srcH / rows)
  if (cellW < 1 || cellH < 1) return '行列数过大，切出的块小于 1px'
  return null
}

/* ============ 装饰扩展（spec-0-project-media-studio-enhancement FR-2/3/4）============ */

export interface SplitDecorateOptions {
  /** 块间留白 px：每块外扩 ⌈gap/2⌉ 补白，拼回网格时块间正好 gap 缝隙 */
  gap?: number
  /** 每块描边宽度 px（加在内容四周，不裁内容） */
  border?: number
  /** 描边颜色，默认白 */
  borderColor?: string
  /** 每块圆角 px（对整块外沿裁圆角，钳制到块短边一半） */
  borderRadius?: number
  /** 补白/描边区域的底色；不填则透明 */
  background?: string
}

export interface SplitTileGeometry {
  /** 单块输出画布尺寸（内容 + 四周 pad(⌈gap/2⌉) + 四周 border） */
  tileW: number
  tileH: number
  /** 补白宽度（gap 外扩，单侧） */
  pad: number
  /** 描边宽度 */
  border: number
  /** 钳制后的圆角半径 */
  radius: number
}

/**
 * 单块输出几何（纯函数）：
 *   tile = pad + border + 内容 + border + pad
 * 默认零参时 pad=border=radius=0，输出画布尺寸 = 内容尺寸（与现状逐像素一致）。
 */
export function splitTileGeometry(contentW: number, contentH: number, opts: SplitDecorateOptions = {}): SplitTileGeometry {
  const pad = Math.ceil(Math.max(0, opts.gap ?? 0) / 2)
  const border = Math.max(0, Math.round(opts.border ?? 0))
  const tileW = contentW + (pad + border) * 2
  const tileH = contentH + (pad + border) * 2
  if (tileW > SPLIT_MAX_EDGE * 8 || tileH > SPLIT_MAX_EDGE * 8) {
    throw new Error('间隙/白边参数过大，单块输出超过尺寸上限')
  }
  const radius = Math.max(0, Math.min(opts.borderRadius ?? 0, Math.min(tileW, tileH) / 2))
  return { tileW, tileH, pad, border, radius }
}

/** 装饰参数是否全零（全零走原始直切路径，保证像素级回归） */
export function isSplitDecorateNeutral(opts: SplitDecorateOptions | undefined): boolean {
  if (!opts) return true
  return (
    Math.max(0, opts.gap ?? 0) === 0 &&
    Math.max(0, opts.border ?? 0) === 0 &&
    Math.max(0, opts.borderRadius ?? 0) === 0
  )
}

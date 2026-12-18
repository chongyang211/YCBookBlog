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
 */
export function splitGrid(
  srcW: number,
  srcH: number,
  cols: number,
  rows: number,
  inset: number,
  baseName: string,
): SplitCell[] {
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

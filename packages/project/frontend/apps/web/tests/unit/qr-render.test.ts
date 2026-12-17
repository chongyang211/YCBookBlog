// qr-render.test —— DEV-9 F1：矩阵 → 绘制数据纯函数与 SVG 生成
import { describe, expect, it } from 'vitest'
import {
  collectDots,
  findersOf,
  isFinderModule,
} from '../../src/workspaces/qr-studio/render'
import { svgString } from '../../src/workspaces/qr-studio/export'
import { DEFAULT_STYLE } from '../../src/workspaces/qr-studio/render'

/* v2 (25x25) 的最小 finder 判定用例矩阵：手工构造 */
function blankMatrix(size: number): string {
  return '0'.repeat(size * size)
}

describe('findersOf / isFinderModule', () => {
  it('三个定位图案位于左上/右上/左下', () => {
    expect(findersOf(25)).toEqual([
      { x: 0, y: 0 },
      { x: 18, y: 0 },
      { x: 0, y: 18 },
    ])
  })

  it('finder 区域判定（v1 21x21：右下不是 finder）', () => {
    expect(isFinderModule(0, 0, 21)).toBe(true)
    expect(isFinderModule(6, 6, 21)).toBe(true)
    expect(isFinderModule(14, 0, 21)).toBe(true) // 右上 finder 内
    expect(isFinderModule(14, 14, 21)).toBe(false) // 右下对齐区
    expect(isFinderModule(0, 20, 21)).toBe(true) // 左下 finder 边缘
  })

  it('size < 21 无 finder', () => {
    expect(isFinderModule(0, 0, 10)).toBe(false)
  })
})

describe('collectDots', () => {
  it('排除 finder 区域内的模块', () => {
    // v1 21x21：把 (0,0)（左上 finder 内）与 (10,10)（数据区）置 1
    const m = blankMatrix(21)
    const idx = (x: number, y: number) => y * 21 + x
    const arr = m.split('')
    arr[idx(0, 0)] = '1'
    arr[idx(10, 10)] = '1'
    const dots = collectDots(arr.join(''), 21)
    expect(dots).toEqual([[10, 10]]) // finder 内的 (0,0) 被排除
  })

  it('空矩阵无点', () => {
    expect(collectDots(blankMatrix(21), 21)).toHaveLength(0)
  })
})

describe('svgString', () => {
  it('含 viewBox 与背景，square 样式输出 rect', () => {
    const m = blankMatrix(21)
    const arr = m.split('')
    arr[21 * 10 + 10] = '1'
    const svg = svgString({
      modules: arr.join(''),
      size: 21,
      scale: 4,
      style: { ...DEFAULT_STYLE, margin: 2 },
    })
    expect(svg).toContain('<svg xmlns="http://www.w3.org/2000/svg"')
    expect(svg).toContain('width="100"') // (21 + 2*2) * 4 = 100
    expect(svg).toContain(`fill="${DEFAULT_STYLE.bg}"`)
    // finder 的回字逐格 rect + 数据模块 rect 都存在
    expect(svg).toContain('<rect ')
    expect(svg).toContain('<!-- 位图 Logo 不入矢量格式；带 Logo 导出请使用 PNG -->')
  })

  it('dot 样式数据模块输出 circle，finder circle 输出三层圆', () => {
    const m = blankMatrix(21)
    const arr = m.split('')
    arr[21 * 10 + 10] = '1'
    const svg = svgString({
      modules: arr.join(''),
      size: 21,
      scale: 4,
      style: { ...DEFAULT_STYLE, dotStyle: 'dot', finderStyle: 'circle', margin: 2 },
    })
    expect(svg).toContain('<circle cx="50" cy="50" r="1.8"') // 数据模块圆点 (10+2)*4+2 = 50, r = 4*0.45
    // finder 外环 r=14、白环 r=10、中心 r=6（scale 4 → 3.5*4 / 2.5*4 / 1.5*4）
    expect(svg).toContain('r="14"')
    expect(svg).toContain('r="10"')
    expect(svg).toContain('r="6"')
  })

  it('rounded 样式输出 rx 圆角矩形', () => {
    const m = blankMatrix(21)
    const arr = m.split('')
    arr[21 * 10 + 10] = '1'
    const svg = svgString({
      modules: arr.join(''),
      size: 21,
      scale: 4,
      style: { ...DEFAULT_STYLE, dotStyle: 'rounded', finderStyle: 'rounded', margin: 2 },
    })
    expect(svg).toMatch(/<rect [^>]*rx="1\.2"/) // 数据模块 r = 4*0.3
    expect(svg).toMatch(/<rect [^>]*rx="8"/) // finder 外环 r = 2*4
  })
})

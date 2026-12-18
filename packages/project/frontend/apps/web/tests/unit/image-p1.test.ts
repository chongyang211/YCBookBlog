// image-studio P1 引擎单测（DEV-17 批次一）：滤镜像素/水印锚点/ICO 字节/拼图切图布局/主色量化/SVG 校验
import { describe, expect, it } from 'vitest'
import {
  applyFilterPixel,
  blurFilterCss,
  defaultFilters,
  isFilterNeutral,
  proxySize,
  type FilterParams,
} from '../../src/workspaces/image-studio/engine/filters'
import { anchorPosition, tilePositions, type NineGrid } from '../../src/workspaces/image-studio/engine/watermark'
import {
  buildIco,
  icoDirectoryEntry,
  icoHeader,
  icoName,
  pngName,
  FAVICON_ICO_SIZES,
  FAVICON_PNG_SIZES,
} from '../../src/workspaces/image-studio/engine/favicon'
import {
  checkCollageCap,
  collageLayout,
  COLLAGE_MAX_PIXELS,
} from '../../src/workspaces/image-studio/engine/collage'
import { checkSplitCap, splitCellName, splitGrid, SPLIT_MAX_CELLS } from '../../src/workspaces/image-studio/engine/split'
import {
  extractPalette,
  pickColorAt,
  rgbToHex,
  rgbToHsl,
  PALETTE_DEFAULT_K,
} from '../../src/workspaces/image-studio/engine/palette'
import { checkSvg, checkSvgOutputSize } from '../../src/workspaces/image-studio/engine/svg'

describe('image-studio P1 filters', () => {
  it('defaultFilters 全零且 isFilterNeutral 判定', () => {
    const d = defaultFilters()
    expect(isFilterNeutral(d)).toBe(true)
    expect(isFilterNeutral({ ...d, brightness: 1 })).toBe(false)
    expect(isFilterNeutral({ ...d, blur: 0.5 })).toBe(false)
  })

  it('亮度 +80 → 超界钳 255；-80 → 下溢钳 0', () => {
    const up = applyFilterPixel(200, 100, 50, { ...defaultFilters(), brightness: 80 })
    expect(up).toEqual([255, 202, 152])
    const down = applyFilterPixel(200, 100, 50, { ...defaultFilters(), brightness: -80 })
    expect(down).toEqual([98, 0, 0])
  })

  it('灰度：纯红 → Rec.601 亮度 76', () => {
    const out = applyFilterPixel(255, 0, 0, { ...defaultFilters(), grayscale: 100 })
    // 0.299*255 = 76.245 → 钳制后 76
    expect(out[0]).toBe(76)
    expect(out[1]).toBe(76)
    expect(out[2]).toBe(76)
  })

  it('Sepia：纯红 → 标准矩阵 (100,89,69)', () => {
    const out = applyFilterPixel(255, 0, 0, { ...defaultFilters(), sepia: 100 })
    expect(out[0]).toBe(100)
    expect(out[1]).toBe(89)
    expect(out[2]).toBe(69)
  })

  it('反相 100 → 255-原值；半强按线性插值', () => {
    expect(applyFilterPixel(10, 128, 250, { ...defaultFilters(), invert: 100 })).toEqual([245, 127, 5])
    // 半强：10 + (255-20)*0.5 = 127.5 → 128
    expect(applyFilterPixel(10, 128, 250, { ...defaultFilters(), invert: 50 })[0]).toBe(128)
  })

  it('色相 0 恒等；组合顺序固定（同一参数多次调用结果一致）', () => {
    const p: FilterParams = { ...defaultFilters(), brightness: 20, saturation: 30 }
    const a = applyFilterPixel(120, 60, 30, p)
    const b = applyFilterPixel(120, 60, 30, p)
    expect(a).toEqual(b)
    // 像素遍历顺序不影响结果（逐像素独立）
    expect(applyFilterPixel(30, 60, 120, p)).not.toEqual(a)
  })

  it('blurFilterCss 与代理尺寸', () => {
    expect(blurFilterCss({ ...defaultFilters(), blur: 4 })).toBe('blur(4px)')
    expect(blurFilterCss(defaultFilters())).toBe('')
    expect(proxySize(2048, 1024, 1024)).toEqual({ width: 1024, height: 512 })
    expect(proxySize(800, 600, 1024)).toEqual({ width: 800, height: 600 })
  })
})

describe('image-studio P1 watermark', () => {
  const img = { w: 100, h: 100 }
  const wm = { w: 20, h: 20 }
  const pos = (grid: NineGrid, ox = 0, oy = 0, margin = 10) =>
    anchorPosition(grid, img.w, img.h, wm.w, wm.h, ox, oy, margin)

  it('九宫格锚点坐标（margin=10）', () => {
    expect(pos('top-left')).toEqual({ x: 10, y: 10 })
    expect(pos('top-center')).toEqual({ x: 40, y: 10 })
    expect(pos('top-right')).toEqual({ x: 70, y: 10 })
    expect(pos('middle-left')).toEqual({ x: 10, y: 40 })
    expect(pos('center')).toEqual({ x: 40, y: 40 })
    expect(pos('bottom-right')).toEqual({ x: 70, y: 70 })
  })

  it('偏移生效且始终钳制在画面内', () => {
    expect(pos('top-left', 5, 5)).toEqual({ x: 15, y: 15 })
    // 超大偏移被钳到 imgW-wmW = 80
    expect(pos('top-left', 999, 999)).toEqual({ x: 80, y: 80 })
  })

  it('平铺：100×100 放 20×20 间距 30 → 2×2=4 枚', () => {
    expect(tilePositions(100, 100, 20, 20, 30, 0)).toEqual([
      { x: 0, y: 0 },
      { x: 50, y: 0 },
      { x: 0, y: 50 },
      { x: 50, y: 50 },
    ])
  })

  it('平铺间距 0 → 满铺计数', () => {
    // step=20：x=0,20,40,60,80 → 5 列 × 5 行 = 25
    expect(tilePositions(100, 100, 20, 20, 0, 0).length).toBe(25)
  })
})

describe('image-studio P1 favicon / ICO 字节', () => {
  it('档位常量（Q6：ICO 四档，PNG 八档）', () => {
    expect([...FAVICON_ICO_SIZES]).toEqual([16, 32, 48, 64])
    expect([...FAVICON_PNG_SIZES]).toEqual([16, 32, 48, 64, 128, 180, 192, 512])
  })

  it('icoHeader：reserved=0/type=1/count 小端', () => {
    expect([...icoHeader(4)]).toEqual([0, 0, 1, 0, 4, 0])
    expect([...icoHeader(1)]).toEqual([0, 0, 1, 0, 1, 0])
  })

  it('icoDirectoryEntry 手算对拍（16px/10 字节/偏移 38）', () => {
    expect([...icoDirectoryEntry(16, 10, 38)]).toEqual([
      16, 16, 0, 0, // 宽/高/色板/保留
      1, 0, 32, 0, // planes=1 / bpp=32
      10, 0, 0, 0, // 数据长度 LE
      38, 0, 0, 0, // 数据偏移 LE
    ])
  })

  it('buildIco：偏移 = 6 + 16*n 依次排布，数据接尾', () => {
    const pngA = new Uint8Array([1, 2, 3, 4])
    const pngB = new Uint8Array([5, 6, 7, 8, 9, 10])
    const ico = buildIco([
      { size: 16, png: pngA },
      { size: 32, png: pngB },
    ])
    // 头 6 + 目录 32 + 数据 4 + 6 = 48
    expect(ico.length).toBe(48)
    expect([...ico.slice(0, 6)]).toEqual([0, 0, 1, 0, 2, 0])
    // 第一项目录：偏移 38（0x26）
    expect([...ico.slice(6, 22)]).toEqual([16, 16, 0, 0, 1, 0, 32, 0, 4, 0, 0, 0, 38, 0, 0, 0])
    // 第二项目录：偏移 42
    expect([...ico.slice(22, 38)]).toEqual([32, 32, 0, 0, 1, 0, 32, 0, 6, 0, 0, 0, 42, 0, 0, 0])
    // 数据体
    expect([...ico.slice(38, 42)]).toEqual([1, 2, 3, 4])
    expect([...ico.slice(42, 48)]).toEqual([5, 6, 7, 8, 9, 10])
  })

  it('命名：icoName 去扩展加 .ico；pngName 带 size', () => {
    expect(icoName('logo.png')).toBe('logo.ico')
    expect(pngName('logo.png', 32)).toBe('logo-32.png')
  })
})

describe('image-studio P1 collage', () => {
  it('横向拼接：总宽 = 和 + 间距，交叉轴取最大高', () => {
    const r = collageLayout('horizontal', [
      { width: 100, height: 50 },
      { width: 80, height: 60 },
    ], 10, 'start')
    expect(r.totalWidth).toBe(190)
    expect(r.totalHeight).toBe(60)
    expect(r.positions).toEqual([
      { x: 0, y: 0 },
      { x: 110, y: 0 },
    ])
  })

  it('纵向拼接与对齐（center/end）', () => {
    const r = collageLayout('vertical', [
      { width: 100, height: 50 },
      { width: 80, height: 60 },
    ], 10, 'center')
    expect(r.totalWidth).toBe(100)
    expect(r.totalHeight).toBe(120)
    expect(r.positions).toEqual([
      { x: 0, y: 0 },
      { x: 10, y: 60 },
    ])
    const e = collageLayout('vertical', [
      { width: 100, height: 50 },
      { width: 80, height: 60 },
    ], 10, 'end')
    // 首项宽 100 占满交叉轴 → slack 0；次项 80 → 右贴 x=20
    expect(e.positions).toEqual([
      { x: 0, y: 0 },
      { x: 20, y: 60 },
    ])
  })

  it('上限：8000 万像素与段数', () => {
    expect(() => checkCollageCap(10000, 9000)).toThrow(/超过总像素上限/)
    expect(COLLAGE_MAX_PIXELS).toBe(80_000_000)
    expect(checkCollageCap(8000, 8000)).toBeUndefined()
    expect(() => collageLayout('horizontal', Array.from({ length: 51 }, () => ({ width: 1, height: 1 })), 0, 'start')).toThrow(/段数超过上限/)
  })
})

describe('image-studio P1 split', () => {
  it('命名 name_1_1 从 1 起', () => {
    expect(splitCellName('photo', 1, 1)).toBe('photo_1_1.png')
    expect(splitCellName('photo', 3, 2)).toBe('photo_3_2.png')
  })

  it('2×3 切图：末行末列吸收取整余数', () => {
    const cells = splitGrid(100, 90, 2, 3, 0, 'photo')
    expect(cells.length).toBe(6)
    expect(cells[0]).toMatchObject({ x: 0, y: 0, width: 50, height: 30, row: 1, col: 1, name: 'photo_1_1.png' })
    // 末列：x=50，宽 100-50=50
    expect(cells[1]).toMatchObject({ x: 50, width: 50, row: 1, col: 2 })
    // 末行：y=60，高 90-60=30
    expect(cells[4]).toMatchObject({ x: 0, y: 60, height: 30, row: 3, col: 1 })
  })

  it('自定义边距内缩', () => {
    const cells = splitGrid(100, 100, 2, 2, 5, 'a')
    expect(cells[0]).toEqual({ x: 5, y: 5, width: 40, height: 40, row: 1, col: 1, name: 'a_1_1.png' })
  })

  it('上限与非法输入', () => {
    expect(() => splitGrid(100, 100, 11, 10, 0, 'a')).toThrow(/超过上限/)
    expect(SPLIT_MAX_CELLS).toBe(100)
    expect(() => splitGrid(100, 100, 0, 2, 0, 'a')).toThrow(/正整数/)
    expect(checkSplitCap(11, 10, 100, 100)).toMatch(/超过上限/)
    expect(checkSplitCap(2, 2, 100, 100)).toBeNull()
  })
})

describe('image-studio P1 palette', () => {
  it('rgbToHex / rgbToHsl 已知值对拍', () => {
    expect(rgbToHex(255, 0, 0)).toBe('#ff0000')
    expect(rgbToHex(16, 32, 64)).toBe('#102040')
    expect(rgbToHsl(255, 0, 0)).toEqual({ h: 0, s: 100, l: 50 })
    expect(rgbToHsl(0, 0, 255)).toEqual({ h: 240, s: 100, l: 50 })
    expect(rgbToHsl(0, 255, 0)).toEqual({ h: 120, s: 100, l: 50 })
    expect(rgbToHsl(128, 128, 128)).toEqual({ h: 0, s: 0, l: 50.2 })
  })

  it('合成小图 top-K：10 红 + 6 蓝 → 红为主色', () => {
    const data = new Uint8ClampedArray(16 * 4)
    for (let i = 0; i < 10; i++) {
      data[i * 4] = 255
      data[i * 4 + 3] = 255
    }
    for (let i = 10; i < 16; i++) {
      data[i * 4 + 2] = 255
      data[i * 4 + 3] = 255
    }
    const pal = extractPalette(data)
    expect(pal.length).toBe(2)
    expect(pal[0].hex).toBe('#ff0000')
    expect(pal[1].hex).toBe('#0000ff')
    expect(pal[0].ratio).toBe(62.5)
    expect(pal[1].ratio).toBe(37.5)
    expect(PALETTE_DEFAULT_K).toBe(6)
  })

  it('近色合并：247/0/0 与 255/0/0 距离 8 ≤ 32 → 并为一色', () => {
    const data = new Uint8ClampedArray(4 * 4)
    data.set([247, 0, 0, 255], 0)
    data.set([247, 0, 0, 255], 4)
    data.set([255, 0, 0, 255], 8)
    data.set([255, 0, 0, 255], 12)
    const pal = extractPalette(data, 5)
    expect(pal.length).toBe(1)
    expect(pal[0].r).toBeGreaterThanOrEqual(247)
    expect(pal[0].r).toBeLessThanOrEqual(255)
  })

  it('全透明图返回空；点取色坐标与越界', () => {
    const empty = new Uint8ClampedArray(4 * 4)
    expect(extractPalette(empty)).toEqual([])
    const data = new Uint8ClampedArray([10, 20, 30, 255, 40, 50, 60, 255])
    expect(pickColorAt(data, 2, 1, 0, 0)).toEqual({ r: 10, g: 20, b: 30, a: 255 })
    expect(pickColorAt(data, 2, 1, 1, 0)).toEqual({ r: 40, g: 50, b: 60, a: 255 })
    expect(pickColorAt(data, 2, 1, 2, 0)).toBeNull()
    expect(pickColorAt(data, 2, 1, -1, 0)).toBeNull()
  })
})

describe('image-studio P1 svg 校验', () => {
  it('合法 SVG 读出固有尺寸', () => {
    const c = checkSvg('<svg xmlns="http://www.w3.org/2000/svg" width="24" height="24"></svg>')
    expect(c.ok).toBe(true)
    expect(c.width).toBe(24)
    expect(c.height).toBe(24)
  })

  it('缺根元素 / 缺 xmlns / 空内容均报错', () => {
    expect(checkSvg('<div></div>').ok).toBe(false)
    expect(checkSvg('<svg width="1"></svg>').ok).toBe(false)
    expect(checkSvg('').ok).toBe(false)
  })

  it('输出尺寸校验', () => {
    expect(checkSvgOutputSize(512, 512)).toBeNull()
    expect(checkSvgOutputSize(0, 10)).toMatch(/正数/)
    expect(checkSvgOutputSize(8193, 10)).toMatch(/超过上限/)
  })
})

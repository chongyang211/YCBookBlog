// video-studio P1 引擎单测（DEV-18 批一/批二）：变换计划/分段计划/雪碧图布局/GIF 时刻表/变速换算/重采样器
import { describe, expect, it } from 'vitest'
import { normCrop, planTransform, type TransformParams } from '../../src/workspaces/video-studio/engine/transform'
import { gifDelayMs, gifSize, gifTimestamps, gifEstimateBytes } from '../../src/workspaces/video-studio/engine/gif'
import { spritesheetLayout, spritesheetTimestamps, mmss } from '../../src/workspaces/video-studio/engine/spritesheet'
import { segmentRanges, splitOutputName } from '../../src/workspaces/video-studio/engine/segments'
import { SPEED_MIN_RATE, SPEED_MAX_RATE, speedOutDuration, StreamingResampler } from '../../src/workspaces/video-studio/engine/speed-video'
import { ratioCropRect, type CropRatio } from '../../src/workspaces/video-studio/engine/transform'

const base: TransformParams = { crop: null, rotate: 0, flipH: false, flipV: false, target: null }

describe('video P1 transform plan', () => {
  it('normCrop 归一化 → 像素矩形（钳制与回退）', () => {
    expect(normCrop(1000, 500, { x: 0.1, y: 0.2, w: 0.5, h: 0.4 })).toEqual({ sx: 100, sy: 100, sw: 500, sh: 200 })
    expect(normCrop(1000, 500, { x: 0.8, y: 0.9, w: 0.5, h: 0.5 })).toEqual({ sx: 800, sy: 450, sw: 200, sh: 50 })
    expect(normCrop(1000, 500, null)).toEqual({ sx: 0, sy: 0, sw: 1000, sh: 500 })
    expect(normCrop(1000, 500, { x: 0, y: 0, w: 0, h: 0 })).toEqual({ sx: 0, sy: 0, sw: 1000, sh: 500 })
  })

  it('无裁剪无旋转 → 原尺寸直通', () => {
    const p = planTransform(1920, 1080, base)
    expect(p.outW).toBe(1920)
    expect(p.outH).toBe(1080)
    expect(p.bg).toBeNull()
  })

  it('旋转 90/270 → 宽高互换；180 不互换', () => {
    expect(planTransform(1920, 1080, { ...base, rotate: 90 })).toMatchObject({ outW: 1080, outH: 1920 })
    expect(planTransform(1920, 1080, { ...base, rotate: 270 })).toMatchObject({ outW: 1080, outH: 1920 })
    expect(planTransform(1920, 1080, { ...base, rotate: 180 })).toMatchObject({ outW: 1920, outH: 1080 })
  })

  it('裁剪 + 旋转组合换算', () => {
    // 200×100 裁左半 100×100 → 旋转 90 后仍 100×100
    const p = planTransform(200, 100, { ...base, crop: { x: 0, y: 0, w: 0.5, h: 1 }, rotate: 90 })
    expect(p.crop).toEqual({ sx: 0, sy: 0, sw: 100, sh: 100 })
    expect(p.outW).toBe(100)
    expect(p.outH).toBe(100)
  })

  it('横转竖 contain（blur/solid）：画布=目标，前景等比内含', () => {
    const p = planTransform(1920, 1080, { ...base, target: { width: 720, height: 1280, pad: 'blur', bgColor: '#000' } })
    expect(p.outW).toBe(720)
    expect(p.outH).toBe(1280)
    expect(p.bg).toBe('blur')
    // scale = min(720/1920, 1280/1080) = 0.375
    expect(p.drawW).toBeCloseTo(720, 5)
    expect(p.drawH).toBeCloseTo(405, 5)
    const s = planTransform(1920, 1080, { ...base, target: { width: 720, height: 1280, pad: 'solid', bgColor: '#112233' } })
    expect(s.bg).toBe('solid')
    expect(s.bgColor).toBe('#112233')
  })

  it('cover 模式：放大溢出裁切（画布=目标）', () => {
    const p = planTransform(1920, 1080, { ...base, target: { width: 720, height: 1280, pad: 'cover', bgColor: '' } })
    expect(p.outW).toBe(720)
    expect(p.outH).toBe(1280)
    expect(p.bg).toBeNull()
    // scale = max(720/1920, 1280/1080) ≈ 1.1852
    expect(p.drawW).toBeCloseTo(1920 * (1280 / 1080), 3)
    expect(p.drawH).toBeCloseTo(1080 * (1280 / 1080), 3)
  })
})

describe('video P1 gif plan', () => {
  it('gifTimestamps 均匀含入点；帧数 = round(时长×fps)', () => {
    expect(gifTimestamps(0, 2, 10)).toEqual([0, 0.1, 0.2, 0.3, 0.4, 0.5, 0.6, 0.7, 0.8, 0.9, 1, 1.1, 1.2, 1.3, 1.4, 1.5, 1.6, 1.7, 1.8, 1.9])
    expect(gifTimestamps(1.5, 2.5, 5)).toEqual([1.5, 1.7, 1.9, 2.1, 2.3])
    expect(gifTimestamps(0, 0.04, 10)).toEqual([0]) // 不足一帧 → 保底 1 帧
    expect(gifTimestamps(0, 3, 999)[0]).toBe(0)
    expect(gifTimestamps(0, 3, 999)).toHaveLength(Math.round(3 * 25)) // fps 钳到 25
  })

  it('gifDelayMs：1000/fps 进 10ms 栅格，下限 20ms', () => {
    expect(gifDelayMs(10)).toBe(100)
    expect(gifDelayMs(25)).toBe(40)
    expect(gifDelayMs(5)).toBe(200)
    expect(gifDelayMs(12)).toBe(90) // 83.33 → 90
    expect(gifDelayMs(60)).toBe(40) // 超上限钳到 25fps
    expect(gifDelayMs(0.1)).toBe(200) // 低于下限钳到 5fps
  })

  it('gifSize：等比缩放钳 800 宽、取偶数', () => {
    expect(gifSize(1920, 1080, 800)).toEqual({ w: 800, h: 450 })
    expect(gifSize(1920, 1080, 0)).toEqual({ w: 800, h: 450 }) // 0=跟随源宽仍钳上限
    expect(gifSize(1920, 1080, 2000)).toEqual({ w: 800, h: 450 }) // 超上限钳制
    expect(gifSize(1000, 1000, 480)).toEqual({ w: 480, h: 480 })
    expect(gifSize(640, 480, 0)).toEqual({ w: 640, h: 480 }) // 源小于上限不放大
    expect(gifSize(0, 0, 800)).toEqual({ w: 2, h: 2 }) // 非法源保底
  })

  it('gifEstimateBytes：帧数 × 宽 × 高 × 0.5Byte（spec §3.2 经验口径）', () => {
    expect(gifEstimateBytes(800, 450, 100)).toBe(100 * 800 * 450 * 0.5)
    expect(gifEstimateBytes(0, 450, 100)).toBe(0)
    expect(gifEstimateBytes(800, 450, 0)).toBe(0)
  })
})

describe('video P1 spritesheet plan', () => {
  it('spritesheetLayout：自动列数 ≈√count；指定列数钳制', () => {
    expect(spritesheetLayout(9, 320, 180, 0)).toMatchObject({ cols: 3, rows: 3, cellW: 320, cellH: 180 })
    expect(spritesheetLayout(10, 320, 180, 0)).toMatchObject({ cols: 4, rows: 3 })
    expect(spritesheetLayout(10, 320, 180, 5)).toMatchObject({ cols: 5, rows: 2 })
    expect(spritesheetLayout(10, 320, 180, 99)).toMatchObject({ cols: 10, rows: 1 }) // 列数钳到 count
    expect(spritesheetLayout(1, 320, 180, 0)).toMatchObject({ cols: 1, rows: 1 })
  })

  it('spritesheetLayout：单边 ≤8192 等比缩单元格', () => {
    // 30 列 × 1024px = 30720 → scale = 8192/30720 ≈ 0.2667
    const l = spritesheetLayout(60, 1024, 576, 30)
    expect(l.cols).toBe(30)
    expect(l.rows).toBe(2)
    expect(l.cols * l.cellW).toBeLessThanOrEqual(8192)
    expect(l.rows * l.cellH).toBeLessThanOrEqual(8192)
  })

  it('spritesheetTimestamps：均匀含两端；单帧取 start', () => {
    expect(spritesheetTimestamps(0, 9, 10)).toEqual([0, 1, 2, 3, 4, 5, 6, 7, 8, 9])
    expect(spritesheetTimestamps(2, 4, 3)).toEqual([2, 3, 4])
    expect(spritesheetTimestamps(1.5, 3, 1)).toEqual([1.5])
  })

  it('mmss：mm:ss 口径，≥1h 进位 h:mm:ss', () => {
    expect(mmss(0)).toBe('00:00')
    expect(mmss(65)).toBe('01:05')
    expect(mmss(3599)).toBe('59:59')
    expect(mmss(3600)).toBe('1:00:00')
    expect(mmss(-1)).toBe('--:--')
  })
})

describe('video P1 segments plan', () => {
  it('segmentRanges count：等分与段数钳制', () => {
    expect(segmentRanges(30, 'count', 3)).toEqual([
      { start: 0, end: 10 },
      { start: 10, end: 20 },
      { start: 20, end: 30 },
    ])
    expect(segmentRanges(30, 'count', 0)).toHaveLength(2) // 下限 2
    expect(segmentRanges(30, 'count', 99)).toHaveLength(20) // 上限 20
    expect(segmentRanges(10, 'count', 3)).toEqual([
      { start: 0, end: 3.333 },
      { start: 3.333, end: 6.667 },
      { start: 6.667, end: 10 },
    ])
  })

  it('segmentRanges seconds：碎尾段并入前段；超上限返回 null', () => {
    expect(segmentRanges(25, 'seconds', 10)).toEqual([
      { start: 0, end: 10 },
      { start: 10, end: 20 },
      { start: 20, end: 25 },
    ])
    expect(segmentRanges(22, 'seconds', 10)).toEqual([
      { start: 0, end: 10 },
      { start: 10, end: 22 },
    ]) // 尾段 2s < 5s → 并入前段（前段延长到结尾）
    expect(segmentRanges(300, 'seconds', 5)).toBeNull() // 60 段 > 20
    expect(segmentRanges(200, 'seconds', 10)).toHaveLength(20)
    expect(segmentRanges(0, 'seconds', 10)).toBeNull()
    expect(segmentRanges(30, 'seconds', 0)).toBeNull()
  })

  it('splitOutputName 序号与扩展名', () => {
    expect(splitOutputName('a.mp4', 0, 'mp4')).toBe('a-split-1.mp4')
    expect(splitOutputName('a.b.c.mp4', 2, 'mp4')).toBe('a.b.c-split-3.mp4')
  })
})

describe('video P1 speed plan', () => {
  it('speedOutDuration 与倍率上限常量', () => {
    expect(speedOutDuration(60, 2)).toBe(30)
    expect(speedOutDuration(60, 0.5)).toBe(120)
    expect(speedOutDuration(0, 2)).toBe(0)
    expect(SPEED_MIN_RATE).toBe(0.25)
    expect(SPEED_MAX_RATE).toBe(4)
  })

  it('StreamingResampler：step=2 等距抽稀（加速一倍）', () => {
    const r = new StreamingResampler(1, 2)
    const out = r.process([Float32Array.of(0, 1, 2, 3, 4, 5, 6, 7)])
    // 输出位置 0,2,4,6（位置 8 需要下一块）
    expect(out.frames).toBe(4)
    expect(Array.from(out.data[0])).toEqual([0, 2, 4, 6])
  })

  it('StreamingResampler：step=0.5 插值加密（减速一倍）', () => {
    const r = new StreamingResampler(1, 0.5)
    const out = r.process([Float32Array.of(0, 10)])
    // 输出位置 0, 0.5（位置 1 需要下一块：floor(1)+1=2 > 1）
    expect(out.frames).toBe(2)
    expect(out.data[0][0]).toBe(0)
    expect(out.data[0][1]).toBeCloseTo(5)
  })

  it('StreamingResampler：跨块位置衔接正确（pos≥0 块内插值 / pos<0 用 prev 帧插值）', () => {
    // step=1.5，块 4 帧 → 输出位置 0,1.5（位置 3 需帧 4，越界）→ pos=2*1.5-4=-1
    const r2 = new StreamingResampler(1, 1.5)
    const c = r2.process([Float32Array.of(0, 1, 2, 3)])
    expect(c.frames).toBe(2)
    expect(Array.from(c.data[0])).toEqual([0, 1.5])
    // 真跨块：pos=-1 → 首输出 = lerp(prev=3, 10, 0)=3；再 0.5→10.5、2.0→12；3.5 越界
    const d = r2.process([Float32Array.of(10, 11, 12, 13)])
    expect(d.frames).toBe(3)
    expect(Array.from(d.data[0])).toEqual([3, 10.5, 12])
    // 真跨块：step=2，块 3 帧 → pos = 2-3 = -1 → 下一块首输出 = prev 精确值
    const r3 = new StreamingResampler(1, 2)
    r3.process([Float32Array.of(0, 1, 2)])
    const e = r3.process([Float32Array.of(10, 11, 12)])
    expect(e.data[0][0]).toBe(2) // 绝对位置 2 = 块1 帧索引 2
    expect(e.data[0][1]).toBe(11) // 绝对位置 4 = 块2 相对索引 1
  })

  it('StreamingResampler：多通道 planar 输出等长', () => {
    const r = new StreamingResampler(2, 2)
    const out = r.process([Float32Array.of(0, 1, 2, 3), Float32Array.of(10, 11, 12, 13)])
    expect(out.frames).toBe(2)
    expect(out.data[0].length).toBe(2)
    expect(out.data[1].length).toBe(2)
    expect(out.data[1][0]).toBe(10)
    expect(out.data[1][1]).toBe(12)
  })

  it('StreamingResampler：非法参数抛错', () => {
    expect(() => new StreamingResampler(0, 2)).toThrow()
    expect(() => new StreamingResampler(2, 0)).toThrow()
    expect(() => new StreamingResampler(2, -1)).toThrow()
  })
})

describe('video P1 ratio crop', () => {
  it('ratioCropRect：比例预设 → 源内最大居中矩形；free=null', () => {
    // 1920×1080（16:9 源）→ 1:1 裁剪：宽受限 h=1080/1920
    expect(ratioCropRect(1920, 1080, '1:1')).toEqual({ x: (1 - 1080 / 1920) / 2, y: 0, w: 1080 / 1920, h: 1 })
    // 16:9 源 → 9:16：高受限 w=1920×9/16/1080? 9/16 target → srcAR 1.777 > 0.5625 → w=(0.5625×1080)/1920
    const r916 = ratioCropRect(1920, 1080, '9:16')!
    expect(r916.h).toBe(1)
    expect(r916.w).toBeCloseTo((9 / 16) * 1080 / 1920, 6)
    // 1080×1920（9:16 竖屏源）→ 9:16 = 全幅
    expect(ratioCropRect(1080, 1920, '9:16')).toEqual({ x: 0, y: 0, w: 1, h: 1 })
    // 4:3 于 16:9 源
    const r43 = ratioCropRect(1920, 1080, '4:3')!
    expect(r43.h).toBe(1)
    expect(r43.w).toBeCloseTo((4 / 3) * 1080 / 1920, 6)
    expect(ratioCropRect(1920, 1080, 'free')).toBeNull()
    expect(ratioCropRect(0, 0, '1:1')).toBeNull()
  })
})

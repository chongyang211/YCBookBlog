// DEV-20 批二引擎单测：动图拆帧/合成的纯函数、相似图 dHash 分组、图片对比、锐化、ID3 写回
import { describe, expect, it } from 'vitest'
import { ANIMATE_LIMITS, checkAnimateParams, checkFrameCap, frameName, gifDelayMs, naturalSort } from '../../src/workspaces/image-studio/engine/frames'
import { DEFAULT_THRESHOLD, checkSimilarCount, checkThreshold, dhashFromGray, dhashFromRgba, groupSimilar, hamming } from '../../src/workspaces/image-studio/engine/similar'
import { checkDiffTolerance, diffStats, diffTargetSize, renderDiff } from '../../src/workspaces/image-studio/engine/diff'
import { applySharpen, defaultFilters, isFilterNeutral } from '../../src/workspaces/image-studio/engine/filters'
import { id3TotalSize, isMp3File, listId3Frames, parseId3, readSynchsafe, writeId3Tag } from '../../src/workspaces/audio-studio/engine/id3'

describe('frames 拆帧 / 合成纯函数', () => {
  it('frameName 三位补零，超过 999 自然进位', () => {
    expect(frameName('a', 0)).toBe('a_001.png')
    expect(frameName('a', 41)).toBe('a_042.png')
    expect(frameName('a', 1500)).toBe('a_1501.png')
  })

  it('checkFrameCap：帧数与单边尺寸超限返回错误而非截断', () => {
    expect(checkFrameCap(10, 100, 100)).toBeNull()
    expect(checkFrameCap(0, 10, 10)).toMatch('没有可解码的动画帧')
    expect(checkFrameCap(301, 10, 10)).toMatch('帧数 301 超过上限 300')
    expect(checkFrameCap(10, 2049, 10)).toMatch('单帧尺寸 2049×10 超过上限 2048')
  })

  it('gifDelayMs 对齐 10ms 栅格；fps 越界先钳制', () => {
    expect(gifDelayMs(10)).toBe(100)
    expect(gifDelayMs(25)).toBe(40)
    expect(gifDelayMs(3)).toBe(330) // 333.33ms 落到 330ms 栅格
    expect(gifDelayMs(99)).toBe(40)
    expect(gifDelayMs(0)).toBe(1000) // 越界先钳到 1fps
  })

  it('checkAnimateParams：帧数 / 帧率 / 宽度', () => {
    expect(checkAnimateParams(3, 5, 400)).toBeNull()
    expect(checkAnimateParams(1, 5, 400)).toMatch('至少需要 2 张')
    expect(checkAnimateParams(ANIMATE_LIMITS.framesMax + 1, 5, 400)).toMatch('超过上限')
    expect(checkAnimateParams(3, 0, 400)).toMatch('帧率')
    expect(checkAnimateParams(3, 5, 0)).toMatch('宽度')
  })

  it('naturalSort：数字段按数值比较', () => {
    expect(naturalSort(['b_10.png', 'b_2.png', 'a_1.png', 'B_1.png'])).toEqual(['a_1.png', 'B_1.png', 'b_2.png', 'b_10.png'])
  })
})

describe('similar dHash 分组', () => {
  const flat = (value: number): number[] => Array.from({ length: 72 }, () => value)

  it('相同图片距离为 0；亮度整体翻转的图片距离为 64', () => {
    const ramp: number[] = []
    for (let y = 0; y < 8; y++) for (let x = 0; x < 9; x++) ramp.push(x)
    const reversed = ramp.map((v) => 255 - v)
    expect(hamming(dhashFromGray(ramp), dhashFromGray(ramp))).toBe(0)
    expect(hamming(dhashFromGray(ramp), dhashFromGray(reversed))).toBe(64)
    // 全平的图没有相邻比较位为真
    expect(dhashFromGray(flat(7))).toBe(0n)
  })

  it('dhashFromRgba 按 Rec.601 取亮度后与灰度路径一致', () => {
    const ramp: number[] = []
    for (let y = 0; y < 8; y++) for (let x = 0; x < 9; x++) ramp.push(x * 20)
    const rgba: number[] = []
    for (const v of ramp) rgba.push(v, v, v, 255)
    expect(dhashFromRgba(rgba)).toBe(dhashFromGray(ramp))
  })

  it('阈值边界：距离恰等于阈值时归为一组，大于则不', () => {
    const a = 0b1010n
    const b = 0b1001n // 距离 2
    const c = 0b0100n // 与 b 距离 3
    expect(groupSimilar([a, b], 2)).toEqual([[0, 1]])
    expect(groupSimilar([a, b], 1)).toEqual([])
    // 传递性：a≈b（2）、b≈c（3）在阈值 3 下同组，即使 a 与 c 距离 4
    expect(groupSimilar([a, b, c], 3)).toEqual([[0, 1, 2]])
  })

  it('分组只保留两张及以上的组，并按首元素排序', () => {
    const hashes = [0n, 0n, 0xffffn, 0n, 0xffffn]
    expect(groupSimilar(hashes, DEFAULT_THRESHOLD)).toEqual([
      [0, 1, 3],
      [2, 4],
    ])
    expect(groupSimilar([0n, 0xffffn])).toEqual([])
  })

  it('数量与阈值校验', () => {
    expect(checkSimilarCount(1)).toMatch('至少需要 2 张')
    expect(checkSimilarCount(501)).toMatch('超过上限 500')
    expect(checkSimilarCount(500)).toBeNull()
    expect(checkThreshold(-1)).not.toBeNull()
    expect(checkThreshold(64)).toBeNull()
    expect(checkThreshold(65)).not.toBeNull()
    expect(checkThreshold(1.5)).not.toBeNull()
  })
})

describe('diff 图片对比', () => {
  const px = (...triples: Array<[number, number, number]>): Uint8ClampedArray => {
    const out = new Uint8ClampedArray(triples.length * 4)
    triples.forEach(([r, g, b], i) => out.set([r, g, b, 255], i * 4))
    return out
  }

  it('同图差异为 0', () => {
    const a = px([10, 20, 30], [40, 50, 60])
    const s = diffStats(a, a)
    expect(s).toEqual({ different: 0, total: 2, ratio: 0 })
  })

  it('容差：通道差值不超过容差视为相同；占比 = 差异像素 / 总像素', () => {
    const a = px([10, 20, 30], [40, 50, 60], [1, 1, 1])
    const b = px([15, 20, 30], [40, 50, 80], [2, 2, 2])
    expect(diffStats(a, b, 5)).toMatchObject({ different: 1, total: 3, ratio: 1 / 3 })
    expect(diffStats(a, b, 0)).toMatchObject({ different: 3 })
  })

  it('长度不一致时报错', () => {
    expect(() => diffStats(px([1, 1, 1]), px([1, 1, 1], [2, 2, 2]))).toThrow('长度不一致')
  })

  it('差异高亮图：不同像素为红，相同像素为灰度，alpha 保持 255', () => {
    const a = px([200, 0, 0], [10, 10, 10])
    const b = px([0, 0, 200], [10, 10, 10])
    const out = renderDiff(a, b)
    expect([...out.slice(0, 4)]).toEqual([220, 38, 38, 255])
    expect([...out.slice(4, 8)]).toEqual([10, 10, 10, 255])
  })

  it('尺寸与容差校验', () => {
    expect(diffTargetSize(4, 3, 4, 3)).toEqual({ width: 4, height: 3, resized: false })
    expect(diffTargetSize(4, 3, 8, 6)).toEqual({ width: 4, height: 3, resized: true })
    expect(checkDiffTolerance(0)).toBeNull()
    expect(checkDiffTolerance(256)).not.toBeNull()
  })
})

describe('锐化（反锐化掩模）', () => {
  it('默认参数含 sharpen=0 且为中性；amount=0 时像素不变', () => {
    const p = defaultFilters()
    expect(p.sharpen).toBe(0)
    expect(isFilterNeutral(p)).toBe(true)
    expect(isFilterNeutral({ ...p, sharpen: 10 })).toBe(false)
    const data = new Uint8ClampedArray([10, 20, 30, 255, 40, 50, 60, 255, 70, 80, 90, 255, 100, 110, 120, 255])
    const before = new Uint8ClampedArray(data)
    applySharpen(data, 2, 2, 0)
    expect([...data]).toEqual([...before])
  })

  it('纯色区域锐化后不变；边缘处亮侧更亮、暗侧更暗；alpha 不动', () => {
    const flat = new Uint8ClampedArray(16).fill(100)
    for (let i = 3; i < 16; i += 4) flat[i] = 255
    const before = new Uint8ClampedArray(flat)
    applySharpen(flat, 2, 2, 50)
    expect([...flat]).toEqual([...before])

    // 4×1：左两像素 200，右两像素 50；贴边的 x=0、x=3 邻域同色不变，x=1（亮侧）与 x=2（暗侧）被强化
    const edge = new Uint8ClampedArray(16)
    for (let i = 0; i < 4; i++) edge.set([i < 2 ? 200 : 50, i < 2 ? 200 : 50, i < 2 ? 200 : 50, 128], i * 4)
    applySharpen(edge, 4, 1, 50)
    expect(edge[0]).toBe(200)
    expect(edge[4]).toBeGreaterThan(200)
    expect(edge[8]).toBeLessThan(50)
    expect(edge[12]).toBe(50)
    expect(edge[7]).toBe(128)
  })
})

describe('ID3 写回', () => {
  const utf8 = (s: string): number[] => [...new TextEncoder().encode(s)]

  /** 手工拼一个 v2.3 标签：若干文本帧 + 一个「其他帧」 */
  function buildTag(major: number, frames: Array<{ id: string; body: number[] }>): Uint8Array {
    const parts: number[] = []
    for (const f of frames) {
      const size = f.body.length
      parts.push(...[...f.id].map((c) => c.charCodeAt(0)), (size >>> 24) & 0xff, (size >>> 16) & 0xff, (size >>> 8) & 0xff, size & 0xff, 0, 0, ...f.body)
    }
    const total = parts.length
    return new Uint8Array([0x49, 0x44, 0x33, major, 0, 0, (total >> 21) & 0x7f, (total >> 14) & 0x7f, (total >> 7) & 0x7f, total & 0x7f, ...parts])
  }

  const audio = new Uint8Array([0xff, 0xfb, 1, 2, 3, 4, 5, 6])

  it('无标签的 MP3：新建 ID3v2.3 标签，音频字节原样保留，能被既有解析器读回', () => {
    const file = new File([audio as unknown as BlobPart], 'a.mp3', { type: 'audio/mpeg' })
    expect(isMp3File(file)).toBe(true)
    expect(isMp3File(new File(['x'], 'a.wav', { type: 'audio/wav' }))).toBe(false)

    const out = writeId3Tag(audio, { title: '歌名', artist: '歌手' })
    const parsed = parseId3(out)
    expect(parsed?.version).toBe('2.3')
    expect(parsed?.title).toBe('歌名')
    expect(parsed?.artist).toBe('歌手')
    expect(parsed?.album).toBeUndefined()
    expect([...out.subarray(id3TotalSize(out))]).toEqual([...audio])
  })

  it('已有标签：四个文本帧被替换，其他帧字节不变，版本保持', () => {
    const otherBody = [0, ...utf8('other-frame-body')]
    const tag = buildTag(3, [
      { id: 'TIT2', body: [0, ...utf8('old')] },
      { id: 'COMM', body: otherBody },
    ])
    const src = new Uint8Array([...tag, ...audio])
    const out = writeId3Tag(src, { title: '新标题', album: '专辑' })
    const frames = listId3Frames(out)
    expect(frames?.major).toBe(3)
    expect(frames?.frames.map((f) => f.id)).toEqual(['COMM', 'TIT2', 'TALB'])
    expect([...frames!.frames[0].bytes.subarray(10)]).toEqual(otherBody)
    expect(parseId3(out)?.title).toBe('新标题')
    expect(parseId3(out)?.album).toBe('专辑')
    expect([...out.subarray(id3TotalSize(out))]).toEqual([...audio])
  })

  it('空字符串 = 删除该帧；v2.4 写 TDRC、v2.3 写 TYER', () => {
    const v24 = buildTag(4, [{ id: 'TDRC', body: [3, ...utf8('1999')] }])
    const kept = writeId3Tag(new Uint8Array([...v24, ...audio]), { year: '2026', title: '' })
    const frames = listId3Frames(kept)
    expect(frames?.frames.map((f) => f.id)).toEqual(['TDRC'])
    expect(parseId3(kept)?.year).toBe('2026')
    expect(parseId3(kept)?.title).toBeUndefined()

    const v23 = writeId3Tag(audio, { year: '2026' })
    expect(listId3Frames(v23)?.frames.map((f) => f.id)).toEqual(['TYER'])
    expect(parseId3(v23)?.year).toBe('2026')
  })

  it('synchsafe 往返；带反同步标志的标签拒绝写回', () => {
    expect(readSynchsafe([0x00, 0x00, 0x00, 0x7f], 0)).toBe(127)
    const flagged = new Uint8Array(buildTag(3, []))
    flagged[5] = 0x80
    expect(() => writeId3Tag(new Uint8Array([...flagged, ...audio]), { title: 'x' })).toThrow('反同步')
    expect(listId3Frames(new Uint8Array([1, 2, 3]))).toBeNull()
  })
})

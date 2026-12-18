// audio-studio P1 引擎单测（DEV-17 批二）：变速时长/混音限幅/静音检测边界/ID3 解析
import { describe, expect, it } from 'vitest'
import {
  applySpeed,
  checkSpeedRate,
  speedDuration,
  SPEED_MAX_RATE,
  SPEED_MIN_RATE,
} from '../../src/workspaces/audio-studio/engine/speed'
import {
  balanceFactors,
  checkMixTracks,
  mixDown,
  mixTargetChannels,
  mixTotalLength,
  softClip,
  MIX_MAX_TRACKS,
} from '../../src/workspaces/audio-studio/engine/mix'
import {
  detectSilence,
  keepSegments,
  removeSilence,
  splitSegments,
} from '../../src/workspaces/audio-studio/engine/silence'
import {
  hasId3Header,
  id3TotalSize,
  parseId3,
  readSynchsafe,
} from '../../src/workspaces/audio-studio/engine/id3'
import type { DecodedAudio } from '../../src/workspaces/audio-studio/engine/types'

function makeAudio(length: number, sampleRate: number, fill: (i: number) => number, channels = 1): DecodedAudio {
  return {
    sampleRate,
    channels,
    length,
    duration: length / sampleRate,
    data: Array.from({ length: channels }, () => Float32Array.from({ length }, (_, i) => fill(i))),
  }
}

describe('audio-studio P1 speed', () => {
  it('倍率边界与校验', () => {
    expect(SPEED_MIN_RATE).toBe(0.25)
    expect(SPEED_MAX_RATE).toBe(4)
    expect(checkSpeedRate(2)).toBeNull()
    expect(checkSpeedRate(0.2)).toMatch(/之间/)
    expect(checkSpeedRate(5)).toMatch(/之间/)
  })

  it('2× → 时长减半、样本数减半', () => {
    const src = makeAudio(1000, 1000, (i) => Math.sin(i / 10))
    const out = applySpeed(src, 2)
    expect(out.length).toBe(500)
    expect(out.duration).toBeCloseTo(0.5, 5)
    expect(out.sampleRate).toBe(1000)
    expect(speedDuration(10, 2)).toBe(5)
  })

  it('0.5× → 时长翻倍；1× 原样返回', () => {
    const src = makeAudio(1000, 1000, () => 0.5)
    expect(applySpeed(src, 0.5).length).toBe(2000)
    expect(applySpeed(src, 1)).toBe(src)
  })
})

describe('audio-studio P1 mix', () => {
  it('平衡系数：-1 全左 / 0 居中 / 1 全右', () => {
    expect(balanceFactors(-1)).toEqual([1, 0])
    expect(balanceFactors(0)).toEqual([1, 1])
    expect(balanceFactors(1)).toEqual([0, 1])
    expect(balanceFactors(0.5)).toEqual([0.5, 1])
  })

  it('软限幅：线性区直通、超限压缩且 ≤1、单调', () => {
    expect(softClip(0.5)).toBe(0.5)
    expect(softClip(-0.8)).toBe(-0.8)
    const y = softClip(1.2)
    expect(y).toBeLessThan(1)
    expect(y).toBeGreaterThan(0.8)
    expect(Math.abs(softClip(100))).toBeLessThanOrEqual(1)
    expect(softClip(2)).toBeGreaterThan(softClip(1.5))
  })

  it('输入校验：轨数/增益/平衡/偏移', () => {
    const a = makeAudio(4, 8, () => 0.5)
    expect(checkMixTracks([{ audio: a, gain: 1, balance: 0, offsetSec: 0 }])).toMatch(/至少需要 2 条/)
    expect(checkMixTracks(Array.from({ length: 5 }, () => ({ audio: a, gain: 1, balance: 0, offsetSec: 0 })))).toMatch(/超过上限/)
    expect(MIX_MAX_TRACKS).toBe(4)
    expect(checkMixTracks([
      { audio: a, gain: 3, balance: 0, offsetSec: 0 },
      { audio: a, gain: 1, balance: 0, offsetSec: 0 },
    ])).toMatch(/增益/)
    expect(checkMixTracks([
      { audio: a, gain: 1, balance: 2, offsetSec: 0 },
      { audio: a, gain: 1, balance: 0, offsetSec: 0 },
    ])).toMatch(/平衡/)
    expect(checkMixTracks([
      { audio: a, gain: 1, balance: 0, offsetSec: -1 },
      { audio: a, gain: 1, balance: 0, offsetSec: 0 },
    ])).toMatch(/偏移/)
  })

  it('mixDown：偏移零填充、增益叠加、峰值 ≤ 1、立体声判定', () => {
    const t1 = { audio: makeAudio(4, 8, () => 0.5), gain: 1, balance: 0, offsetSec: 0 }
    const t2 = { audio: makeAudio(2, 8, () => 0.5), gain: 1, balance: 0, offsetSec: 0.25 }
    const out = mixDown([t1, t2])
    expect(out.channels).toBe(1)
    expect(out.sampleRate).toBe(8)
    expect(out.length).toBe(4)
    // 前 2 样本 0.5；第 3 个样本叠加 1.0 → 软限幅 <1
    expect(out.data[0][0]).toBeCloseTo(0.5, 5)
    expect(out.data[0][2]).toBeLessThan(1)
    expect(out.data[0][2]).toBeGreaterThan(0.9)
    expect(out.duration).toBeCloseTo(0.5, 5)
    // 任一轨立体声 → 输出立体声
    const st = { audio: makeAudio(4, 8, () => 0.5, 2), gain: 1, balance: 0, offsetSec: 0 }
    expect(mixTargetChannels([t1, st])).toBe(2)
    expect(mixTotalLength([{ ...st, offsetSec: 1 }], 8)).toBe(8 + 4)
  })
})

describe('audio-studio P1 silence', () => {
  // sr=100：0–0.99s 有声 0.5；1.0–1.79s 静音；1.8–2.49s 有声
  function signal(): DecodedAudio {
    return makeAudio(250, 100, (i) => (i >= 100 && i < 180 ? 0 : 0.5))
  }

  it('帧 RMS 检测：静音区间 [1.0, 1.8)', () => {
    const iv = detectSilence(signal().data, 100, { thresholdDb: -40, minSilenceSec: 0.05, windowSec: 0.02 })
    expect(iv.length).toBe(1)
    expect(iv[0].startSec).toBeCloseTo(1.0, 5)
    expect(iv[0].endSec).toBeCloseTo(1.8, 5)
  })

  it('阈值区分两档幅度：-40 只认强段，-20 把弱段当静音', () => {
    // 中段 0.05（约 -26 dBFS）：阈值 -40 时不判静音；阈值 -20 时判静音
    const quiet = makeAudio(250, 100, (i) => (i >= 100 && i < 180 ? 0.05 : 0.5))
    expect(detectSilence(quiet.data, 100, { thresholdDb: -40, minSilenceSec: 0.05, windowSec: 0.02 })).toEqual([])
    const iv = detectSilence(quiet.data, 100, { thresholdDb: -20, minSilenceSec: 0.05, windowSec: 0.02 })
    expect(iv.length).toBe(1)
    expect(iv[0].startSec).toBeCloseTo(1.0, 5)
    // 最小时长拉长超过静音段长（0.8s）→ 不产出区间
    expect(detectSilence(signal().data, 100, { thresholdDb: -40, minSilenceSec: 0.9, windowSec: 0.02 })).toEqual([])
  })

  it('删除静音：时长 2.5 → 1.7，保留两段', () => {
    const { audio, removed } = removeSilence(signal(), { thresholdDb: -40, minSilenceSec: 0.05, windowSec: 0.02 })
    expect(removed.length).toBe(1)
    expect(audio.duration).toBeCloseTo(1.7, 5)
    expect(audio.length).toBe(170)
    expect(keepSegments(2.5, [{ startSec: 1, endSec: 1.8 }])).toEqual([
      { startSec: 0, endSec: 1 },
      { startSec: 1.8, endSec: 2.5 },
    ])
  })

  it('按静音切分：段边界与最短段过滤', () => {
    const segs = splitSegments(2.5, [{ startSec: 1, endSec: 1.8 }], 0.5)
    expect(segs).toEqual([
      { startSec: 0, endSec: 1 },
      { startSec: 1.8, endSec: 2.5 },
    ])
    // 最短段 0.9s → 首段 1.0s 保留、次段 0.7s 被滤掉
    const segs2 = splitSegments(2.5, [{ startSec: 1, endSec: 1.8 }], 0.9)
    expect(segs2).toEqual([{ startSec: 0, endSec: 1 }])
  })
})

describe('audio-studio P1 id3', () => {
  function synchsafeEncode(n: number): [number, number, number, number] {
    return [(n >> 21) & 0x7f, (n >> 14) & 0x7f, (n >> 7) & 0x7f, n & 0x7f]
  }

  function frame(id: string, body: number[]): number[] {
    const size = body.length
    return [...id.split('').map((c) => c.charCodeAt(0)), (size >> 24) & 0xff, (size >> 16) & 0xff, (size >> 8) & 0xff, size & 0xff, 0, 0, ...body]
  }

  it('最小 v2.3 夹具：TIT2(UTF-8 中文)/TPE1/APIC 封面', () => {
    const tit2 = frame('TIT2', [3, ...Array.from(new TextEncoder().encode('测试'))])
    const tpe1 = frame('TPE1', [3, 65, 66, 67])
    const apic = frame('APIC', [3, ...'image/png'.split('').map((c) => c.charCodeAt(0)), 0, 3, 0, 1, 2, 3, 4])
    const body = [...tit2, ...tpe1, ...apic]
    const bytes = new Uint8Array([0x49, 0x44, 0x33, 3, 0, 0, ...synchsafeEncode(body.length), ...body])
    expect(hasId3Header(bytes)).toBe(true)
    expect(readSynchsafe(bytes, 6)).toBe(body.length)
    expect(id3TotalSize(bytes)).toBe(10 + body.length)
    const info = parseId3(bytes)
    expect(info).not.toBeNull()
    expect(info!.version).toBe('2.3')
    expect(info!.title).toBe('测试')
    expect(info!.artist).toBe('ABC')
    expect(info!.cover?.mime).toBe('image/png')
    expect([...info!.cover!.data]).toEqual([1, 2, 3, 4])
  })

  it('UTF-16 文本帧（BOM 小端）与 v2.4 TDRC（synchsafe 帧长）', () => {
    const tit2 = frame('TIT2', [1, 0xff, 0xfe, 65, 0, 66, 0])
    const tdrc = frame('TDRC', [3, 50, 48, 49, 55])
    const body = [...tit2, ...tdrc]
    const bytes = new Uint8Array([0x49, 0x44, 0x33, 4, 0, 0, ...synchsafeEncode(body.length), ...body])
    const info = parseId3(bytes)
    expect(info!.version).toBe('2.4')
    expect(info!.title).toBe('AB')
    expect(info!.year).toBe('2017')
  })

  it('无标签 / 坏版本返回 null', () => {
    expect(parseId3(new Uint8Array([0xff, 0xfb, 0x90, 0x00]))).toBeNull()
    const bad = new Uint8Array([0x49, 0x44, 0x33, 5, 0, 0, 0, 0, 0, 0])
    expect(parseId3(bad)).toBeNull()
  })
})

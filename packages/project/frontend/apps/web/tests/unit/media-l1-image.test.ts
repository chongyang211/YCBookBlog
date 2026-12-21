// media-l1-image —— L1 图片域对齐单测（DEV-26 扩面：滤镜像素链 + 锐化 + 波形分桶）
// 口径：C++ 内核（image_l1.cpp / audio_l1.cpp）逐行镜像 TS 实现；中间运算同为 double，
// 无色相旋转时期望逐字节一致；色相经 libm 三角函数，允许 ±1 ulp 级差异（钳制后 ≤1）。
import { readFileSync } from 'node:fs'
import { join } from 'node:path'
import { describe, expect, it } from 'vitest'
import { applyFilterPixel, applyFilterPixels, applySharpen, defaultFilters, type FilterParams } from '../../src/workspaces/image-studio/engine/filters'
import { computePeaks } from '../../src/workspaces/audio-studio/engine/waveform'
import { L1Session } from '../../src/media/engine/l1/session'
import { l1Filter, l1Sharpen } from '../../src/media/engine/l1/image'
import { l1Peaks } from '../../src/media/engine/l1/audio'

const IMG_WASM = readFileSync(join(__dirname, '..', '..', 'public', 'wasm', 'l1', 'box_media_image.wasm'))
const AUD_WASM = readFileSync(join(__dirname, '..', '..', 'public', 'wasm', 'l1', 'box_media_audio.wasm'))

function lcg(seed: number) {
  let s = seed >>> 0
  return () => (s = (s * 1664525 + 1013904223) >>> 0)
}

function randomRgba(pixels: number, seed: number): Uint8ClampedArray {
  const rand = lcg(seed)
  const out = new Uint8ClampedArray(pixels * 4)
  for (let i = 0; i < out.length; i++) out[i] = rand() & 255
  return out
}

function maxDiffU8(a: Uint8ClampedArray | Uint8Array, b: Uint8ClampedArray | Uint8Array): number {
  let m = 0
  for (let i = 0; i < a.length; i++) m = Math.max(m, Math.abs(a[i] - b[i]))
  return m
}

async function imgSession(): Promise<L1Session> {
  return L1Session.fromBytes(IMG_WASM)
}

describe('L1 image 会话', () => {
  it('version=1', async () => {
    expect((await imgSession()).call('box_media_image_version')).toBe(1)
  })

  it('滤镜像素链：六种无色相组合逐字节一致', async () => {
    const s = await imgSession()
    const src = randomRgba(257, 42) // 含奇数像素数，覆盖边界
    const cases: FilterParams[] = [
      { ...defaultFilters(), brightness: 30 },
      { ...defaultFilters(), contrast: -40 },
      { ...defaultFilters(), saturation: 60 },
      { ...defaultFilters(), temperature: 50, grayscale: 80 },
      { ...defaultFilters(), sepia: 100, invert: 30 },
      { ...defaultFilters(), brightness: -20, contrast: 25, saturation: -30, grayscale: 50, sepia: 20, invert: 10 },
    ]
    for (const p of cases) {
      const ts = new Uint8ClampedArray(src)
      applyFilterPixels(ts, p)
      const l1 = l1Filter(s, src, p)
      expect(maxDiffU8(l1, ts), JSON.stringify(p)).toBe(0)
    }
  })

  it('色相旋转：±1 容差（libm 三角函数差异）', async () => {
    const s = await imgSession()
    const src = randomRgba(4096, 77)
    for (const hue of [30, 90, 180, -120]) {
      const p = { ...defaultFilters(), hue }
      const ts = new Uint8ClampedArray(src)
      applyFilterPixels(ts, p)
      const l1 = l1Filter(s, src, p)
      expect(maxDiffU8(l1, ts), `hue=${hue}`).toBeLessThanOrEqual(1)
    }
  })

  it('锐化：3×3 反锐化掩模逐字节一致（含边界收缩）', async () => {
    const s = await imgSession()
    const w = 17
    const h = 13
    const src = randomRgba(w * h, 99)
    for (const amount of [1, 50, 100, 150]) {
      const ts = new Uint8ClampedArray(src)
      applySharpen(ts, w, h, amount)
      const l1 = l1Sharpen(s, src, w, h, amount)
      expect(maxDiffU8(l1, ts), `amount=${amount}`).toBe(0)
    }
  })

  it('锐化 amount=0 原样返回；单像素图不越界', async () => {
    const s = await imgSession()
    const one = randomRgba(1, 5)
    expect(l1Sharpen(s, one, 1, 1, 0)).toBe(one)
    const ts = new Uint8ClampedArray(one)
    applySharpen(ts, 1, 1, 80)
    expect(maxDiffU8(l1Sharpen(s, one, 1, 1, 80), ts)).toBe(0)
  })
})

describe('L1 audio 波形分桶（DEV-26 扩面）', () => {
  it('computePeaks：单/双声道与桶数边界下逐桶一致', async () => {
    const s = await L1Session.fromBytes(AUD_WASM)
    const rand = lcg(31)
    const mono = Float32Array.from({ length: 4096 }, () => (rand() / 0xffffffff) * 2 - 1)
    const stereo = [mono, Float32Array.from(mono, (v) => -v)]
    for (const [chs, buckets] of [
      [[mono], 2000],
      [stereo, 2000],
      [[mono], 3], // 桶数 << 长度
      [stereo, 4096], // 桶数 = 长度
      [[mono], 8192], // 桶数 > 长度（n 钳制到 len）
    ] as const) {
      const ts = computePeaks(chs as Float32Array[], buckets)
      const l1 = l1Peaks(s, chs as Float32Array[], buckets)
      expect(l1.length, `buckets=${buckets}`).toBe(ts.length)
      for (let b = 0; b < ts.length; b++) {
        expect(l1[b].min, `bucket ${b}`).toBe(ts[b].min)
        expect(l1[b].max, `bucket ${b}`).toBe(ts[b].max)
      }
    }
  })

  it('空输入与非法桶数返回空数组（对齐 TS 守卫）', async () => {
    const s = await L1Session.fromBytes(AUD_WASM)
    expect(l1Peaks(s, [], 100)).toEqual([])
    const ch = Float32Array.from([0.5])
    expect(l1Peaks(s, [ch], 0)).toEqual([])
  })
})

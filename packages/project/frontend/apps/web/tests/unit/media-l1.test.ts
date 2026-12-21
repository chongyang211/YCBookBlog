// media-l1 —— L1 音频 wasm 数值对齐单测（DEV-25）
// 对齐口径：C++ 实现（core/src/modules/media/audio/audio_l1.cpp）逐行镜像 TS 引擎
// （workspaces/audio-studio/engine/pcm.ts），同为 IEEE double 中间运算，期望逐样本一致。
import { readFileSync } from 'node:fs'
import { join } from 'node:path'
import { describe, expect, it } from 'vitest'
import { resampleLinear, applyGain, applyFades } from '../../src/workspaces/audio-studio/engine/pcm'
import { L1Session } from '../../src/media/engine/l1/session'
import { l1Resample, l1Gain, l1Fades } from '../../src/media/engine/l1/audio'

const WASM_PATH = join(__dirname, '..', '..', 'public', 'wasm', 'l1', 'box_media_audio.wasm')
const wasmBytes = readFileSync(WASM_PATH)

/** 确定性伪随机（与 Node 基准同族 LCG） */
function lcg(seed: number) {
  let s = seed >>> 0
  return () => ((s = (s * 1664525 + 1013904223) >>> 0), (s / 0xffffffff) * 2 - 1)
}

function maxDiff(a: Float32Array, b: Float32Array): number {
  if (a.length !== b.length) return Number.POSITIVE_INFINITY
  let m = 0
  for (let i = 0; i < a.length; i++) m = Math.max(m, Math.abs(a[i] - b[i]))
  return m
}

describe('L1 audio 会话', () => {
  it('模块可实例化且 version=1', async () => {
    const s = await L1Session.fromBytes(wasmBytes)
    expect(s.call('box_media_audio_version')).toBe(1)
  })

  it('resampleLinear：三种率变换下 C++ 与 TS 逐样本一致', async () => {
    const s = await L1Session.fromBytes(wasmBytes)
    const rand = lcg(7)
    const src = Float32Array.from({ length: 48000 }, rand)
    for (const [sr, dr] of [
      [48000, 44100],
      [48000, 8000],
      [8000, 48000],
      [44100, 48000],
    ] as const) {
      const ts = resampleLinear([src], sr, dr)[0]
      const l1 = l1Resample(s, src, sr, dr)
      expect(l1.length, `${sr}->${dr}`).toBe(ts.length)
      expect(maxDiff(l1, ts), `${sr}->${dr}`).toBe(0)
    }
  })

  it('resample 同率短路返回原数组；长度极短的输入不越界', async () => {
    const s = await L1Session.fromBytes(wasmBytes)
    const tiny = Float32Array.from([0.5, -0.25])
    expect(l1Resample(s, tiny, 8000, 8000)).toBe(tiny)
    const up = l1Resample(s, tiny, 8000, 48000)
    expect(up.length).toBe(12) // 2 样本 @8kHz = 0.25ms → 12 样本 @48kHz
    expect(maxDiff(up, resampleLinear([tiny], 8000, 48000)[0])).toBe(0)
  })

  it('applyGain：增益与 ±1 钳制逐样本一致', async () => {
    const s = await L1Session.fromBytes(wasmBytes)
    const rand = lcg(11)
    const src = Float32Array.from({ length: 1000 }, () => rand() * 3) // 超出 ±1 以覆盖钳制
    const ts = Float32Array.from(src)
    applyGain([ts], 2.5)
    const l1 = l1Gain(s, src, 2.5)
    expect(maxDiff(l1, ts)).toBe(0)
  })

  it('applyFades：淡入首样本 0、淡出尾样本 0，与 TS 逐样本一致', async () => {
    const s = await L1Session.fromBytes(wasmBytes)
    const rand = lcg(13)
    const src = Float32Array.from({ length: 48000 }, rand)
    const ts = Float32Array.from(src)
    applyFades([ts], 48000, 0.5, 0.25)
    const l1 = l1Fades(s, src, 48000, 0.5, 0.25)
    expect(ts[0] === 0).toBe(true) // 淡入首样本归零（-0 亦算）
    expect(ts[ts.length - 1] === 0).toBe(true)
    expect(maxDiff(l1, ts)).toBe(0)
  })

  it('resample 输出容量不足返回负错误码（会话层不抛错）', async () => {
    const s = await L1Session.fromBytes(wasmBytes)
    s.reset()
    const src = Float32Array.from([0, 1, 2, 3])
    const inPtr = s.writeF32(src)
    const rc = s.call('box_media_audio_resample', inPtr, 4, 8000, 48000, inPtr, 4)
    expect(rc).toBe(-1)
  })

  it('会话 bump allocator：op 结束 reset 后游标复用（无持久分配）', async () => {
    const s = await L1Session.fromBytes(wasmBytes)
    const a = Float32Array.from([1, 2, 3, 4])
    const p1 = s.writeF32(a)
    s.reset()
    const p2 = s.writeF32(a)
    expect(p2).toBe(p1)
  })
})

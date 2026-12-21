// 音频工坊批二单测：波形峰值 / 历史存储 / 示例音频 / media.audio 探针
import { describe, expect, it, beforeEach } from 'vitest'
import { computePeaks, waveCacheKey } from '../../src/workspaces/audio-studio/engine/waveform'
import { clearHistory, pushHistory, readHistory } from '../../src/workspaces/audio-studio/store'
import { makeExampleAudio } from '../../src/workspaces/audio-studio/examples'
import { encodeWavBytes } from '../../src/workspaces/audio-studio/engine/wav-writer'
import type { BoxManifest } from 'box-bridge'
import { registerHostModules } from 'box-bridge'
import { audioModules } from '../../src/host/registry'

describe('audio waveform', () => {
  it('computePeaks 分桶数、min/max 对拍（手算小样本）', () => {
    const ch = new Float32Array([0, 0.5, -0.5, 1, -1, 0.25])
    const peaks = computePeaks([ch], 3) // 每桶 2 样本
    expect(peaks.length).toBe(3)
    expect(peaks[0].max).toBeCloseTo(0.5)
    expect(peaks[0].min).toBeCloseTo(0)
    expect(peaks[1].max).toBeCloseTo(1)
    expect(peaks[1].min).toBeCloseTo(-0.5)
    expect(peaks[2].max).toBeCloseTo(0.25)
    expect(peaks[2].min).toBeCloseTo(-1)
    // 双声道聚合
    const two = computePeaks([new Float32Array([1]), new Float32Array([-1])], 1)
    expect(two[0].max).toBeCloseTo(1)
    expect(two[0].min).toBeCloseTo(-1)
    // 边界：空/0 桶
    expect(computePeaks([], 10)).toEqual([])
    expect(computePeaks([ch], 0)).toEqual([])
  })

  it('waveCacheKey 组成文件身份与采样率', () => {
    expect(waveCacheKey('a.mp3', 123, 456, 44100, 4000)).toBe('a.mp3:123:456:44100:4000')
  })
})

describe('audio store 历史', () => {
  beforeEach(() => clearHistory())

  it('pushHistory ≤20 条、lastTs 单调递增、不存音频内容', () => {
    for (let i = 0; i < 25; i++) pushHistory(`f${i}.mp3`, 'convert', 100 + i, 90 + i, 'mp3')
    const list = readHistory()
    expect(list.length).toBe(20)
    expect(list[0].name).toBe('f24.mp3')
    for (let i = 1; i < list.length; i++) expect(list[i - 1].ts).toBeGreaterThan(list[i].ts)
    // 仅元信息：序列化后不含音频字节
    const raw = localStorage.getItem('tb.audiostudio.history') ?? ''
    expect(raw.length).toBeLessThan(4000)
  })
})

describe('audio examples 示例音频', () => {
  it('脚本合成 ≤200KB 且为合法 WAV 头', async () => {
    for (const kind of ['short', 'long'] as const) {
      const f = makeExampleAudio(kind)
      expect(f.size).toBeLessThanOrEqual(200 * 1024)
      expect(f.type).toBe('audio/wav')
      // jsdom Blob 无 arrayBuffer：FileReader 兜底
      const head = await new Promise<ArrayBuffer>((resolve, reject) => {
        const fr = new FileReader()
        fr.onload = () => resolve(fr.result as ArrayBuffer)
        fr.onerror = reject
        fr.readAsArrayBuffer(f.slice(0, 4))
      })
      const bytes = new Uint8Array(head)
      expect(String.fromCharCode(bytes[0], bytes[1], bytes[2], bytes[3])).toBe('RIFF')
    }
    // 短音 3s@8kHz 16bit 单声道 ≈ 44 + 48000
    const short = makeExampleAudio('short')
    expect(short.size).toBe(44 + 3 * 8000 * 2)
  })

  it('encodeWavBytes 直接供示例生成（与 wav-writer 单测互证）', () => {
    expect(encodeWavBytes([new Float32Array(8)], 8000, 16).length).toBe(44 + 16)
  })
})

describe('audio 宿主模块与探针', () => {
  it('音频宿主模块 manifest 注册：工坊入口卡 + 十一个隐藏工具（audio-studio 路由，DEV-19/28 注册表驱动）', () => {
    const manifest = { categories: [], modules: [] } as unknown as BoxManifest
    const merged = registerHostModules(manifest, audioModules)
    expect(merged.modules.length).toBe(12)
    for (const m of merged.modules) {
      expect(m.impl).toBe('host')
      expect(m.ui?.workspace).toBe('audio-studio')
      expect(m.category).toBe('media')
    }
    const tools = merged.modules.filter((m) => m.id !== 'media.audio.studio')
    expect(tools).toHaveLength(11)
    for (const m of tools) {
      expect(m.ui?.hidden).toBe(true)
      expect(m.capabilities).toContain('media.audio')
    }
    expect(merged.modules[0].ui?.hidden).toBeUndefined()
  })

  it('media.audio 探针：jsdom 无 AudioContext → unavailable；注入 AudioContext → available', async () => {
    const { getCapabilityState } = await import('../../src/capabilities')
    // jsdom 默认无 AudioContext
    expect(getCapabilityState('media.audio')).toBe('unavailable')
    // 注入后 available（还原避免污染其他用例）
    const w = window as unknown as Record<string, unknown>
    const had = 'AudioContext' in w
    w.AudioContext = class {}
    expect(getCapabilityState('media.audio')).toBe('available')
    if (!had) delete w.AudioContext
    expect(getCapabilityState('media.audio')).toBe('unavailable')
  })
})

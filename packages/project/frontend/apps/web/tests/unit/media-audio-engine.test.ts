// 音频工坊引擎单测（DEV-14 批一）：PCM 工具 / WAV 头对拍 / MP3 编码回环 / 参数校验 / 处理编排
import { describe, expect, it } from 'vitest'
import { floatToInt16, floatToInt24Packed, mixChannels, resampleLinear, applyGain, applyFades, sliceChannels, silenceChannels, peakOf, dbToGain, gainToDb } from '../../src/workspaces/audio-studio/engine/pcm'
import { encodeWav, encodeWavBytes, estimateWavBytes } from '../../src/workspaces/audio-studio/engine/wav-writer'
import { encodeMp3 } from '../../src/workspaces/audio-studio/engine/mp3-lame'
import { processDecoded, outputSampleRate, validateAudioParams, validateAgainstDuration } from '../../src/workspaces/audio-studio/engine/operations'
import type { DecodedAudio, MergeParams, TrimParams, VolumeParams, ConvertParams } from '../../src/workspaces/audio-studio/engine/types'

function sine(freq: number, seconds: number, rate = 44100, amp = 1): Float32Array {
  const n = Math.round(seconds * rate)
  const out = new Float32Array(n)
  for (let i = 0; i < n; i++) out[i] = Math.sin((2 * Math.PI * freq * i) / rate) * amp
  return out
}

function decoded(data: Float32Array[], rate: number): DecodedAudio {
  return { sampleRate: rate, channels: data.length, length: data[0].length, duration: data[0].length / rate, data }
}

describe('audio pcm 工具', () => {
  it('峰值与分贝换算', () => {
    expect(peakOf([new Float32Array([0.5, -0.25])])).toBeCloseTo(0.5)
    expect(dbToGain(0)).toBe(1)
    expect(dbToGain(-6)).toBeCloseTo(10 ** (-6 / 20))
    expect(gainToDb(1)).toBe(0)
    expect(gainToDb(0.5)).toBeCloseTo(20 * Math.log10(0.5))
    expect(gainToDb(0)).toBe(-Infinity)
  })

  it('mixChannels 双→单取均值、单→双复制', () => {
    const two = [new Float32Array([1, -1]), new Float32Array([0, 0.5])]
    const mono = mixChannels(two, 1)
    expect(mono.length).toBe(1)
    expect(mono[0][0]).toBeCloseTo(0.5)
    expect(mono[0][1]).toBeCloseTo(-0.25)
    const back = mixChannels(mono, 2)
    expect(back.length).toBe(2)
    expect(back[0][0]).toBeCloseTo(0.5)
    expect(back[1][0]).toBeCloseTo(0.5)
    // 已符合则原样返回
    expect(mixChannels(mono, 1)).toBe(mono)
    expect(mixChannels(two, 2)).toBe(two)
  })

  it('resampleLinear 长度换算与常量信号保持', () => {
    const half = resampleLinear([sine(440, 1, 44100)], 44100, 22050)
    expect(half[0].length).toBe(22050)
    const up = resampleLinear([new Float32Array(48000).fill(0.3)], 48000, 44100)
    expect(up[0].length).toBe(44100)
    for (const v of up[0]) expect(v).toBeCloseTo(0.3, 5)
    // 同率原样返回
    const same = [new Float32Array(10)]
    expect(resampleLinear(same, 44100, 44100)).toBe(same)
  })

  it('applyGain 钳制 ±1，applyFades 首样本 0 起、尾样本 0 止', () => {
    const ch = new Float32Array([2, -2, 0.5])
    applyGain([ch], 2)
    expect(Array.from(ch)).toEqual([1, -1, 1])
    const fades = new Float32Array(100).fill(1)
    applyFades([fades], 100, 0.2, 0.2) // 20 样本淡入淡出
    expect(fades[0]).toBe(0)
    expect(fades[99]).toBe(0)
    expect(fades[25]).toBeCloseTo(1)
    expect(fades[10]).toBeCloseTo(0.5)
  })

  it('sliceChannels 与静音段长度', () => {
    const ch = new Float32Array([0, 1, 2, 3, 4])
    const cut = sliceChannels([ch], 1, 4)
    expect(Array.from(cut[0])).toEqual([1, 2, 3])
    const gap = silenceChannels(44100, 2, 500)
    expect(gap.length).toBe(2)
    expect(gap[0].length).toBe(22050)
    expect(gap[0].every((v) => v === 0)).toBe(true)
  })

  it('量化：Int16 钳制取整、Int24 三字节小端', () => {
    expect(Array.from(floatToInt16(new Float32Array([1.5, -1.5, 0.0039])))).toEqual([32767, -32767, 128])
    const packed = floatToInt24Packed(new Float32Array([1, -1]))
    expect(packed.length).toBe(6)
    // 8388607 = 0x7F FF FF → 小端 FF FF 7F
    expect(Array.from(packed.slice(0, 3))).toEqual([0xff, 0xff, 0x7f])
    // -8388607 → 小端 01 00 80（补码 FFFFFF81 截 24 位）
    expect(Array.from(packed.slice(3, 6))).toEqual([0x01, 0x00, 0x80])
  })
})

describe('audio wav-writer', () => {
  it('16-bit 单声道头字节正确', () => {
    const frames = 100
    const ch = [new Float32Array(frames).fill(0.5)]
    const blob = encodeWav(ch, 44100, 16)
    expect(blob.type).toBe('audio/wav')
    expect(blob.size).toBe(44 + frames * 2)
    const bytes = encodeWavBytes(ch, 44100, 16)
    expect(bytes.length).toBe(44 + frames * 2)
    expect(String.fromCharCode(bytes[0], bytes[1], bytes[2], bytes[3])).toBe('RIFF')
  })

  it('RIFF 头字段逐项对拍（16/24-bit、双声道）', async () => {
    const frames = 10
    const two = [new Float32Array(frames).fill(0.1), new Float32Array(frames).fill(-0.1)]
    const buf = encodeWavBytes(two, 48000, 16).slice().buffer as ArrayBuffer
    const v = new DataView(buf)
    const str = (o: number, n: number) => String.fromCharCode(...new Uint8Array(buf, o, n))
    expect(str(0, 4)).toBe('RIFF')
    expect(v.getUint32(4, true)).toBe(36 + frames * 2 * 2)
    expect(str(8, 4)).toBe('WAVE')
    expect(str(12, 4)).toBe('fmt ')
    expect(v.getUint32(16, true)).toBe(16)
    expect(v.getUint16(20, true)).toBe(1) // PCM
    expect(v.getUint16(22, true)).toBe(2) // channels
    expect(v.getUint32(24, true)).toBe(48000)
    expect(v.getUint32(28, true)).toBe(48000 * 4) // byteRate
    expect(v.getUint16(32, true)).toBe(4) // blockAlign
    expect(v.getUint16(34, true)).toBe(16)
    expect(str(36, 4)).toBe('data')
    expect(v.getUint32(40, true)).toBe(frames * 4)
    // 样本载荷：第一帧左声道 0.1*32767≈3277
    expect(v.getInt16(44, true)).toBeCloseTo(3277, 0)

    const mono24 = encodeWavBytes([new Float32Array(frames).fill(1)], 44100, 24).slice().buffer as ArrayBuffer
    const v24 = new DataView(mono24)
    expect(v24.getUint16(34, true)).toBe(24)
    expect(v24.getUint32(40, true)).toBe(frames * 3)
    expect(mono24.byteLength).toBe(44 + frames * 3)
  })

  it('非法位深报错；体积预估口径', () => {
    expect(() => encodeWav([new Float32Array(8)], 44100, 8 as 16 | 24)).toThrow('位深')
    expect(estimateWavBytes(44100, 2, 16, 60)).toBe(44 + 44100 * 2 * 2 * 60)
  })
})

describe('audio mp3-lame', () => {
  it('单声道 1s 正弦 128k 编码体积与码率同量级，进度推进', async () => {
    const prog: number[] = []
    const blob = await encodeMp3([sine(440, 1)], 44100, 128, (f) => prog.push(f))
    // 1s @128k ≈ 16000 bytes（含帧开销容差 ±40%）
    expect(blob.size).toBeGreaterThan(9600)
    expect(blob.size).toBeLessThan(22400)
    expect(blob.type).toBe('audio/mpeg')
    expect(prog.length).toBeGreaterThan(0)
    expect(prog[prog.length - 1]).toBe(1)
  })

  it('双声道编码可用', async () => {
    const blob = await encodeMp3([sine(440, 0.1), sine(880, 0.1)], 48000, 192)
    // 0.1s @192k ≈ 2400 bytes
    expect(blob.size).toBeGreaterThan(1000)
    expect(blob.size).toBeLessThan(6000)
  })
})

describe('audio operations 校验与编排', () => {
  const d1 = decoded([sine(440, 2, 44100, 0.8)], 44100)

  it('静态参数校验边界', () => {
    expect(validateAudioParams('convert', { format: 'm4a', bitrate: 128, sampleRate: 0, channels: 0 } as ConvertParams)).toContain('仅支持 WAV')
    expect(validateAudioParams('convert', { format: 'mp3', bitrate: 64 as never, sampleRate: 0, channels: 0 })).toContain('码率')
    expect(validateAudioParams('convert', { format: 'mp3', bitrate: 128, sampleRate: 44101, channels: 0 } as ConvertParams)).toContain('采样率')
    expect(validateAudioParams('trim', { start: 1, end: 0.5, fadeIn: 0, fadeOut: 0, format: 'mp3', bitrate: 128 } as TrimParams)).toContain('大于')
    expect(validateAudioParams('trim', { start: -1, end: 1, fadeIn: 0, fadeOut: 0, format: 'mp3', bitrate: 128 } as TrimParams)).toContain('为负')
    expect(validateAudioParams('volume', { gainDb: 30, normalize: false, targetPeakDb: -1, format: 'mp3', bitrate: 128 } as VolumeParams)).toContain('增益范围')
    expect(validateAudioParams('volume', { gainDb: 0, normalize: false, targetPeakDb: 2, format: 'mp3', bitrate: 128 } as VolumeParams)).toContain('目标峰值')
    expect(validateAudioParams('merge', { segments: [], targetSampleRate: 0, targetChannels: 0, gapMs: 0, format: 'mp3', bitrate: 128 } as MergeParams)).toContain('至少选择一段')
    expect(validateAudioParams('merge', { segments: new Array(21).fill({}), targetSampleRate: 0, targetChannels: 0, gapMs: 0, format: 'mp3', bitrate: 128 } as MergeParams)).toContain('段数')
    expect(validateAudioParams('merge', { segments: [{}, {}], targetSampleRate: 0, targetChannels: 0, gapMs: 6000, format: 'mp3', bitrate: 128 } as MergeParams)).toContain('静音')
  })

  it('解码后校验（duration）', () => {
    expect(validateAgainstDuration('trim', { start: 1, end: 3, fadeIn: 0, fadeOut: 0, format: 'mp3', bitrate: 128 } as TrimParams, d1)).toContain('超出')
    expect(validateAgainstDuration('trim', { start: 0, end: 2, fadeIn: 1, fadeOut: 2, format: 'mp3', bitrate: 128 } as TrimParams, d1)).toContain('小于')
    expect(validateAgainstDuration('trim', { start: 0, end: 1, fadeIn: 0, fadeOut: 0, format: 'mp3', bitrate: 128 } as TrimParams, d1)).toBeNull()
  })

  it('processDecoded convert：重采样+声道统一', () => {
    const out = processDecoded('convert', { format: 'wav', bitrate: 128, sampleRate: 22050, channels: 1 } as ConvertParams, [decoded([sine(440, 1, 44100)], 44100)])
    expect(out.length).toBe(1)
    expect(out[0].length).toBe(22050)
  })

  it('convert 重采样后编码头按目标采样率写（回归：此前仍按原采样率写头导致变调）', async () => {
    const input = decoded([sine(440, 1, 44100)], 44100)
    const p: ConvertParams = { format: 'wav', bitrate: 128, sampleRate: 22050, channels: 1 }
    const out = processDecoded('convert', p, [input])
    const rate = outputSampleRate('convert', p, [input])
    expect(rate).toBe(22050)
    // 其它操作不改采样率
    expect(outputSampleRate('trim', { start: 0, end: 1, fadeIn: 0, fadeOut: 0, format: 'wav', bitrate: 128 } as TrimParams, [input])).toBe(44100)
    // 编码器（encodeAudio 的 wav 分支就是 encodeWavBytes）必须拿到这个采样率：WAV 头第 24 字节起的小端 uint32
    const bytes = encodeWavBytes(out, rate, 16)
    expect(new DataView(bytes.buffer, bytes.byteOffset, bytes.byteLength).getUint32(24, true)).toBe(22050)
  })

  it('processDecoded trim：裁剪长度与淡入淡出', () => {
    const src = new Float32Array(88200).fill(0.9) // 2s @44100
    const out = processDecoded('trim', { start: 0.5, end: 1.5, fadeIn: 0.1, fadeOut: 0.1, format: 'mp3', bitrate: 128 } as TrimParams, [decoded([src], 44100)])
    expect(out[0].length).toBe(44100)
    expect(out[0][0]).toBe(0)
    expect(out[0][out[0].length - 1]).toBe(0)
    expect(out[0][22050]).toBeCloseTo(0.9)
  })

  it('processDecoded merge：统一采样率+段间静音+输出时长', () => {
    const p: MergeParams = { segments: [{}, {}], targetSampleRate: 22050, targetChannels: 1, gapMs: 500, format: 'mp3', bitrate: 128 }
    const a = decoded([sine(440, 1, 44100)], 44100)
    const b = decoded([sine(880, 1, 22050)], 22050)
    const out = processDecoded('merge', p, [a, b])
    expect(out.length).toBe(1)
    // 1s@22050 + 500ms 静音 + 1s@22050
    expect(out[0].length).toBe(22050 + 11025 + 22050)
    // 段间静音中点为 0
    expect(out[0][22050 + 5500]).toBe(0)
  })

  it('processDecoded volume：normalize 两遍法与超峰拒绝', () => {
    const p: VolumeParams = { gainDb: 0, normalize: true, targetPeakDb: -1, format: 'mp3', bitrate: 128 }
    const out = processDecoded('volume', p, [decoded([new Float32Array([0.5, -0.5])], 44100)])
    expect(peakOf(out)).toBeCloseTo(dbToGain(-1), 2)
    // gainDb 路径超峰 → 拒绝
    const boom: VolumeParams = { gainDb: 12, normalize: false, targetPeakDb: -1, format: 'mp3', bitrate: 128 }
    expect(() => processDecoded('volume', boom, [decoded([new Float32Array([0.9])], 44100)])).toThrow('超过 0 dBFS')
  })
})

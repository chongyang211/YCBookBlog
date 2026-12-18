// audio-studio/engine/mix —— 多轨混音（DEV-17 批二）
// ≥2 轨（上限 4，Q10）：各轨音量（线性增益）/左右平衡/起始偏移；
// 叠加后软限幅（软膝压：|x|≤0.8 线性直通，超限 tanh 压缩），输出峰值 ≤ 1（0 dBFS）
// 布局/平衡/限幅为纯函数；混音主入口同步执行（输入上限沿用单文件 ≤300MB/2h）

import { resampleLinear } from './pcm'
import type { DecodedAudio } from './types'

/** 混音轨数上限 */
export const MIX_MAX_TRACKS = 4

/** 软限幅拐点（线性区上界） */
export const SOFT_CLIP_KNEE = 0.8

export interface MixTrack {
  audio: DecodedAudio
  /** 线性增益 0..2（1=不变） */
  gain: number
  /** -1（全左）..1（全右） */
  balance: number
  /** 起始偏移秒 ≥0 */
  offsetSec: number
}

/** 输入校验（轨数/增益/平衡/偏移） */
export function checkMixTracks(tracks: MixTrack[]): string | null {
  if (tracks.length < 2) return '混音至少需要 2 条音轨'
  if (tracks.length > MIX_MAX_TRACKS) return `混音轨数超过上限（${MIX_MAX_TRACKS}）`
  for (const t of tracks) {
    if (!Number.isFinite(t.gain) || t.gain < 0 || t.gain > 2) return '音量增益须在 0–2 之间'
    if (!Number.isFinite(t.balance) || t.balance < -1 || t.balance > 1) return '声道平衡须在 -1 到 1 之间'
    if (!Number.isFinite(t.offsetSec) || t.offsetSec < 0) return '起始偏移不能为负'
  }
  return null
}

/** 平衡系数：返回 [左系数, 右系数]（线性 pan，-1 全左、1 全右） */
export function balanceFactors(balance: number): [number, number] {
  const b = Math.min(1, Math.max(-1, balance))
  return [b < 0 ? 1 : 1 - b, b > 0 ? 1 : 1 + b]
}

/** 软限幅（单样本）：线性区直通，超拐点 tanh 压缩到 <1 */
export function softClip(x: number): number {
  const a = Math.abs(x)
  if (a <= SOFT_CLIP_KNEE) return x
  const y = SOFT_CLIP_KNEE + (1 - SOFT_CLIP_KNEE) * Math.tanh((a - SOFT_CLIP_KNEE) / (1 - SOFT_CLIP_KNEE))
  return x < 0 ? -y : y
}

/** 目标声轨数：任一轨为立体声则输出立体声，否则单声道 */
export function mixTargetChannels(tracks: MixTrack[]): 1 | 2 {
  return tracks.some((t) => t.audio.channels >= 2) ? 2 : 1
}

/** 输出总长样本数：max(各轨 offset + length) */
export function mixTotalLength(tracks: MixTrack[], sampleRate: number): number {
  return Math.max(...tracks.map((t) => Math.round(t.offsetSec * sampleRate) + t.audio.length))
}

/** 归一化轨到目标采样率/声道数（重采样 + 单↔双转换由调用方 pcm 工具完成后回填） */
export function normalizeTrack(track: MixTrack, targetRate: number, targetChannels: 1 | 2): Float32Array[] {
  const resampled = resampleLinear(track.audio.data, track.audio.sampleRate, targetRate)
  if (targetChannels === 1) {
    if (resampled.length === 1) return resampled
    const out = new Float32Array(resampled[0].length)
    for (let i = 0; i < out.length; i++) {
      let s = 0
      for (const ch of resampled) s += ch[i]
      out[i] = s / resampled.length
    }
    return [out]
  }
  if (resampled.length === 2) return resampled
  return [resampled[0], resampled[0]]
}

/**
 * 混音主入口：全部轨对齐到首轨采样率 → 增益/平衡/偏移逐样本叠加 → 软限幅
 * 输出声道：任一轨立体声 → 立体声；否则单声道
 */
export function mixDown(tracks: MixTrack[]): DecodedAudio {
  const err = checkMixTracks(tracks)
  if (err) throw new Error(err)
  const sampleRate = tracks[0].audio.sampleRate
  const targetChannels = mixTargetChannels(tracks)
  const total = mixTotalLength(tracks, sampleRate)
  const out = Array.from({ length: targetChannels }, () => new Float32Array(total))
  for (const t of tracks) {
    const norm = normalizeTrack(t, sampleRate, targetChannels)
    const [lg, rg] = balanceFactors(t.balance)
    const gains = targetChannels === 2 ? [lg, rg] : [1]
    const offset = Math.round(t.offsetSec * sampleRate)
    for (let c = 0; c < targetChannels; c++) {
      const g = t.gain * gains[c]
      const src = norm[c]
      const dst = out[c]
      for (let i = 0; i < src.length; i++) {
        dst[offset + i] += src[i] * g
      }
    }
  }
  for (const ch of out) {
    for (let i = 0; i < ch.length; i++) ch[i] = softClip(ch[i])
  }
  return {
    sampleRate,
    channels: targetChannels,
    length: total,
    duration: total / sampleRate,
    data: out,
  }
}

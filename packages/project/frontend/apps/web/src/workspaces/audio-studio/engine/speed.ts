// audio-studio/engine/speed —— 音频变速（DEV-17 批二）
// P1 口径（Q2 拍板）：仅「变速变调」——重采样实现，时长变 1/rate 倍、音调随倍率升降
// 「变速不变调」（WSOLA/时间拉伸）为 P2，不在本文件

import { resampleLinear } from './pcm'
import type { DecodedAudio } from './types'

/** 变速倍率边界 */
export const SPEED_MIN_RATE = 0.25
export const SPEED_MAX_RATE = 4

export function checkSpeedRate(rate: number): string | null {
  if (!Number.isFinite(rate) || rate < SPEED_MIN_RATE || rate > SPEED_MAX_RATE) {
    return `变速倍率须在 ${SPEED_MIN_RATE}×–${SPEED_MAX_RATE}× 之间`
  }
  return null
}

/** 变速后时长（秒） */
export function speedDuration(durationSec: number, rate: number): number {
  return durationSec / rate
}

/**
 * 变速变调核心：把 srcRate/rate 当目标采样率重采样（样本数变 1/rate），
 * 再按原采样率播放 → 时长 / rate、音调 × rate
 */
export function applySpeed(audio: DecodedAudio, rate: number): DecodedAudio {
  const err = checkSpeedRate(rate)
  if (err) throw new Error(err)
  if (rate === 1) return audio
  const data = resampleLinear(audio.data, audio.sampleRate, audio.sampleRate / rate)
  const length = data[0]?.length ?? 0
  return {
    sampleRate: audio.sampleRate,
    channels: audio.channels,
    length,
    duration: length / audio.sampleRate,
    data,
  }
}

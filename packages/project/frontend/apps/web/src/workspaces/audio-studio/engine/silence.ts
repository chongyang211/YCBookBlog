// audio-studio/engine/silence —— 静音检测 / 删除静音 / 按静音切分（DEV-17 批二）
// 滑动窗（默认 20ms，帧移=窗长）RMS → dBFS；低于阈值且持续 ≥ 最小静音时长记为静音区间
// 删除静音 = 丢弃静音段拼接其余；按静音切分 = 输出非静音段边界（可批量导出）

import type { DecodedAudio } from './types'

export interface SilenceOptions {
  /** 静音判定阈值 dBFS（默认 -40） */
  thresholdDb: number
  /** 最小静音时长秒（默认 0.5） */
  minSilenceSec: number
  /** 分析窗长秒（默认 0.02） */
  windowSec?: number
}

export interface SilenceInterval {
  /** 秒 */
  startSec: number
  endSec: number
}

/** 滑动窗 RMS → dBFS 帧序列（多声道先均值下混） */
export function frameRmsDb(channels: Float32Array[], sampleRate: number, windowSec = 0.02): number[] {
  const len = channels[0].length
  const win = Math.max(1, Math.round(windowSec * sampleRate))
  const frames: number[] = []
  for (let start = 0; start < len; start += win) {
    const end = Math.min(len, start + win)
    let sum = 0
    for (let i = start; i < end; i++) {
      let v = 0
      for (const ch of channels) v += ch[i]
      v /= channels.length
      sum += v * v
    }
    const n = end - start
    const rms = Math.sqrt(sum / n)
    frames.push(rms > 0 ? 20 * Math.log10(rms) : -Infinity)
  }
  return frames
}

/** 检测静音区间：帧 dB 连续 ≤ 阈值且总时长 ≥ minSilenceSec */
export function detectSilence(channels: Float32Array[], sampleRate: number, options: SilenceOptions): SilenceInterval[] {
  const threshold = options.thresholdDb
  const minFrames = Math.max(1, Math.round((options.minSilenceSec * sampleRate) / (options.windowSec ?? 0.02) / sampleRate))
  const win = Math.max(1, Math.round((options.windowSec ?? 0.02) * sampleRate))
  const frames = frameRmsDb(channels, sampleRate, options.windowSec ?? 0.02)
  const intervals: SilenceInterval[] = []
  let runStart = -1
  for (let f = 0; f < frames.length; f++) {
    const silent = frames[f] <= threshold
    if (silent && runStart < 0) runStart = f
    if ((!silent || f === frames.length - 1) && runStart >= 0) {
      // 结束帧：silent 且是最后一帧时包含本帧
      const runEnd = silent && f === frames.length - 1 ? f + 1 : f
      if (runEnd - runStart >= minFrames) {
        intervals.push({ startSec: (runStart * win) / sampleRate, endSec: (runEnd * win) / sampleRate })
      }
      runStart = -1
    }
  }
  return intervals
}

/** 删除静音：把 [0,length] 去掉全部静音区间后剩余部分（秒边界） */
export function keepSegments(totalSec: number, silence: SilenceInterval[], minSegmentSec = 0.05): SilenceInterval[] {
  const kept: SilenceInterval[] = []
  let cursor = 0
  for (const s of silence) {
    const segEnd = Math.min(totalSec, s.startSec)
    if (segEnd - cursor >= minSegmentSec) kept.push({ startSec: cursor, endSec: segEnd })
    cursor = Math.max(cursor, s.endSec)
  }
  if (totalSec - cursor >= minSegmentSec) kept.push({ startSec: cursor, endSec: totalSec })
  return kept
}

/** 按静音切分：返回有声段边界（段长 ≥ minSegmentSec 才保留） */
export function splitSegments(totalSec: number, silence: SilenceInterval[], minSegmentSec = 0.5): SilenceInterval[] {
  return keepSegments(totalSec, silence, minSegmentSec)
}

/** 对解码音频执行删除静音（返回新 DecodedAudio） */
export function removeSilence(audio: DecodedAudio, options: SilenceOptions): { audio: DecodedAudio; removed: SilenceInterval[] } {
  const silence = detectSilence(audio.data, audio.sampleRate, options)
  const kept = keepSegments(audio.duration, silence)
  const segs = kept.map((k) => ({
    start: Math.round(k.startSec * audio.sampleRate),
    end: Math.round(k.endSec * audio.sampleRate),
  }))
  const outLen = segs.reduce((s, x) => s + (x.end - x.start), 0)
  const data = audio.data.map((ch) => {
    const out = new Float32Array(outLen)
    let p = 0
    for (const seg of segs) {
      out.set(ch.subarray(seg.start, seg.end), p)
      p += seg.end - seg.start
    }
    return out
  })
  return {
    audio: {
      sampleRate: audio.sampleRate,
      channels: audio.channels,
      length: outLen,
      duration: outLen / audio.sampleRate,
      data,
    },
    removed: silence,
  }
}

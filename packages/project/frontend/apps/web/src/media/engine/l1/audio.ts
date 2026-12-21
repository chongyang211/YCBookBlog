// media/engine/l1/audio —— 音频域 L1 类型化封装（DEV-25）
// 单域单通道接口：多声道由调用方逐声道循环（与 TS 引擎的 channels.map 口径一致）
import { createMediaError } from '../../core/errors'
import type { L1Session } from './session'

function fail(rc: number, op: string): never {
  if (rc === -1) throw createMediaError('OUT_OF_MEMORY', `${op}: 输出缓冲不足`)
  throw createMediaError('PARAM_INVALID', `${op}: rc=${rc}`)
}

/** 线性插值重采样（对齐 pcm.ts resampleLinear） */
export function l1Resample(session: L1Session, ch: Float32Array, srcRate: number, dstRate: number): Float32Array {
  if (!Number.isFinite(dstRate) || dstRate <= 0 || dstRate === srcRate || !srcRate) return ch
  const srcLen = ch.length
  const outLen = Math.max(1, Math.round((srcLen * dstRate) / srcRate))
  session.reset()
  const inPtr = session.writeF32(ch)
  const outPtr = session.alloc(outLen * 4)
  const rc = session.call('box_media_audio_resample', inPtr, srcLen, srcRate, dstRate, outPtr, outLen)
  if (rc < 0) fail(rc, 'resample')
  return session.readF32(outPtr, rc)
}

/** 增益（原地语义 → 返回新数组，避免调用方数据被意外修改） */
export function l1Gain(session: L1Session, ch: Float32Array, gain: number): Float32Array {
  session.reset()
  const ptr = session.writeF32(ch)
  const rc = session.call('box_media_audio_gain', ptr, ch.length, gain)
  if (rc < 0) fail(rc, 'gain')
  return session.readF32(ptr, ch.length)
}

/** 线性淡入淡出（返回新数组） */
export function l1Fades(session: L1Session, ch: Float32Array, sampleRate: number, fadeInSec: number, fadeOutSec: number): Float32Array {
  session.reset()
  const ptr = session.writeF32(ch)
  const rc = session.call('box_media_audio_fades', ptr, ch.length, sampleRate, fadeInSec, fadeOutSec)
  if (rc < 0) fail(rc, 'fades')
  return session.readF32(ptr, ch.length)
}

/** 波形分桶峰值（对齐 waveform.ts computePeaks；channels 长度须一致） */
export function l1Peaks(
  session: L1Session,
  channels: Float32Array[],
  buckets: number,
): Array<{ min: number; max: number }> {
  if (!channels.length || buckets <= 0) return []
  const len = channels[0].length
  session.reset()
  // 布局：各声道首尾相接（与 C 侧约定一致）
  const flat = new Float32Array(len * channels.length)
  channels.forEach((ch, i) => flat.set(ch, i * len))
  const dataPtr = session.writeF32(flat)
  const outPtr = session.alloc(buckets * 2 * 4)
  const rc = session.call('box_media_audio_peaks', dataPtr, flat.length, channels.length, buckets, outPtr)
  if (rc < 0) fail(rc, 'peaks')
  const raw = session.readF32(outPtr, rc * 2)
  const out: Array<{ min: number; max: number }> = []
  for (let b = 0; b < rc; b++) out.push({ min: raw[b * 2], max: raw[b * 2 + 1] })
  return out
}

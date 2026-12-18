// audio-studio/engine/pcm —— PCM 纯函数工具（DEV-14 批一）
// 声道转换 / 线性插值重采样（P0 口径，降采样有混叠，UI 需标注）/ 增益 / 淡入淡出 / 峰值 / 量化

/* ---- 峰值与分贝 ---- */

export function peakOf(channels: Float32Array[]): number {
  let peak = 0
  for (const ch of channels) {
    for (let i = 0; i < ch.length; i++) {
      const a = Math.abs(ch[i])
      if (a > peak) peak = a
    }
  }
  return peak
}

export function dbToGain(db: number): number {
  return Math.pow(10, db / 20)
}

export function gainToDb(gain: number): number {
  if (gain <= 0) return -Infinity
  return 20 * Math.log10(gain)
}

/* ---- 声道转换 ---- */

/** 双→单取均值；单→双复制；已符合则原样返回 */
export function mixChannels(channels: Float32Array[], target: 1 | 2): Float32Array[] {
  if (target === 1) {
    if (channels.length === 1) return channels
    const out = new Float32Array(channels[0].length)
    for (let i = 0; i < out.length; i++) {
      let s = 0
      for (const ch of channels) s += ch[i]
      out[i] = s / channels.length
    }
    return [out]
  }
  if (channels.length === 2) return channels
  return [channels[0], channels[0]]
}

/* ---- 线性插值重采样 ---- */

export function resampleLinear(channels: Float32Array[], srcRate: number, dstRate: number): Float32Array[] {
  if (!Number.isFinite(dstRate) || dstRate <= 0 || dstRate === srcRate || !srcRate) return channels
  const srcLen = channels[0].length
  const outLen = Math.max(1, Math.round((srcLen * dstRate) / srcRate))
  const step = srcRate / dstRate
  return channels.map((ch) => {
    const out = new Float32Array(outLen)
    for (let i = 0; i < outLen; i++) {
      const pos = i * step
      const i0 = Math.floor(pos)
      const frac = pos - i0
      const a = ch[Math.min(i0, srcLen - 1)]
      const b = ch[Math.min(i0 + 1, srcLen - 1)]
      out[i] = a + (b - a) * frac
    }
    return out
  })
}

/* ---- 增益与淡入淡出（原地应用，钳制 ±1） ---- */

export function applyGain(channels: Float32Array[], gain: number): void {
  for (const ch of channels) {
    for (let i = 0; i < ch.length; i++) {
      const v = ch[i] * gain
      ch[i] = v > 1 ? 1 : v < -1 ? -1 : v
    }
  }
}

/** 线性淡入淡出：淡入首样本=0 起，淡出尾样本=0 止 */
export function applyFades(channels: Float32Array[], sampleRate: number, fadeInSec: number, fadeOutSec: number): void {
  const len = channels[0].length
  const inN = Math.min(len, Math.round(Math.max(0, fadeInSec) * sampleRate))
  const outN = Math.min(len, Math.round(Math.max(0, fadeOutSec) * sampleRate))
  for (const ch of channels) {
    for (let i = 0; i < inN; i++) ch[i] *= i / inN
    for (let k = 0; k < outN; k++) ch[len - 1 - k] *= k / outN
  }
}

/* ---- 裁剪（选区拷贝） ---- */

export function sliceChannels(channels: Float32Array[], startSample: number, endSample: number): Float32Array[] {
  const s = Math.max(0, Math.min(channels[0].length, Math.round(startSample)))
  const e = Math.max(s, Math.min(channels[0].length, Math.round(endSample)))
  return channels.map((ch) => ch.slice(s, e))
}

/** 静音段（拼接间隙） */
export function silenceChannels(sampleRate: number, channels: 1 | 2, ms: number): Float32Array[] {
  const len = Math.max(0, Math.round((sampleRate * ms) / 1000))
  return Array.from({ length: channels }, () => new Float32Array(len))
}

/* ---- 量化 ---- */

export function floatToInt16(x: Float32Array): Int16Array {
  const out = new Int16Array(x.length)
  for (let i = 0; i < x.length; i++) {
    const v = Math.max(-1, Math.min(1, x[i]))
    out[i] = Math.round(v * 32767)
  }
  return out
}

/** Float32 → 24-bit 打包小端（每样本 3 字节） */
export function floatToInt24Packed(x: Float32Array): Uint8Array {
  const out = new Uint8Array(x.length * 3)
  for (let i = 0; i < x.length; i++) {
    const v = Math.max(-1, Math.min(1, x[i]))
    const n = Math.round(v * 8388607)
    out[i * 3] = n & 0xff
    out[i * 3 + 1] = (n >> 8) & 0xff
    out[i * 3 + 2] = (n >> 16) & 0xff
  }
  return out
}

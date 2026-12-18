// audio-studio/engine/waveform —— 波形分桶峰值（DEV-14 批二）
// 每桶跨声道取 min/max；桶数固定时缩放由 UI 层插值

export interface PeakBucket {
  min: number
  max: number
}

/** 全声道混合分桶峰值（不落地拷贝，遍历时跨声道聚合） */
export function computePeaks(channels: Float32Array[], buckets: number): PeakBucket[] {
  if (!channels.length || buckets <= 0) return []
  const len = channels[0].length
  const n = Math.min(buckets, Math.max(1, len))
  const per = len / n
  const out: PeakBucket[] = []
  for (let b = 0; b < n; b++) {
    const from = Math.floor(b * per)
    const to = Math.min(len, Math.max(from + 1, Math.floor((b + 1) * per)))
    let min = 1
    let max = -1
    for (const ch of channels) {
      for (let i = from; i < to; i++) {
        const v = ch[i]
        if (v < min) min = v
        if (v > max) max = v
      }
    }
    out.push({ min, max })
  }
  return out
}

/** 峰值缓存 key（spec §3.5 口径：文件身份 + 采样率 + 桶数；不存音频） */
export function waveCacheKey(name: string, size: number, lastModified: number, sampleRate: number, buckets: number): string {
  return `${name}:${size}:${lastModified}:${sampleRate}:${buckets}`
}

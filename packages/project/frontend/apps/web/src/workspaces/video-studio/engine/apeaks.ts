// video-studio/engine/apeaks —— 视频音轨波形峰值（DEV-16 批二，spec §8.1 Q10）
// AudioSampleSink 流式解码，边解边分桶（不驻留整段 PCM）；与 audio-studio PeakBucket 同构

import type { PeakBucket } from '../../audio-studio/engine/waveform'
import { disposeMedia, openInput } from './media-engine'

/** 流式分桶峰值（无声视频返回空数组 → 调用方给空波形占位） */
export async function audioPeaksFromVideo(
  file: Blob,
  buckets: number,
  signal?: AbortSignal,
): Promise<PeakBucket[]> {
  const input = await openInput(file)
  try {
    const m = await import('mediabunny')
    const track = await input.getPrimaryAudioTrack()
    if (!track) return []
    // 时长：先元数据，取不到再逐轨核算（用于秒→桶映射）
    let duration = await input.getDurationFromMetadata()
    if (!duration || duration <= 0) duration = await input.computeDuration()
    if (!duration || duration <= 0) return []
    const n = Math.max(1, Math.min(4000, Math.round(buckets)))
    const out: PeakBucket[] = Array.from({ length: n }, () => ({ min: 1, max: -1 }))
    const sink = new m.AudioSampleSink(track as never)
    for await (const sample of sink.samples()) {
      if (signal?.aborted) {
        sample.close()
        throw new DOMException('已取消', 'AbortError')
      }
      const ch = sample.numberOfChannels
      const startTs = sample.timestamp
      const dur = sample.duration
      for (let c = 0; c < ch; c++) {
        const size = sample.allocationSize({ format: 'f32-planar', planeIndex: c })
        const buf = new Float32Array(size / 4)
        sample.copyTo(buf, { format: 'f32-planar', planeIndex: c })
        const from = Math.max(0, Math.floor((startTs / duration) * n))
        const to = Math.min(n, Math.max(from + 1, Math.floor(((startTs + dur) / duration) * n)))
        for (let b = from; b < to; b++) {
          for (let i = 0; i < buf.length; i++) {
            const v = buf[i]!
            if (v < out[b]!.min) out[b]!.min = v
            if (v > out[b]!.max) out[b]!.max = v
          }
        }
      }
      sample.close()
    }
    // 空桶回填 0（无声段）
    for (const b of out) {
      if (b.min > b.max) {
        b.min = 0
        b.max = 0
      }
    }
    return out
  } finally {
    disposeMedia(input)
  }
}

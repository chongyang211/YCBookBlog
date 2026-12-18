// audio-studio/engine/extract —— 视频提取音频升级（DEV-16 批一，DEV-14 延后项回补）
// mediabunny 主路径：
//   - AAC 源 + M4A 输出 + 无片段处理 → 重封装直通（不解码，⚡ 无损极速提取）
//   - OGG(Opus)/M4A(AAC) → Conversion 音频转码（WebCodecs AudioEncoder 实测可用时）
//   - MP3 → Conversion + Mp3OutputFormat；WAV → AudioSampleSink 解码 PCM → 既有 encodeWav
// 兜底：mediabunny 不可用/容器不认 → 既有 decodeAudioData 路径（仅 mp3/wav）

import { encodeWav } from './wav-writer'
import { disposeMedia } from '../../video-studio/engine/media-engine'
import type { AudioResultItem, ExtractParams } from './types'
import { audioOutputName } from './types'
import type { VideoRunHooks } from '../../video-studio/engine/types'

type MediaBunny = typeof import('mediabunny')

/** 音频编码能力（spec §3.6：AudioEncoder.isConfigSupported 通过才启用 OGG/M4A 编码档） */
export interface AudioEncodeCaps {
  aac: boolean
  opus: boolean
}

let capsCache: AudioEncodeCaps | null = null

export function resetAudioEncodeCapsCache(): void {
  capsCache = null
}

export async function probeAudioEncodeCaps(): Promise<AudioEncodeCaps> {
  if (capsCache) return capsCache
  const caps: AudioEncodeCaps = { aac: false, opus: false }
  try {
    const m: MediaBunny = await import('mediabunny')
    caps.aac = await m.canEncodeAudio('aac', { numberOfChannels: 2, sampleRate: 48000 })
    caps.opus = await m.canEncodeAudio('opus', { numberOfChannels: 2, sampleRate: 48000 })
  } catch {
    // 探测失败按不支持处理
  }
  capsCache = caps
  return caps
}

/** 纯函数：解析输出档可用性（单测覆盖点） */
export function resolveExtractTarget(
  format: ExtractParams['format'] | 'm4a' | 'ogg',
  sourceAudioCodec: string | null,
  hasClip: boolean,
  caps: AudioEncodeCaps,
): { kind: 'remux' | 'transcode' | 'decode' | 'fallback'; codec?: 'aac' | 'opus' | 'mp3' } | { kind: 'unsupported'; reason: string } {
  const wantsClip = hasClip
  if (format === 'm4a') {
    if (!wantsClip && sourceAudioCodec === 'aac') return { kind: 'remux' }
    if (caps.aac) return { kind: 'transcode', codec: 'aac' }
    return { kind: 'unsupported', reason: '当前环境不支持 AAC 编码，可改用 MP3 / WAV 输出' }
  }
  if (format === 'ogg') {
    if (caps.opus) return { kind: 'transcode', codec: 'opus' }
    return { kind: 'unsupported', reason: '当前环境不支持 Opus 编码，可改用 MP3 / WAV 输出' }
  }
  if (format === 'mp3') return { kind: 'transcode', codec: 'mp3' }
  if (format === 'wav') return { kind: 'decode' }
  return { kind: 'fallback' }
}

/** mediabunny 主路径提取（返回 null 表示走兜底） */
export async function extractViaMediabunny(
  file: File,
  params: ExtractParams,
  hooks?: VideoRunHooks,
): Promise<AudioResultItem | null> {
  const started = performance.now()
  const hasClip = params.start !== undefined || params.end !== undefined
  const format = params.format
  let m: MediaBunny
  try {
    m = await import('mediabunny')
  } catch {
    return null
  }
  const input = new m.Input({ source: new m.BlobSource(file), formats: m.ALL_FORMATS })
  try {
    if (!(await input.canRead())) return null
    const audioTrack = await input.getPrimaryAudioTrack()
    if (!audioTrack) throw new Error('该文件没有音轨（纯视频文件无法提取音频）')
    const sourceCodec = await audioTrack.getCodec()
    const caps = await probeAudioEncodeCaps()
    const target = resolveExtractTarget(format, sourceCodec, hasClip, caps)
    if (target.kind === 'unsupported') throw new Error(target.reason)

    hooks?.onProgress?.(0.15, target.kind === 'remux' ? '无损极速提取中…' : '提取音频中…')
    if (target.kind === 'decode') {
      // WAV：AudioSampleSink 解码 PCM（AudioData 语义：copyTo + f32-planar）→ 既有 encodeWav
      const sink = new m.AudioSampleSink(audioTrack as never)
      const parts: Float32Array[][] = []
      let sampleRate = 48000
      let channels = 1
      let total = 0
      for await (const sample of sink.samples()) {
        if (hooks?.signal?.aborted) {
          sample.close()
          throw new DOMException('已取消', 'AbortError')
        }
        sampleRate = sample.sampleRate
        channels = sample.numberOfChannels
        const block: Float32Array[] = []
        for (let ch = 0; ch < channels; ch++) {
          const size = sample.allocationSize({ format: 'f32-planar', planeIndex: ch })
          const buf = new Float32Array(size / 4)
          sample.copyTo(buf, { format: 'f32-planar', planeIndex: ch })
          block.push(buf)
        }
        parts.push(block)
        total += block[0]?.length ?? 0
        sample.close()
      }
      hooks?.onProgress?.(0.6, '封装 WAV 中…')
      const merged: Float32Array[] = Array.from({ length: channels }, () => new Float32Array(total))
      let off = 0
      for (const block of parts) {
        for (let ch = 0; ch < channels; ch++) merged[ch].set(block[ch]!, off)
        off += block[0]?.length ?? 0
      }
      const blob = await encodeWav(merged, sampleRate, 16)
      hooks?.onProgress?.(1, '完成')
      return {
        name: file.name,
        outName: audioOutputName(file.name, 'extract', 'wav'),
        blob,
        mime: 'audio/wav',
        inputBytes: file.size,
        outputBytes: blob.size,
        durationSec: total / sampleRate,
        sampleRate,
        channels,
        elapsedMs: Math.round(performance.now() - started),
      }
    }

    // remux / transcode：Conversion（video discard）
    const container = format === 'm4a' ? 'mp4' : format === 'ogg' ? 'ogg' : 'mp3'
    const { Mp4OutputFormat, OggOutputFormat, Mp3OutputFormat, BufferTarget, Output, Conversion } = m
    const target0 = new BufferTarget()
    const fmt = container === 'mp4' ? new Mp4OutputFormat() : container === 'ogg' ? new OggOutputFormat() : new Mp3OutputFormat()
    const output = new Output({ format: fmt as never, target: target0 as never })
    const trim = hasClip ? { start: params.start, end: params.end } : undefined
    const audioOpts = target.kind === 'remux'
      ? undefined
      : { codec: target.codec, bitrate: (target.codec === 'opus' ? 96 : target.codec === 'aac' ? 128 : params.bitrate) * 1000, forceTranscode: true }
    const conversion = await Conversion.init({
      input: input as never,
      output: output as never,
      video: { discard: true } as never,
      audio: audioOpts as never,
      trim,
      showWarnings: false,
    } as never)
    if (!conversion.isValid) throw new Error('该视频的音轨无法写入所选输出格式')
    conversion.onProgress = (p: number) => {
      hooks?.onProgress?.(0.2 + p * 0.75, '提取音频中…')
    }
    try {
      await conversion.execute()
    } catch (e) {
      if (hooks?.signal?.aborted || e instanceof m.ConversionCanceledError) throw new DOMException('已取消', 'AbortError')
      throw e
    }
    if (!target0.buffer) throw new Error('提取输出为空')
    const mime = format === 'm4a' ? 'audio/mp4' : format === 'ogg' ? 'audio/ogg' : 'audio/mpeg'
    const blob = new Blob([target0.buffer], { type: mime })
    hooks?.onProgress?.(1, '完成')
    const ext = format === 'm4a' ? 'm4a' : format === 'ogg' ? 'ogg' : 'mp3'
    const [sampleRate, channels] = await Promise.all([
      audioTrack.getSampleRate(),
      audioTrack.getNumberOfChannels(),
    ])
    return {
      name: file.name,
      outName: audioOutputName(file.name, 'extract', ext),
      blob,
      mime,
      inputBytes: file.size,
      outputBytes: blob.size,
      durationSec: hasClip ? (params.end ?? 0) - (params.start ?? 0) : ((await input.getDurationFromMetadata()) ?? 0),
      sampleRate: sampleRate ?? 0,
      channels: channels ?? 0,
      elapsedMs: Math.round(performance.now() - started),
    }
  } finally {
    disposeMedia(input)
  }
}

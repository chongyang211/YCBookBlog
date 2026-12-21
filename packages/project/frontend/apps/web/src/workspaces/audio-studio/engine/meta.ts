// audio-studio/engine/meta —— 音频文件元信息读取（DEV-28 G2）
// 口径：容器/编解码经 mediabunny 元数据级读取（不解码媒体数据）；容器/格式展示名按文件头 magic bytes
// （media/core/sniff）；MP3 另附 ID3 概要（复用 ./id3 解析）。信息工具只读，不产生结果文件。

import { disposeMedia, openInput } from '../../video-studio/engine/media-engine'
import { sniffBytes } from '../../../media/core/sniff'
import { hasId3Header, parseId3 } from './id3'

export interface AudioMetaId3 {
  version: string
  title?: string
  artist?: string
  album?: string
  hasCover: boolean
}

export interface AudioFileMeta {
  name: string
  sizeBytes: number
  /** 嗅探口径（文件头 magic bytes） */
  container: string
  codec: string | null
  durationSec: number | null
  sampleRate: number | null
  channels: number | null
  /** 总体估算：文件字节 × 8 ÷ 时长（含容器开销，标注为估算） */
  bitrateKbps: number | null
  id3: AudioMetaId3 | null
  /** 口径备注（展示层直接使用） */
  note: string
}

/** 异步 getter 优先、同步属性兜底（1.66.8 两者并存，与 probe.ts 同款）。注意 fn.call(t)：InputTrack 方法依赖 this */
async function trackValue(track: unknown, method: string, prop: string): Promise<number | null> {
  const t = track as Record<string, unknown>
  const fn = t[method]
  if (typeof fn === 'function') {
    const v = await (fn as () => Promise<unknown>).call(t)
    return typeof v === 'number' ? v : null
  }
  const v = t[prop]
  return typeof v === 'number' ? v : null
}

export async function readAudioMeta(file: File): Promise<AudioFileMeta> {
  const head = new Uint8Array(await file.slice(0, 64).arrayBuffer())
  const sniff = sniffBytes(head, file.name)
  const meta: AudioFileMeta = {
    name: file.name,
    sizeBytes: file.size,
    container: sniff.container,
    codec: null,
    durationSec: null,
    sampleRate: null,
    channels: null,
    bitrateKbps: null,
    id3: null,
    note: '容器按文件头判定；编解码/时长/采样率来自容器元数据，未解码音频数据',
  }

  // ID3 概要：前 1MB 内完成（标签头 + 常规文本帧/封面头足够）
  try {
    const headMb = new Uint8Array(await file.slice(0, 1 << 20).arrayBuffer())
    if (hasId3Header(headMb)) {
      const info = parseId3(headMb)
      if (info) {
        meta.id3 = { version: info.version, title: info.title, artist: info.artist, album: info.album, hasCover: !!info.cover }
      }
    }
  } catch {
    // 标签解析失败不阻塞元信息展示
  }

  // 容器元数据
  let input: Awaited<ReturnType<typeof openInput>> | null = null
  try {
    input = await openInput(file)
    if (await input.canRead()) {
      const track = await input.getPrimaryAudioTrack()
      if (track) {
        meta.codec = (await track.getCodec()) ?? null
        meta.sampleRate = await trackValue(track, 'getSampleRate', 'sampleRate')
        meta.channels = await trackValue(track, 'getNumberOfChannels', 'numberOfChannels')
      }
      let dur = await input.getDurationFromMetadata()
      if (dur == null) dur = await input.computeDuration()
      meta.durationSec = dur
    } else {
      meta.note += '；容器不可读，仅文件头口径'
    }
  } catch (e: unknown) {
    const why = e instanceof Error ? e.message : String(e)
    meta.note += `；容器解析失败（${why.slice(0, 120)}），仅文件头口径`
  } finally {
    if (input) disposeMedia(input)
  }

  if (meta.durationSec && meta.durationSec > 0) {
    meta.bitrateKbps = Math.round((file.size * 8) / meta.durationSec / 1000)
  }
  return meta
}

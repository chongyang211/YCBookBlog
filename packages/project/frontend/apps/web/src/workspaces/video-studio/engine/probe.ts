// video-studio/engine/probe —— 视频文件头部快扫（DEV-16 批一）
// mediabunny Input 元数据级探测（不解码媒体数据），供队列信息卡/裁剪决策/能力徽标

import { disposeMedia, openInput } from './media-engine'
import type { VideoFileMeta } from './types'

/** 轨道属性取值：1.66.8 同步 getter 与异步方法并存，异步优先、同步兜底 */
async function trackCodec(track: unknown): Promise<string | null> {
  const t = track as { getCodec?: () => Promise<string | null>; codec?: string | null }
  if (typeof t.getCodec === 'function') return await t.getCodec()
  return t.codec ?? null
}

async function trackNumber(track: unknown, method: string, prop: string): Promise<number | null> {
  const t = track as Record<string, unknown>
  const fn = t[method]
  if (typeof fn === 'function') {
    const v = await (fn as () => Promise<unknown>)()
    return typeof v === 'number' ? v : null
  }
  const v = t[prop]
  return typeof v === 'number' ? v : null
}

/**
 * 快扫视频文件元信息（不含逐帧解码）。
 * 时长优先 getDurationFromMetadata（便宜），取不到再 computeDuration（逐轨核算，可能贵）。
 */
export async function probeVideoFile(file: File | Blob, name?: string): Promise<VideoFileMeta> {
  const input = await openInput(file)
  try {
    const readable = await input.canRead()
    if (!readable) throw new Error('无法识别该文件（容器或封装损坏）')
    const format = await input.getFormat()
    const video = await input.getPrimaryVideoTrack()
    const audio = await input.getPrimaryAudioTrack()

    let durationSec: number | null = await input.getDurationFromMetadata()
    if (durationSec == null) durationSec = await input.computeDuration()

    let width = 0
    let height = 0
    let fps: number | null = null
    let videoCodec: string | null = null
    if (video) {
      width = video.displayWidth
      height = video.displayHeight
      videoCodec = await trackCodec(video)
      try {
        const stats = await video.computePacketStats(50)
        if (stats && stats.averagePacketRate) fps = Math.round(stats.averagePacketRate * 100) / 100
      } catch {
        fps = null
      }
    }
    const hasAudio = !!audio
    const audioCodec = audio ? await trackCodec(audio) : null
    void trackNumber // 预留（声道/采样率在音频提取路径使用）

    const containerName: string = (format as { name?: string }).name ?? format?.constructor?.name ?? 'unknown'
    return {
      name: name ?? (file instanceof File ? file.name : ''),
      sizeBytes: file.size,
      container: containerName,
      videoCodec,
      width,
      height,
      durationSec,
      fps,
      hasAudio,
      audioCodec,
    }
  } finally {
    disposeMedia(input)
  }
}

/** 上限校验（spec §8.1 Q2：桌面 ≤1GB/2h，移动 ≤800MB） */
export function checkVideoLimits(meta: VideoFileMeta, isMobile: boolean): string | null {
  const maxBytes = isMobile ? 800 * 1024 * 1024 : 1024 * 1024 * 1024
  if (meta.sizeBytes > maxBytes) return `文件超过上限 ${isMobile ? '800MB（移动端）' : '1GB'}`
  if (meta.durationSec != null && meta.durationSec > 2 * 3600) return '视频时长超过上限（≤2 小时）'
  return null
}

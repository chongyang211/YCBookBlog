// video-studio/engine/media-engine —— mediabunny 懒加载单例封装（DEV-16 批一）
// 仅动态 import（独立 chunk，不进入口静态依赖）；API 与 mediabunny 1.66.8 d.ts 核对过
// 行为口径：copy preferred 默认（能拷则拷/否则转码）；copy forced=纯转封装（不可拷轨会被丢弃，故决策在前）

import type { VideoContainer, VideoRunHooks } from './types'

export type MediaBunny = typeof import('mediabunny')

let mod: MediaBunny | null = null

/** 懒加载单例（独立 chunk） */
export async function loadMediabunny(): Promise<MediaBunny> {
  if (!mod) mod = await import('mediabunny')
  return mod
}

/** 供单测注入 mock */
export function injectMediabunny(m: MediaBunny | null): void {
  mod = m
}

/** Disposable 助手（TS lib 未含 Symbol.dispose 类型，运行时按需调用） */
export function disposeMedia(target: unknown): void {
  if (!target) return
  const sym = (Symbol as unknown as { dispose?: symbol }).dispose
  const rec = target as Record<PropertyKey, unknown>
  if (sym && typeof rec[sym] === 'function') (rec[sym] as () => void)()
}

const FORMAT_CTORS: Record<VideoContainer, (m: MediaBunny) => InstanceType<MediaBunny['OutputFormat']> | InstanceType<MediaBunny['Mp4OutputFormat']>> = {
  mp4: (m) => new m.Mp4OutputFormat(),
  mov: (m) => new m.MovOutputFormat(),
  webm: (m) => new m.WebMOutputFormat(),
  mkv: (m) => new m.MkvOutputFormat(),
}

export async function createOutput(container: VideoContainer): Promise<{ output: InstanceType<MediaBunny['Output']>; target: InstanceType<MediaBunny['BufferTarget']> }> {
  const m = await loadMediabunny()
  const target = new m.BufferTarget()
  const output = new m.Output({ format: FORMAT_CTORS[container](m) as never, target: target as never })
  return { output, target: target as never }
}

/** 打开输入（BlobSource + ALL_FORMATS） */
export async function openInput(blob: Blob): Promise<InstanceType<MediaBunny['Input']>> {
  const m = await loadMediabunny()
  return new m.Input({ source: new m.BlobSource(blob), formats: m.ALL_FORMATS })
}

/**
 * 运行一次 Conversion（非 composable：独占 output 生命周期）。
 * copyMode：'forced'=纯转封装；'preferred'=能拷则拷否则转码；false=强制转码。
 */
export async function runConversion(
  input: InstanceType<MediaBunny['Input']>,
  output: InstanceType<MediaBunny['Output']>,
  opts: {
    video?: Record<string, unknown> | false
    audio?: Record<string, unknown> | false
    trim?: { start?: number; end?: number }
    copyMode?: 'forced' | 'preferred' | false
    tracks?: 'all' | 'primary'
  },
  hooks?: Pick<VideoRunHooks, 'signal' | 'onProgress'>,
  progressRange: [number, number] = [0.2, 0.9],
): Promise<InstanceType<MediaBunny['BufferTarget']>> {
  const m = await loadMediabunny()
  const conversion = await m.Conversion.init({
    input: input as never,
    output: output as never,
    video: opts.video as never,
    audio: opts.audio as never,
    trim: opts.trim,
    copy: opts.copyMode === false ? false : opts.copyMode ? { mode: opts.copyMode } : undefined,
    tracks: opts.tracks ?? 'all',
    showWarnings: false,
  })
  if (!conversion.isValid) throw new Error('该转换配置无法生成有效输出（检查编码/容器组合）')
  conversion.onProgress = (p: number) => {
    const frac = progressRange[0] + p * (progressRange[1] - progressRange[0])
    hooks?.onProgress?.(frac, '处理中…')
  }
  try {
    await conversion.execute()
  } catch (e) {
    if (hooks?.signal?.aborted || e instanceof m.ConversionCanceledError) throw new DOMException('已取消', 'AbortError')
    throw e
  }
  const target = output.target as unknown as { buffer: ArrayBuffer | null }
  if (!target.buffer) throw new Error('输出缓冲为空（转换未产出数据）')
  return target as never
}

/** 纯函数：压缩质量/码率换算出的 video 选项（单测覆盖点） */
export function compressVideoOptions(p: {
  resolution: 'keep' | 1080 | 720 | 480
  fps: 0 | 60 | 30 | 24
  videoCodec: 'avc' | 'vp9' | 'vp8' | 'av1'
  targetMode: 'quality' | 'bitrate' | 'size'
  quality: number
  targetBitrate: number
  bitrateForSize?: number | null
}): Record<string, unknown> {
  const video: Record<string, unknown> = { codec: p.videoCodec }
  if (p.resolution !== 'keep') video.height = p.resolution
  if (p.fps > 0) video.frameRate = p.fps
  if (p.targetMode === 'bitrate') {
    video.bitrate = Math.max(200, Math.floor(p.targetBitrate)) * 1000
  } else if (p.targetMode === 'size') {
    if (p.bitrateForSize == null) throw new Error('目标大小换算出的码率过低，请调大目标体积或缩短时长')
    video.bitrate = p.bitrateForSize * 1000
  } else {
    const q = p.quality
    video.bitrate = (q <= 40 ? 1_000_000 : q <= 70 ? 3_000_000 : q <= 90 ? 6_000_000 : 12_000_000)
  }
  return video
}

/** 纯函数：音频选项换算（单测覆盖点） */
export function audioOptionsFor(option: 'keep' | 'none' | 'aac' | 'opus', bitrate?: number): Record<string, unknown> | undefined {
  if (option === 'none') return { discard: true }
  if (option === 'keep') return undefined
  return { codec: option, bitrate: (bitrate ?? (option === 'aac' ? 128 : 96)) * 1000, forceTranscode: true }
}

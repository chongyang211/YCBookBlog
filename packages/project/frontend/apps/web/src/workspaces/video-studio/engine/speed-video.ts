// video-studio/engine/speed —— 变速（变调）引擎（DEV-18 批二）
// 视频逐帧解码 → 时间戳/时长按 1/rate 缩放重编码；音频解码 → 线性插值重采样（步长=rate）→ 重编码
// 拍板口径（spec §8.1 Q7）：仅变速变调，不做变速不变调
// StreamingResampler 纯逻辑（单测覆盖）；管线依赖 mediabunny（真机路径）

import type { VideoContainer, VideoRunHooks, VideoResultItem } from './types'
import { containerMime } from './types'
import { loadMediabunny, openInput, disposeMedia, createOutput } from './media-engine'

export const SPEED_MIN_RATE = 0.25
export const SPEED_MAX_RATE = 4
/** 音频输出块大小（帧） */
const AUDIO_CHUNK_FRAMES = 4096

export interface SpeedParams {
  /** 0.25–4，>1 加速 / <1 减速 */
  rate: number
  container: VideoContainer
  codec: 'avc' | 'vp9' | 'vp8' | 'av1'
  /** 变速必须重编码音频（时间戳已变，无法逐包拷贝）；none=去音轨 */
  audio: 'none' | 'aac' | 'opus'
  audioBitrateKbps?: number
  /** 视频目标码率 kbps，默认 6000 */
  bitrateKbps?: number
}

/** 纯函数：输出时长 = 源时长 / rate */
export function speedOutDuration(durationSec: number, rate: number): number {
  if (!(durationSec > 0) || !(rate > 0)) return 0
  return durationSec / rate
}

/** 输出文件名（基名-speed.扩展名；不复用 VideoOp 类型避免扩联合触发分派改造） */
function speedOutputName(input: string, ext: string): string {
  const dot = input.lastIndexOf('.')
  const base = dot > 0 ? input.slice(0, dot) : input
  return `${base}-speed.${ext}`
}

/**
 * 流式线性插值重采样器（变速变调）。
 * 输入/输出均为 planar 浮点（每通道一个 Float32Array）；步长 step=rate：
 * rate>1 抽稀（加速，音调升高），rate<1 插值加密（减速，音调降低）。
 * 跨块边界用上一块末帧插值，无接缝爆音。
 */
export class StreamingResampler {
  readonly channels: number
  readonly step: number
  /** 累计输出帧数（供时间戳计算） */
  outFrames = 0
  private pos = 0
  private prev: Float32Array[] | null = null

  constructor(channels: number, step: number) {
    if (!(channels >= 1) || !Number.isInteger(channels)) throw new Error('channels 必须为正整数')
    if (!(step > 0) || !Number.isFinite(step)) throw new Error('step 必须为正数')
    this.channels = channels
    this.step = step
  }

  /** 处理一个输入块，返回输出块（各通道等长；可能为空） */
  process(input: Float32Array[]): { data: Float32Array[]; frames: number } {
    const frames = input[0]?.length ?? 0
    for (const ch of input) {
      if (ch.length !== frames) throw new Error('各通道帧数不一致')
    }
    if (this.channels !== input.length && frames > 0) throw new Error('通道数不匹配')
    const maxOut = Math.ceil(frames / this.step) + 2
    const out: Float32Array[] = []
    for (let c = 0; c < this.channels; c++) out.push(new Float32Array(maxOut))
    let n = 0
    let i = 0
    for (;;) {
      const p = this.pos + i * this.step
      if (p < 0) {
        // 跨块插值：prev（上一块末帧）与当前块首帧
        if (!this.prev) { this.pos += this.step; continue }
        for (let c = 0; c < this.channels; c++) out[c][n] = this.prev[c][0] + (input[c][0] - this.prev[c][0]) * (p + 1)
        n++; i++
        continue
      }
      const fi = Math.floor(p)
      if (fi + 1 > frames - 1) break // 需要下一块数据才能插值
      const frac = p - fi
      for (let c = 0; c < this.channels; c++) out[c][n] = input[c][fi] + (input[c][fi + 1] - input[c][fi]) * frac
      n++; i++
    }
    // 携带下一块的相对位置与边界帧
    this.pos = this.pos + n * this.step - frames
    if (frames > 0) {
      this.prev = input.map((ch) => Float32Array.of(ch[frames - 1]))
    }
    this.outFrames += n
    const data = out.map((ch) => ch.subarray(0, n))
    return { data, frames: n }
  }
}

/** 变速执行：视频逐帧时间戳缩放重编码 + 音频重采样重编码 */
export async function runSpeedOp(file: File, params: SpeedParams, hooks?: VideoRunHooks): Promise<VideoResultItem> {
  const started = performance.now()
  hooks?.signal?.throwIfAborted()
  if (!(params.rate >= SPEED_MIN_RATE && params.rate <= SPEED_MAX_RATE)) {
    throw new Error(`变速倍率须在 ${SPEED_MIN_RATE}–${SPEED_MAX_RATE} 之间`)
  }
  const m = await loadMediabunny()
  const input = await openInput(file)
  try {
    const vTrack = await input.getPrimaryVideoTrack()
    if (!vTrack) throw new Error('该文件没有视频轨')
    if (!(await vTrack.canDecode())) throw new Error('当前环境无法解码该视频编码（可尝试换端或换浏览器）')
    const aTrack = await input.getPrimaryAudioTrack()
    const duration = (await input.getDurationFromMetadata()) ?? 0

    const { output, target } = await createOutput(params.container)
    const vSource = new m.VideoSampleSource({ codec: params.codec, bitrate: (params.bitrateKbps ?? 6000) * 1000 })
    output.addVideoTrack(vSource)
    let aSource: InstanceType<typeof m.AudioSampleSource> | null = null
    if (params.audio !== 'none' && aTrack) {
      aSource = new m.AudioSampleSource({ codec: params.audio, bitrate: (params.audioBitrateKbps ?? (params.audio === 'aac' ? 128 : 96)) * 1000 } as never)
      output.addAudioTrack(aSource as never)
    }
    await output.start()

    const sink = new m.VideoSampleSink(vTrack as never)
    let canvas: HTMLCanvasElement | null = null
    let ctx: CanvasRenderingContext2D | null = null
    let lastFrac = 0
    for await (const sample of sink.samples()) {
      hooks?.signal?.throwIfAborted()
      const w = sample.displayWidth || sample.codedWidth
      const h = sample.displayHeight || sample.codedHeight
      if (!canvas || canvas.width !== w || canvas.height !== h) {
        canvas = document.createElement('canvas')
        canvas.width = w
        canvas.height = h
        ctx = canvas.getContext('2d')!
      }
      ctx!.drawImage(sample.toCanvasImageSource() as CanvasImageSource, 0, 0)
      const out = new m.VideoSample(canvas, { timestamp: sample.timestamp / params.rate, duration: sample.duration / params.rate })
      sample.close()
      await vSource.add(out)
      out.close()
      if (duration > 0) {
        const frac = 0.05 + Math.min(0.8, (sample.timestamp / duration) * 0.8)
        if (frac - lastFrac > 0.01) {
          lastFrac = frac
          hooks?.onProgress?.(frac, '变速重编码中…')
        }
      }
    }

    // 音频：解码 → 线性插值重采样（步长=rate）→ 分块重编码
    if (aSource && aTrack) {
      const channels = await aTrack.getNumberOfChannels()
      const sampleRate = await aTrack.getSampleRate()
      const resampler = new StreamingResampler(channels, params.rate)
      const aSink = new m.AudioSampleSink(aTrack as never)
      // 跨块累积缓冲（每通道独立增长）
      let pending: Float32Array[] = []
      let pendingFrames = 0
      const emitChunk = async (force: boolean) => {
        while (force ? pendingFrames > 0 : pendingFrames >= AUDIO_CHUNK_FRAMES) {
          const take = force ? pendingFrames : AUDIO_CHUNK_FRAMES
          const planes = pending.map((p) => p.subarray(0, take))
          const total = new Float32Array(take * channels)
          for (let c = 0; c < channels; c++) total.set(planes[c], c * take)
          const ts = (resampler.outFrames - pendingFrames) / sampleRate
          const sample = new m.AudioSample({
            data: total,
            format: 'f32-planar',
            numberOfChannels: channels,
            sampleRate,
            timestamp: ts,
          })
          await aSource!.add(sample)
          pending = pending.map((p) => p.slice(take))
          pendingFrames -= take
        }
      }
      for await (const asample of aSink.samples()) {
        hooks?.signal?.throwIfAborted()
        const frames = asample.numberOfFrames
        const planes: Float32Array[] = []
        for (let c = 0; c < channels; c++) {
          const buf = new Float32Array(frames)
          asample.copyTo(buf, { planeIndex: c, format: 'f32-planar', frameCount: frames })
          planes.push(buf)
        }
        asample.close()
        const { data } = resampler.process(planes)
        if (data[0]?.length) {
          if (pending.length === 0) pending = data.map((d) => Float32Array.from(d))
          else pending.forEach((p, c) => { const merged = new Float32Array(p.length + data[c].length); merged.set(p); merged.set(data[c], p.length); pending[c] = merged })
          pendingFrames += data[0].length
        }
        await emitChunk(false)
      }
      await emitChunk(true)
    }

    hooks?.onProgress?.(0.98, '封装输出中…')
    await output.finalize()
    if (!target.buffer) throw new Error('输出为空')
    hooks?.onProgress?.(1, '完成')
    const blob = new Blob([target.buffer], { type: containerMime(params.container) })
    return {
      name: file.name,
      outName: speedOutputName(file.name, params.container),
      blob,
      mime: containerMime(params.container),
      inputBytes: file.size,
      outputBytes: blob.size,
      mode: 'encode',
      durationSec: speedOutDuration(duration, params.rate),
      width: (await vTrack.getDisplayWidth()) || undefined,
      elapsedMs: Math.round(performance.now() - started),
    }
  } finally {
    disposeMedia(input)
  }
}

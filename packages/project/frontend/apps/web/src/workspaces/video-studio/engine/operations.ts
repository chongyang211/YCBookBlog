// video-studio/engine/operations —— 六 op 参数校验与编排（DEV-16 批一）
// convert / trim / merge / compress / frame / mute；转封装优先（copy forced），
// 重编码走 mediabunny Conversion（内部 WebCodecs）；统一重编码合并用 composable conversion
// 本文件不依赖 Worker/DOM（frame 除外，需 canvas），可在 Worker 内直接运行

import {
  audioOptionsFor,
  compressVideoOptions,
  createOutput,
  disposeMedia,
  openInput,
  runConversion,
} from './media-engine'
import { probeVideoFile } from './probe'
import type { Conversion, EncodedPacket } from 'mediabunny'
import {
  DEFAULT_OPUS_BITRATE,
  MAX_DURATION_SEC,
  MAX_FILE_BYTES,
  MAX_MERGE_SEGMENTS,
  bitrateForTargetSize,
  containerMime,
  frameMime,
  videoOutputName,
  type AnyVideoParams,
  type CompressParams,
  type ConvertParams,
  type FrameParams,
  type MergeParams,
  type MuteParams,
  type TrimParams,
  type VideoContainer,
  type VideoFileMeta,
  type VideoOp,
  type VideoResultItem,
  type VideoRunHooks,
} from './types'

/* ---- 静态参数校验 ---- */

export function validateVideoParams(op: VideoOp, params: AnyVideoParams, fileCount = 1): string | null {
  const containers: VideoContainer[] = ['mp4', 'mov', 'webm', 'mkv']
  const audioOpts = ['keep', 'none', 'aac', 'opus']
  if (op === 'convert') {
    const p = params as ConvertParams
    if (!containers.includes(p.format)) return '输出容器仅支持 MP4 / MOV / WebM / MKV'
    if (!audioOpts.includes(p.audio)) return '音频处置无效'
    if (p.videoBitrate !== undefined && p.videoBitrate < 200) return '视频码率过低（≥200 kbps）'
  }
  if (op === 'trim') {
    const t = params as TrimParams
    if (!(t.start >= 0)) return '裁剪起点不能为负'
    if (!(t.end > t.start)) return '裁剪终点必须大于起点'
    if (t.format !== 'keep' && !containers.includes(t.format)) return '输出容器无效'
    if (!['fast', 'precise'].includes(t.mode)) return '裁剪模式无效'
    if (!audioOpts.includes(t.audio)) return '音频处置无效'
  }
  if (op === 'merge') {
    const m = params as MergeParams
    if (fileCount < 2) return '合并至少需要两个视频'
    if (fileCount > MAX_MERGE_SEGMENTS) return `合并段数不能超过 ${MAX_MERGE_SEGMENTS}`
    if (m.unify) {
      if (!m.format || !containers.includes(m.format)) return '统一重编码需指定目标容器'
      if (!m.videoCodec) return '统一重编码需指定视频编码'
      if (!m.audio) return '统一重编码需指定音频处置'
    }
  }
  if (op === 'compress') {
    const c = params as CompressParams
    if (!['keep', 1080, 720, 480].includes(c.resolution)) return '分辨率档位无效'
    if (![0, 60, 30, 24].includes(c.fps)) return '帧率档位无效'
    if (!['avc', 'vp9', 'vp8', 'av1'].includes(c.videoCodec)) return '视频编码无效'
    if (!['quality', 'bitrate', 'size'].includes(c.targetMode)) return '目标模式无效'
    if (c.targetMode === 'quality' && (c.quality < 1 || c.quality > 100)) return '质量档须在 1–100'
    if (c.targetMode === 'bitrate' && c.targetBitrate < 200) return '目标码率过低（≥200 kbps）'
    if (c.targetMode === 'size' && !(c.targetSizeMB > 0)) return '目标大小须大于 0 MB'
    if (!audioOpts.includes(c.audio)) return '音频处置无效'
  }
  if (op === 'frame') {
    const f = params as FrameParams
    if (!(f.time >= 0)) return '截帧时间不能为负'
    if (!['png', 'jpeg', 'webp'].includes(f.format)) return '截帧格式仅支持 PNG / JPEG / WebP'
    if (f.jpegQuality < 1 || f.jpegQuality > 100) return 'JPEG 质量须在 1–100'
  }
  if (op === 'mute') {
    const m = params as MuteParams
    if (m.format !== 'keep' && !containers.includes(m.format)) return '输出容器无效'
  }
  return null
}

/* ---- 解码/探测后校验 ---- */

export function validateAgainstMeta(op: VideoOp, params: AnyVideoParams, meta: VideoFileMeta): string | null {
  if (meta.durationSec != null && meta.durationSec > MAX_DURATION_SEC) return '视频时长超过上限（≤2 小时）'
  if (op === 'trim') {
    const t = params as TrimParams
    if (meta.durationSec == null) return '无法确定视频时长，无法裁剪'
    if (t.start >= meta.durationSec) return '裁剪起点超出视频时长'
    if (t.end > meta.durationSec + 1e-6) return '裁剪终点超出视频时长'
  }
  if (op === 'frame') {
    const f = params as FrameParams
    if (meta.durationSec != null && f.time > meta.durationSec) return '截帧时间超出视频时长'
  }
  return null
}

/* ---- 上限 ---- */

export function checkFileLimits(files: File[]): string | null {
  for (const f of files) {
    if (f.size > MAX_FILE_BYTES) return `${f.name} 超过单文件上限 1GB`
  }
  return null
}

/* ---- 输入容器名 → VideoContainer（keep 场景） ---- */

const CONTAINER_BY_FORMAT: Record<string, VideoContainer> = { mp4: 'mp4', mov: 'mov', webm: 'webm', mkv: 'mkv' }

function resolveKeepContainer(meta: VideoFileMeta): VideoContainer {
  const lower = meta.container.toLowerCase()
  for (const key of Object.keys(CONTAINER_BY_FORMAT)) {
    if (lower.includes(key)) return CONTAINER_BY_FORMAT[key]
  }
  throw new Error('源容器不是 MP4/MOV/WebM/MKV，无法保持原容器输出，请指定目标容器')
}

/* ---- 六 op 核心（可在 Worker 运行） ---- */

export async function runConvertOp(
  file: File,
  params: ConvertParams,
  hooks?: VideoRunHooks,
  decision?: 'remux' | 'encode',
): Promise<VideoResultItem> {
  const started = performance.now()
  hooks?.signal?.throwIfAborted()
  const meta = await probeVideoFile(file, file.name)
  const metaErr = validateAgainstMeta('convert', params, meta)
  if (metaErr) throw new Error(metaErr)
  const mode = decision ?? (params.videoCodec === 'keep' && params.audio === 'keep' ? 'remux' : 'encode')

  const { output } = await createOutput(params.format)
  const input = await openInput(file)
  hooks?.onProgress?.(0.15, mode === 'remux' ? '转封装中…' : '重编码中…')
  const videoOpts = mode === 'remux'
    ? undefined
    : { codec: params.videoCodec === 'keep' ? undefined : params.videoCodec, bitrate: params.videoBitrate ? params.videoBitrate * 1000 : undefined }
  const audioOpts = audioOptionsFor(params.audio, params.audioBitrate)
  const target = await runConversion(
    input,
    output,
    {
      video: videoOpts ?? undefined,
      audio: audioOpts,
      copyMode: mode === 'remux' ? 'forced' : 'preferred',
    },
    hooks,
  )
  const blob = new Blob([target.buffer!], { type: containerMime(params.format) })
  hooks?.onProgress?.(1, '完成')
  return {
    name: file.name,
    outName: videoOutputName(file.name, 'convert', params.format),
    blob,
    mime: containerMime(params.format),
    inputBytes: file.size,
    outputBytes: blob.size,
    mode,
    durationSec: meta.durationSec ?? undefined,
    width: meta.width,
    height: meta.height,
    elapsedMs: Math.round(performance.now() - started),
  }
}

export async function runMuteOp(file: File, params: MuteParams, hooks?: VideoRunHooks): Promise<VideoResultItem> {
  const started = performance.now()
  hooks?.signal?.throwIfAborted()
  const meta = await probeVideoFile(file, file.name)
  if (!meta.hasAudio) throw new Error('该视频没有音轨，无需去除')
  const container = params.format === 'keep' ? resolveKeepContainer(meta) : params.format
  const { output } = await createOutput(container)
  const input = await openInput(file)
  hooks?.onProgress?.(0.15, '重封装去音轨中…')
  const target = await runConversion(input, output, { audio: { discard: true }, copyMode: 'forced' }, hooks)
  const blob = new Blob([target.buffer!], { type: containerMime(container) })
  hooks?.onProgress?.(1, '完成')
  return {
    name: file.name,
    outName: videoOutputName(file.name, 'mute', container),
    blob,
    mime: containerMime(container),
    inputBytes: file.size,
    outputBytes: blob.size,
    mode: 'remux',
    durationSec: meta.durationSec ?? undefined,
    width: meta.width,
    height: meta.height,
    elapsedMs: Math.round(performance.now() - started),
  }
}

export async function runTrimOp(file: File, params: TrimParams, hooks?: VideoRunHooks): Promise<VideoResultItem> {
  const started = performance.now()
  hooks?.signal?.throwIfAborted()
  const meta = await probeVideoFile(file, file.name)
  const metaErr = validateAgainstMeta('trim', params, meta)
  if (metaErr) throw new Error(metaErr)
  const container = params.format === 'keep' ? resolveKeepContainer(meta) : params.format
  const { output } = await createOutput(container)
  const input = await openInput(file)
  hooks?.onProgress?.(0.15, params.mode === 'fast' ? '极速裁剪中…' : '精确裁剪中…')

  let actualStart: number | undefined
  if (params.mode === 'fast') {
    // 入点对齐前一关键帧：先读关键帧时间戳（提示实际起止偏移）
    try {
      const m = await import('mediabunny')
      const video = await input.getPrimaryVideoTrack()
      if (video) {
        const sink = new m.EncodedPacketSink(video as never)
        const keyPacket = await sink.getKeyPacket(params.start)
        if (keyPacket) actualStart = keyPacket.timestamp
      }
    } catch {
      actualStart = undefined
    }
  }

  const trim = { start: params.start, end: params.end }
  // fast 仅在「编码/音频均保持」时是纯转封装（copy forced）；否则转码轨走 preferred（能拷则拷）
  const pureRemux = params.mode === 'fast' && params.videoCodec === 'keep' && params.audio === 'keep'
  const videoOpts = pureRemux
    ? undefined
    : { codec: params.videoCodec === 'keep' ? undefined : params.videoCodec, forceTranscode: params.mode === 'precise' || undefined }
  const audioOpts = audioOptionsFor(params.audio)
  const target = await runConversion(
    input,
    output,
    {
      video: videoOpts,
      audio: audioOpts,
      trim,
      copyMode: pureRemux ? 'forced' : 'preferred',
    },
    hooks,
  )
  const blob = new Blob([target.buffer!], { type: containerMime(container) })
  hooks?.onProgress?.(1, '完成')
  return {
    name: file.name,
    outName: videoOutputName(file.name, 'trim', container),
    blob,
    mime: containerMime(container),
    inputBytes: file.size,
    outputBytes: blob.size,
    mode: params.mode === 'fast' ? 'remux' : 'encode',
    durationSec: (params.end - params.start),
    width: meta.width,
    height: meta.height,
    actualStart,
    elapsedMs: Math.round(performance.now() - started),
  }
}

export async function runCompressOp(file: File, params: CompressParams, hooks?: VideoRunHooks): Promise<VideoResultItem> {
  const started = performance.now()
  hooks?.signal?.throwIfAborted()
  const meta = await probeVideoFile(file, file.name)
  const metaErr = validateAgainstMeta('compress', params, meta)
  if (metaErr) throw new Error(metaErr)
  const duration = meta.durationSec ?? 0
  const bitrateForSize = params.targetMode === 'size' ? bitrateForTargetSize(params.targetSizeMB, duration) : null
  if (params.targetMode === 'size' && bitrateForSize == null) {
    throw new Error('目标大小换算出的码率过低（时长太长或目标太小），请调大目标体积')
  }
  const { output } = await createOutput('mp4')
  const input = await openInput(file)
  hooks?.onProgress?.(0.15, '压缩中…')
  const videoOpts = compressVideoOptions({ ...params, bitrateForSize })
  const audioOpts = audioOptionsFor(params.audio, params.audioBitrate)
  const target = await runConversion(input, output, { video: videoOpts, audio: audioOpts, copyMode: false }, hooks)
  const blob = new Blob([target.buffer!], { type: containerMime('mp4') })
  hooks?.onProgress?.(1, '完成')
  return {
    name: file.name,
    outName: videoOutputName(file.name, 'compress', 'mp4'),
    blob,
    mime: containerMime('mp4'),
    inputBytes: file.size,
    outputBytes: blob.size,
    mode: 'encode',
    durationSec: meta.durationSec ?? undefined,
    width: params.resolution === 'keep' ? meta.width : undefined,
    height: params.resolution === 'keep' ? meta.height : (params.resolution as number),
    elapsedMs: Math.round(performance.now() - started),
  }
}

/** 一致性检查（纯函数，单测覆盖点）：返回差异项列表，空数组=可无损拼接 */
export function mergeConsistencyDiffs(metas: VideoFileMeta[]): string[] {
  if (metas.length < 2) return []
  const diffs: string[] = []
  const first = metas[0]
  metas.slice(1).forEach((m, i) => {
    const n = i + 2
    if (m.videoCodec !== first.videoCodec) diffs.push(`第 ${n} 段视频编码不一致（${m.videoCodec ?? '未知'} ≠ ${first.videoCodec ?? '未知'}）`)
    if (m.width !== first.width || m.height !== first.height) diffs.push(`第 ${n} 段分辨率不一致（${m.width}×${m.height} ≠ ${first.width}×${first.height}）`)
    if (m.fps != null && first.fps != null && Math.abs(m.fps - first.fps) > 1) diffs.push(`第 ${n} 段帧率不一致（${m.fps} ≠ ${first.fps}）`)
    if (m.hasAudio !== first.hasAudio) diffs.push(`第 ${n} 段有无音轨不一致`)
    if (m.hasAudio && first.hasAudio && m.audioCodec !== first.audioCodec) diffs.push(`第 ${n} 段音频编码不一致（${m.audioCodec ?? '未知'} ≠ ${first.audioCodec ?? '未知'}）`)
  })
  return diffs
}

/**
 * 合并（spec §3.3）：
 * - unify=false 且各段一致 → 无损拼接（EncodedPacketSink 逐包拷贝 + 时间戳偏移）
 * - unify=true（或不一致且允许统一）→ 逐段 composable Conversion 到同一 Output（统一重编码）
 */
export async function runMergeOp(files: File[], params: MergeParams, hooks?: VideoRunHooks): Promise<VideoResultItem> {
  const started = performance.now()
  hooks?.signal?.throwIfAborted()
  if (files.length > MAX_MERGE_SEGMENTS) throw new Error(`合并段数不能超过 ${MAX_MERGE_SEGMENTS}`)
  hooks?.onProgress?.(0.05, '读取视频信息…')
  const metas: VideoFileMeta[] = []
  for (const f of files) {
    hooks?.signal?.throwIfAborted()
    metas.push(await probeVideoFile(f, f.name))
  }
  const diffs = mergeConsistencyDiffs(metas)
  if (diffs.length && !params.unify) {
    throw new Error(`各段参数不一致，无法无损拼接：${diffs.join('；')}。请改用「统一重编码合并」`)
  }

  const useUnify = params.unify || diffs.length > 0
  const container: VideoContainer = useUnify ? (params.format ?? 'mp4') : resolveKeepContainer(metas[0])
  const blob = await mergeCore(files, metas, params, container, useUnify, hooks)

  hooks?.onProgress?.(1, '完成')
  const totalDuration = metas.reduce((acc, m) => acc + (m.durationSec ?? 0), 0)
  return {
    name: files[0].name,
    outName: videoOutputName(files[0].name, 'merge', container),
    blob,
    mime: containerMime(container),
    inputBytes: files.reduce((acc, f) => acc + f.size, 0),
    outputBytes: blob.size,
    mode: useUnify ? 'encode' : 'remux',
    durationSec: totalDuration,
    width: metas[0].width,
    height: metas[0].height,
    elapsedMs: Math.round(performance.now() - started),
  }
}

/** 合并核心（分离以便单测注入 mock Output） */
export async function mergeCore(
  files: File[],
  metas: VideoFileMeta[],
  params: MergeParams,
  container: VideoContainer,
  useUnify: boolean,
  hooks?: VideoRunHooks,
): Promise<Blob> {
  const m = await import('mediabunny')
  mediabunnyRef = m
  const { output: out } = await createOutput(container)
  if (useUnify) {
    // 统一重编码：所有 composable conversion 先 init（各自加轨）→ start → 逐个 execute → finalize
    const targetHeight = params.targetHeight && params.targetHeight > 0 ? params.targetHeight : metas[0].height || undefined
    const conversions: Conversion[] = []
    for (const f of files) {
      const input = await openInput(f)
      const conversion = await m.Conversion.init({
        input: input as never,
        output: out as never,
        composable: true,
        video: {
          codec: params.videoCodec,
          height: targetHeight,
          frameRate: params.targetFps && params.targetFps > 0 ? params.targetFps : undefined,
          bitrate: params.videoBitrate ? params.videoBitrate * 1000 : undefined,
        } as never,
        audio: audioOptionsFor(params.audio ?? 'aac', params.audioBitrate) as never,
        showWarnings: false,
      } as never)
      conversions.push(conversion)
    }
    await (out as { start: () => Promise<void> }).start()
    for (let i = 0; i < conversions.length; i++) {
      hooks?.signal?.throwIfAborted()
      hooks?.onProgress?.(0.2 + (i / conversions.length) * 0.7, `统一重编码中（第 ${i + 1}/${conversions.length} 段）…`)
      await conversions[i].execute()
    }
    await (out as { finalize: () => Promise<void> }).finalize()
  } else {
    // 无损拼接：逐包拷贝（EncodedPacketSink → Encoded*PacketSource），时间戳整体偏移
    const firstMeta = metas[0]
    const videoCodec = firstMeta.videoCodec as never
    const audioCodec = firstMeta.audioCodec as never
    const videoSource = videoCodec ? new m.EncodedVideoPacketSource(videoCodec) : null
    const audioSource = audioCodec ? new m.EncodedAudioPacketSource(audioCodec) : null
    if (videoSource) out.addVideoTrack(videoSource as never)
    if (audioSource) out.addAudioTrack(audioSource as never)
    await (out as { start: () => Promise<void> }).start()

    let offsetSec = 0
    for (let i = 0; i < files.length; i++) {
      hooks?.signal?.throwIfAborted()
      hooks?.onProgress?.(0.1 + (i / files.length) * 0.85, `无损拼接中（第 ${i + 1}/${files.length} 段）…`)
      const input = await openInput(files[i])
      const vTrack = await input.getPrimaryVideoTrack()
      const aTrack = await input.getPrimaryAudioTrack()
      if (videoSource && vTrack) {
        const sink = new m.EncodedPacketSink(vTrack as never)
        const config = (vTrack as { decoderConfig?: unknown }).decoderConfig
        let first = true
        for await (const packet of sink.packets()) {
          if (first) {
            await videoSource.add(packet, { decoderConfig: config } as never)
            first = false
          } else {
            await videoSource.add(reshapePacket(packet, offsetSec))
          }
        }
      }
      if (audioSource && aTrack) {
        const sink = new m.EncodedPacketSink(aTrack as never)
        const config = (aTrack as { decoderConfig?: unknown }).decoderConfig
        let first = true
        for await (const packet of sink.packets()) {
          if (first) {
            await audioSource.add(packet, { decoderConfig: config } as never)
            first = false
          } else {
            await audioSource.add(reshapePacket(packet, offsetSec))
          }
        }
      }
      offsetSec += metas[i].durationSec ?? 0
      disposeMedia(input)
    }
    await (out as { finalize: () => Promise<void> }).finalize()
  }
  const target = out.target as unknown as { buffer: ArrayBuffer | null }
  if (!target.buffer) throw new Error('合并输出为空')
  return new Blob([target.buffer], { type: containerMime(container) })
}

/** 包时间戳整体偏移（EncodedPacket 构造器为公开 API） */
function reshapePacket(packet: EncodedPacket, offsetSec: number): EncodedPacket {
  const m = mediabunnyRef
  if (!m) throw new Error('mediabunny 未加载')
  return new m.EncodedPacket(packet.data, packet.type, packet.timestamp + offsetSec, packet.duration, packet.sequenceNumber, packet.byteLength, packet.sideData)
}

// reshapePacket 需要 mediabunny 引用；mergeCore 动态加载后写入此缓存
let mediabunnyRef: typeof import('mediabunny') | null = null

/* ---- 截帧（主线程；CanvasSink → frame-export） ---- */

export async function runFrameOp(file: File, params: FrameParams, hooks?: VideoRunHooks): Promise<VideoResultItem> {
  const started = performance.now()
  hooks?.signal?.throwIfAborted()
  const meta = await probeVideoFile(file, file.name)
  const metaErr = validateAgainstMeta('frame', params, meta)
  if (metaErr) throw new Error(metaErr)
  const input = await openInput(file)
  const video = await input.getPrimaryVideoTrack()
  if (!video) throw new Error('该文件没有视频轨，无法截帧')
  const m = await import('mediabunny')
  // scale=720：横屏限宽、竖屏限高（CanvasSink 只设一边则另一边按比例推导）
  const landscape = meta.width >= meta.height
  const sinkOpts = params.scale === 'keep'
    ? {}
    : landscape
      ? { width: params.scale }
      : { height: params.scale }
  const sink = new m.CanvasSink(video as never, { ...sinkOpts, poolSize: 1 })
  hooks?.onProgress?.(0.4, '解码截帧中…')
  const wrapped = await sink.getCanvas(params.time)
  if (!wrapped) throw new Error('该时间点没有可用视频帧')
  const { canvasToBlob } = await import('./frame-export')
  const blob = await canvasToBlob(wrapped.canvas, params.format, params.jpegQuality)
  hooks?.onProgress?.(1, '完成')
  disposeMedia(input)
  return {
    name: file.name,
    outName: videoOutputName(file.name, 'frame', params.format),
    blob,
    mime: frameMime(params.format),
    inputBytes: file.size,
    outputBytes: blob.size,
    mode: 'frame',
    width: wrapped.canvas.width,
    height: wrapped.canvas.height,
    elapsedMs: Math.round(performance.now() - started),
  }
}

/* ---- 本地编排入口（Worker 内/无 Worker 环境直接调用） ---- */

export async function runVideoOpLocally(
  op: VideoOp,
  files: File[],
  params: AnyVideoParams,
  hooks?: VideoRunHooks,
): Promise<VideoResultItem> {
  const staticErr = validateVideoParams(op, params, files.length)
  if (staticErr) throw new Error(staticErr)
  const limitErr = checkFileLimits(files)
  if (limitErr) throw new Error(limitErr)
  if (!files.length) throw new Error('请先选择视频文件')
  hooks?.onProgress?.(0.05, '准备中…')
  switch (op) {
    case 'convert':
      return runConvertOp(files[0], params as ConvertParams, hooks)
    case 'mute':
      return runMuteOp(files[0], params as MuteParams, hooks)
    case 'trim':
      return runTrimOp(files[0], params as TrimParams, hooks)
    case 'compress':
      return runCompressOp(files[0], params as CompressParams, hooks)
    case 'merge':
      return runMergeOp(files, params as MergeParams, hooks)
    case 'frame':
      return runFrameOp(files[0], params as FrameParams, hooks)
  }
}

/** 重编码类 op（Worker 分派候选；frame/纯 remux 主线程直调，见 spec §8.1 Q4） */
export const WORKER_OPS: VideoOp[] = ['convert', 'trim', 'merge', 'compress']

/** op 是否走 Worker（frame 固定主线程；纯转封装/去音轨主线程直调） */
export function shouldRunInWorker(op: VideoOp, params?: AnyVideoParams): boolean {
  if (!WORKER_OPS.includes(op)) return false
  if (op === 'convert' && params) {
    const p = params as ConvertParams
    // keep/keep（纯转封装）与 keep/none（等价去音轨）主线程直调
    return !(p.videoCodec === 'keep' && (p.audio === 'keep' || p.audio === 'none'))
  }
  if (op === 'trim' && params) {
    return (params as TrimParams).mode === 'precise'
  }
  return true
}

// re-export 供调用方静态校验默认码率
export { DEFAULT_OPUS_BITRATE }

// video-studio/engine/types —— 视频工坊引擎类型与上限（DEV-16 批一）
// 六 op：convert / trim / merge / compress / frame / mute（mute 内嵌为 convert 的 audio:'none'，不单列 manifest 条目）

export type VideoOp = 'convert' | 'trim' | 'merge' | 'compress' | 'frame' | 'mute'

/** 输出容器（mediabunny 全支持：MP4/MOV/WebM/MKV） */
export type VideoContainer = 'mp4' | 'mov' | 'webm' | 'mkv'

/** 视频编码选项（keep=随源直通；重编码档按内核探针启用） */
export type VideoCodecOption = 'keep' | 'avc' | 'vp9' | 'vp8' | 'av1'

/** 音频处置（keep=随源；none=去音轨；aac/opus=重编码） */
export type AudioOption = 'keep' | 'none' | 'aac' | 'opus'

/** 裁剪模式：fast=关键帧对齐重封装；precise=重编码帧精确 */
export type TrimMode = 'fast' | 'precise'

export interface ConvertParams {
  format: VideoContainer
  videoCodec: VideoCodecOption
  audio: AudioOption
  /** kbps；undefined=跟随质量默认 */
  videoBitrate?: number
  /** kbps；aac/opus 时的目标码率 */
  audioBitrate?: number
}

export interface TrimParams {
  /** 秒，0.01 精度，0 ≤ start < end ≤ duration */
  start: number
  end: number
  mode: TrimMode
  /** keep=保持源容器 */
  format: 'keep' | VideoContainer
  videoCodec: VideoCodecOption
  audio: AudioOption
}

export interface MergeParams {
  /**
   * false=要求各段参数一致后无损拼接；
   * true=统一重编码（以 target* 参数为准）
   */
  unify: boolean
  /** unify=true 时的目标容器 */
  format?: VideoContainer
  videoCodec?: Exclude<VideoCodecOption, 'keep'>
  audio?: Exclude<AudioOption, 'keep'>
  /** unify=true 时目标高度（0=取首段） */
  targetHeight?: number
  /** unify=true 时目标帧率（0=取首段） */
  targetFps?: number
  /** kbps */
  videoBitrate?: number
  audioBitrate?: number
}

export type CompressResolution = 'keep' | 1080 | 720 | 480
export type CompressFps = 0 | 60 | 30 | 24
export type TargetMode = 'quality' | 'bitrate' | 'size'

export interface CompressParams {
  resolution: CompressResolution
  fps: CompressFps
  videoCodec: Exclude<VideoCodecOption, 'keep'>
  targetMode: TargetMode
  /** quality 档 1–100（映射 low/medium/high/veryhigh） */
  quality: number
  /** bitrate 模式，kbps */
  targetBitrate: number
  /** size 模式，MB；换算 目标码率 = 大小×8×1024×1024/时长 − 音频码率 */
  targetSizeMB: number
  audio: AudioOption
  audioBitrate?: number
}

export interface FrameParams {
  /** 秒 */
  time: number
  format: 'png' | 'jpeg' | 'webp'
  jpegQuality: number
  /** keep=原尺寸；720=宽（或高，竖屏）≤720 */
  scale: 'keep' | 720
}

export interface MuteParams {
  /** keep=保持源容器 */
  format: 'keep' | VideoContainer
}

export type AnyVideoParams = ConvertParams | TrimParams | MergeParams | CompressParams | FrameParams | MuteParams

/* ---- 输入上限（spec §8.1 Q2 拍板） ---- */
export const MAX_FILE_BYTES = 1024 * 1024 * 1024
export const MAX_DURATION_SEC = 2 * 3600
export const MAX_MERGE_SEGMENTS = 10
/** 移动端（<768px 视口）上限 */
export const MAX_FILE_BYTES_MOBILE = 800 * 1024 * 1024

/** 音频重编码默认码率（kbps） */
export const DEFAULT_AAC_BITRATE = 128
export const DEFAULT_OPUS_BITRATE = 96
/** 目标大小模式下，先从码率预算中扣掉的音频预算 */
export const SIZE_MODE_AUDIO_BUDGET_KBPS = 128
/** 目标大小模式允许的最低视频码率（kbps），低于视为不可行 */
export const MIN_VIDEO_BITRATE_KBPS = 200

/** 压缩质量档 1–100 → mediabunny Quality */
export function qualityToName(quality: number): 'low' | 'medium' | 'high' | 'veryhigh' {
  if (quality <= 40) return 'low'
  if (quality <= 70) return 'medium'
  if (quality <= 90) return 'high'
  return 'veryhigh'
}

/**
 * 目标大小 → 视频目标码率（kbps）。
 * 目标码率 = 大小×8×1024×1024/时长 − 音频预算；低于下限返回 null（不可行）。
 */
export function bitrateForTargetSize(targetSizeMB: number, durationSec: number, audioBudgetKbps = SIZE_MODE_AUDIO_BUDGET_KBPS): number | null {
  if (!(durationSec > 0)) return null
  const totalKbps = (targetSizeMB * 8 * 1024 * 1024) / durationSec / 1024
  const video = Math.floor(totalKbps - audioBudgetKbps)
  return video >= MIN_VIDEO_BITRATE_KBPS ? video : null
}

export interface VideoResultItem {
  /** 输入文件名（merge 为首个） */
  name: string
  outName: string
  blob: Blob
  mime: string
  inputBytes: number
  outputBytes: number
  /** 实际路径：remux（秒级）/ encode（重编码）/ frame（截帧） */
  mode: 'remux' | 'encode' | 'frame'
  durationSec?: number
  width?: number
  height?: number
  /** trim fast 模式入点对齐关键帧后的实际起点（秒） */
  actualStart?: number
  elapsedMs: number
}

export interface VideoRunHooks {
  signal?: AbortSignal
  /** 进度 0-1 与文案 */
  onProgress?: (frac: number, text: string) => void
}

export interface VideoFileMeta {
  name: string
  sizeBytes: number
  container: string
  videoCodec: string | null
  width: number
  height: number
  durationSec: number | null
  fps: number | null
  hasAudio: boolean
  audioCodec: string | null
}

export function videoOutputName(input: string, op: VideoOp, ext: string): string {
  const dot = input.lastIndexOf('.')
  const base = dot > 0 ? input.slice(0, dot) : input
  return `${base}-${op}.${ext}`
}

export function containerMime(format: VideoContainer): string {
  return format === 'webm' ? 'video/webm'
    : format === 'mkv' ? 'video/x-matroska'
    : format === 'mov' ? 'video/quicktime'
    : 'video/mp4'
}

export function frameMime(format: FrameParams['format']): string {
  return format === 'png' ? 'image/png' : format === 'webp' ? 'image/webp' : 'image/jpeg'
}

export function fmtDuration(sec: number | null | undefined): string {
  if (sec == null || !Number.isFinite(sec) || sec < 0) return '--:--'
  const total = Math.floor(sec)
  const h = Math.floor(total / 3600)
  const m = Math.floor((total % 3600) / 60)
  const s = total % 60
  const cs = Math.floor((sec % 1) * 100)
  const core = `${String(m).padStart(2, '0')}:${String(s).padStart(2, '0')}.${String(cs).padStart(2, '0')}`
  return h > 0 ? `${String(h).padStart(2, '0')}:${core}` : core
}

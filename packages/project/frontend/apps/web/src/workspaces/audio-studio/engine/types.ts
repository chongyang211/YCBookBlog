// audio-studio/engine/types —— 音频工坊引擎类型（DEV-14 批一，P0 按现实调整口径）
// P0：主线程 WebAudio 解码单轨 + WAV/MP3 输出；mediabunny/WebCodecs/Worker 化随 DEV-15 补

export type AudioOp = 'convert' | 'trim' | 'merge' | 'volume' | 'extract'

export type AudioFormat = 'wav' | 'mp3'

export type Mp3Bitrate = 128 | 192 | 256 | 320

/** 解码结果（每声道一份 Float32） */
export interface DecodedAudio {
  sampleRate: number
  channels: number
  /** 每声道样本数 */
  length: number
  /** 秒 */
  duration: number
  data: Float32Array[]
}

export interface AudioResultItem {
  /** 输入文件名（merge 时为首个文件名） */
  name: string
  outName: string
  blob: Blob
  mime: string
  inputBytes: number
  outputBytes: number
  /** 输出实际时长（秒） */
  durationSec: number
  sampleRate: number
  channels: number
  elapsedMs: number
}

export interface AudioRunHooks {
  signal?: AbortSignal
  /** 进度 0-1 与文案 */
  onProgress?: (frac: number, text: string) => void
}

export interface ConvertParams {
  format: AudioFormat
  bitrate: Mp3Bitrate
  /** 0=保持；常用档 8000–96000 */
  sampleRate: number
  /** 0=保持；1/2 */
  channels: 0 | 1 | 2
}

export interface TrimParams {
  start: number
  end: number
  /** 秒，≥0，线性曲线 */
  fadeIn: number
  fadeOut: number
  format: AudioFormat
  bitrate: Mp3Bitrate
}

export interface MergeSegment {
  /** 每段可选裁剪区间（秒） */
  start?: number
  end?: number
}

export interface MergeParams {
  segments: MergeSegment[]
  /** 0=取输入最大值 */
  targetSampleRate: number
  /** 0=取最大值；单/双混流时单→双复制 */
  targetChannels: 0 | 1 | 2
  /** 段间静音 0–5000ms */
  gapMs: number
  format: AudioFormat
  bitrate: Mp3Bitrate
}

export interface VolumeParams {
  /** −24～+24 dB */
  gainDb: number
  /** true 时两遍法：先算峰值再增益（gainDb 失效） */
  normalize: boolean
  /** −6～0 dBFS */
  targetPeakDb: number
  format: AudioFormat
  bitrate: Mp3Bitrate
}

export interface ExtractParams {
  /** DEV-16 升级：m4a（AAC 源无损直通/重编码）/ogg（Opus，内核可用时）随 mediabunny 引入 */
  format: 'mp3' | 'wav' | 'm4a' | 'ogg'
  bitrate: Mp3Bitrate
  /** 可选片段（秒） */
  start?: number
  end?: number
}

/* ---- 输入上限（spec §8.1 Q2 拍板） ---- */
export const MAX_FILE_BYTES = 300 * 1024 * 1024
export const MAX_DURATION_SEC = 2 * 3600
export const MAX_MERGE_SEGMENTS = 20
export const MAX_GAP_MS = 5000

/** 常用采样率档（0=保持） */
export const SAMPLE_RATES = [8000, 11025, 16000, 22050, 32000, 44100, 48000, 88200, 96000]

export function audioOutputName(input: string, op: AudioOp, ext: string): string {
  const dot = input.lastIndexOf('.')
  const base = dot > 0 ? input.slice(0, dot) : input
  return `${base}-${op}.${ext}`
}

export function audioMime(format: AudioFormat): string {
  return format === 'mp3' ? 'audio/mpeg' : 'audio/wav'
}

export function fmtDuration(sec: number): string {
  if (!Number.isFinite(sec) || sec < 0) return '--:--'
  const m = Math.floor(sec / 60)
  const s = Math.floor(sec % 60)
  const cs = Math.floor((sec % 1) * 100)
  return `${String(m).padStart(2, '0')}:${String(s).padStart(2, '0')}.${String(cs).padStart(2, '0')}`
}

// audio-studio/engine/operations —— 5 个 P0 操作的参数校验与编排（DEV-14 批一）
// convert / trim / merge / volume / extract；编码输出仅 WAV/MP3（spec §8.1 拍板口径）
// P0 主线程管线：decodeAudioData 解码 → processDecoded（纯函数，可测）→ encode

import { decodeAudioBlob } from './decode'
import { encodeMp3 } from './mp3-lame'
import {
  applyFades,
  applyGain,
  dbToGain,
  gainToDb,
  mixChannels,
  peakOf,
  resampleLinear,
  silenceChannels,
  sliceChannels,
} from './pcm'
import { encodeWav } from './wav-writer'
import {
  MAX_DURATION_SEC,
  MAX_FILE_BYTES,
  MAX_GAP_MS,
  MAX_MERGE_SEGMENTS,
  SAMPLE_RATES,
  audioMime,
  audioOutputName,
  type AudioOp,
  type AudioResultItem,
  type AudioRunHooks,
  type ConvertParams,
  type DecodedAudio,
  type ExtractParams,
  type MergeParams,
  type Mp3Bitrate,
  type TrimParams,
  type VolumeParams,
} from './types'

export type AnyAudioParams = ConvertParams | TrimParams | MergeParams | VolumeParams | ExtractParams

/* ---- 静态参数校验（不依赖解码时长） ---- */

export function validateAudioParams(
  op: AudioOp,
  params: AnyAudioParams,
  fileCount = 1,
): string | null {
  const p = params as ConvertParams & TrimParams & MergeParams & VolumeParams & ExtractParams
  if (op === 'extract') {
    // DEV-16 升级：m4a/ogg 档由 mediabunny 路径处理，运行时按内核能力判定（resolveExtractTarget）
    if (!['wav', 'mp3', 'm4a', 'ogg'].includes(p.format)) return '输出格式仅支持 WAV / MP3 / M4A / OGG'
  } else {
    if (p.format !== 'wav' && p.format !== 'mp3') return '输出格式仅支持 WAV / MP3'
  }
  if (p.format === 'mp3' && ![128, 192, 256, 320].includes(p.bitrate)) return 'MP3 码率仅支持 128/192/256/320 kbps'
  if ((op === 'convert' || op === 'extract') && p.sampleRate !== undefined && p.sampleRate !== 0 && !SAMPLE_RATES.includes(p.sampleRate)) {
    return `采样率档位无效（可选：保持 / ${SAMPLE_RATES.join(' / ')}）`
  }
  if ((op === 'convert') && p.channels !== undefined && ![0, 1, 2].includes(p.channels)) return '声道仅支持 保持 / 单声道 / 双声道'
  if (op === 'trim') {
    const t = params as TrimParams
    if (!(t.start >= 0)) return '裁剪起点不能为负'
    if (!(t.end > t.start)) return '裁剪终点必须大于起点'
    if (t.fadeIn < 0 || t.fadeOut < 0) return '淡入淡出时长不能为负'
  }
  if (op === 'merge') {
    const m = params as MergeParams
    if (!m.segments.length) return '请至少选择一段音频'
    if (m.segments.length > MAX_MERGE_SEGMENTS) return `拼接段数不能超过 ${MAX_MERGE_SEGMENTS}`
    if (m.gapMs < 0 || m.gapMs > MAX_GAP_MS) return `段间静音须在 0–${MAX_GAP_MS}ms`
    if (m.targetSampleRate !== 0 && m.targetSampleRate !== undefined && !SAMPLE_RATES.includes(m.targetSampleRate)) {
      return '目标采样率档位无效'
    }
    if (![0, 1, 2].includes(m.targetChannels)) return '目标声道仅支持 自动 / 单声道 / 双声道'
    if (fileCount !== m.segments.length) return `拼接需要 ${m.segments.length} 个输入文件`
  }
  if (op === 'volume') {
    const v = params as VolumeParams
    if (v.gainDb < -24 || v.gainDb > 24) return '增益范围 −24～+24 dB'
    if (v.targetPeakDb < -6 || v.targetPeakDb > 0) return '目标峰值须在 −6～0 dBFS'
  }
  if (op === 'extract') {
    const e = params as ExtractParams
    if (e.start !== undefined && e.start < 0) return '提取起点不能为负'
    if (e.start !== undefined && e.end !== undefined && !(e.end > e.start)) return '提取终点必须大于起点'
  }
  return null
}

/* ---- 解码后校验（依赖 duration） ---- */

export function validateAgainstDuration(
  op: AudioOp,
  params: AnyAudioParams,
  decoded: DecodedAudio,
): string | null {
  if (decoded.duration > MAX_DURATION_SEC) return `音频时长超过上限（≤2 小时）`
  const p = params as TrimParams & ExtractParams & MergeParams
  if (op === 'trim') {
    if (p.start >= decoded.duration) return '裁剪起点超出音频时长'
    if (p.end > decoded.duration + 1e-6) return '裁剪终点超出音频时长'
    if (p.fadeIn + p.fadeOut >= p.end - p.start) return '淡入淡出总时长须小于裁剪输出时长'
  }
  if (op === 'extract' && p.start !== undefined && p.end !== undefined) {
    if (p.start >= decoded.duration) return '提取起点超出音轨时长'
    if (p.end > decoded.duration + 1e-6) return '提取终点超出音轨时长'
  }
  return null
}

/* ---- 处理（纯函数：decoded in → channels out） ---- */

function codecOf(params: AnyAudioParams): { format: 'wav' | 'mp3'; bitrate: Mp3Bitrate } {
  const p = params as ConvertParams
  return { format: p.format, bitrate: p.bitrate }
}

/** processDecoded 输出数据的实际采样率：编码器必须按它写头，否则重采样后的音频会被按原采样率播放（变调、时长错） */
export function outputSampleRate(op: AudioOp, params: AnyAudioParams, inputs: DecodedAudio[]): number {
  if (op === 'convert') {
    const target = (params as ConvertParams).sampleRate
    return target > 0 ? target : inputs[0].sampleRate
  }
  if (op === 'merge') {
    const target = (params as MergeParams).targetSampleRate
    return target > 0 ? target : Math.max(...inputs.map((d) => d.sampleRate))
  }
  return inputs[0].sampleRate
}

/** 统一采样率/声道（convert / merge 共用） */
function unify(
  channels: Float32Array[],
  sampleRate: number,
  targetSampleRate: number,
  targetChannels: 0 | 1 | 2,
): { data: Float32Array[]; sampleRate: number; channels: 1 | 2 } {
  const ch: 1 | 2 = targetChannels === 0 ? (channels.length >= 2 ? 2 : 1) : targetChannels
  const rate = targetSampleRate > 0 ? targetSampleRate : sampleRate
  let data = mixChannels(channels, ch)
  data = resampleLinear(data, sampleRate, rate)
  return { data, sampleRate: rate, channels: ch }
}

/** 解码结果 → 输出声道数据（op 语义在这里收敛，单测覆盖点） */
export function processDecoded(op: AudioOp, params: AnyAudioParams, inputs: DecodedAudio[]): Float32Array[] {
  if (op === 'convert') {
    const p = params as ConvertParams
    const d = inputs[0]
    return unify(d.data, d.sampleRate, p.sampleRate, p.channels).data
  }
  if (op === 'trim') {
    const p = params as TrimParams
    const d = inputs[0]
    const sliced = sliceChannels(d.data, p.start * d.sampleRate, p.end * d.sampleRate)
    applyFades(sliced, d.sampleRate, p.fadeIn, p.fadeOut)
    return sliced
  }
  if (op === 'merge') {
    const p = params as MergeParams
    // 目标采样率/声道：0 = 取输入最大值
    const rate = p.targetSampleRate > 0 ? p.targetSampleRate : Math.max(...inputs.map((d) => d.sampleRate))
    const ch = p.targetChannels !== 0 ? p.targetChannels : (inputs.some((d) => d.channels >= 2) ? 2 : 1)
    const parts: Float32Array[][] = []
    inputs.forEach((d, i) => {
      const seg = p.segments[i]
      const start = (seg?.start ?? 0) * d.sampleRate
      const end = (seg?.end !== undefined ? seg.end : d.duration) * d.sampleRate
      const sliced = sliceChannels(d.data, start, end)
      parts.push(unify(sliced, d.sampleRate, rate, ch).data)
    })
    const gap = silenceChannels(rate, ch, p.gapMs)
    const totalLen = parts.reduce((acc, seg) => acc + seg[0].length, 0) * 1 + gap[0].length * Math.max(0, parts.length - 1)
    const out: Float32Array[] = Array.from({ length: ch }, () => new Float32Array(totalLen))
    let off = 0
    parts.forEach((seg, idx) => {
      for (let c = 0; c < ch; c++) out[c].set(seg[c], off)
      off += seg[0].length
      if (idx < parts.length - 1) {
        for (let c = 0; c < ch; c++) out[c].set(gap[c], off)
        off += gap[0].length
      }
    })
    return out
  }
  if (op === 'volume') {
    const p = params as VolumeParams
    const d = inputs[0]
    // 拷贝后原地应用（不污染调用方数据）
    const data = d.data.map((ch) => new Float32Array(ch))
    if (p.normalize) {
      const peak = peakOf(data)
      if (peak > 0) applyGain(data, dbToGain(p.targetPeakDb - gainToDb(peak)))
    } else {
      const peak = peakOf(data)
      const gain = dbToGain(p.gainDb)
      if (peak * gain > 1) throw new Error('增益后将超过 0 dBFS，请减小增益或改用峰值标准化')
      applyGain(data, gain)
    }
    return data
  }
  // extract：与 convert 同管线（P0 输出 mp3/wav；片段裁剪走解码路径）
  const p = params as ExtractParams
  const d = inputs[0]
  const start = (p.start ?? 0) * d.sampleRate
  const end = (p.end !== undefined ? p.end : d.duration) * d.sampleRate
  return sliceChannels(d.data, start, end)
}

/* ---- 编码 ---- */

export async function encodeAudio(
  format: 'wav' | 'mp3',
  channels: Float32Array[],
  sampleRate: number,
  bitrate: Mp3Bitrate,
  onProgress?: (frac: number) => void,
): Promise<Blob> {
  if (format === 'wav') {
    onProgress?.(1)
    return encodeWav(channels, sampleRate, 16)
  }
  return encodeMp3(channels, sampleRate, bitrate, onProgress)
}

/* ---- 单文件编排（merge 由工作台逐段传入多文件） ---- */

export async function runAudioOp(
  op: AudioOp,
  files: File[],
  params: AnyAudioParams,
  hooks?: AudioRunHooks,
): Promise<AudioResultItem> {
  const started = performance.now()
  hooks?.signal?.throwIfAborted()
  const staticErr = validateAudioParams(op, params, files.length)
  if (staticErr) throw new Error(staticErr)
  if (!files.length) throw new Error('请先选择音频文件')
  for (const f of files) {
    if (f.size > MAX_FILE_BYTES) return Promise.reject(new Error(`${f.name} 超过单文件上限 300MB`))
  }
  hooks?.onProgress?.(0.1, '解码中…')
  // DEV-16 extract 升级：mediabunny 主路径（M4A 直通/OGG·AAC/MP3/WAV）；null → 兜底走既有 WebAudio 管线
  if (op === 'extract') {
    hooks?.signal?.throwIfAborted()
    try {
      const { extractViaMediabunny } = await import('./extract')
      const direct = await extractViaMediabunny(files[0], params as ExtractParams, hooks)
      if (direct) return direct
    } catch (e) {
      if (hooks?.signal?.aborted || (e instanceof DOMException && e.name === 'AbortError')) throw e
      throw e
    }
    // 兜底仅支持 mp3/wav（m4a/ogg 走不到这里——mediabunny 已读入但产出 null 的场景视为容器不认）
    if ((params as ExtractParams).format !== 'mp3' && (params as ExtractParams).format !== 'wav') {
      throw new Error('该视频文件无法在本机提取音频（容器可能不受支持）')
    }
  }
  const inputs: DecodedAudio[] = []
  for (const f of files) {
    hooks?.signal?.throwIfAborted()
    inputs.push(await decodeAudioBlob(f))
  }
  hooks?.onProgress?.(0.5, '处理中…')
  const { format, bitrate } = codecOf(params)
  for (let i = 0; i < inputs.length; i++) {
    const dErr = validateAgainstDuration(op, params, inputs[i])
    if (dErr) throw new Error(files[i].name ? `${files[i].name}：${dErr}` : dErr)
  }
  const channels = processDecoded(op, params, inputs)
  const sampleRate = outputSampleRate(op, params, inputs)
  hooks?.signal?.throwIfAborted()
  hooks?.onProgress?.(0.6, '编码中…')
  const blob = await encodeAudio(format, channels, sampleRate, bitrate, (frac) => {
    hooks?.onProgress?.(0.6 + frac * 0.4, '编码中…')
  })
  const outSampleRate = sampleRate
  const outChannels = channels.length
  const outFrames = channels[0].length
  hooks?.onProgress?.(1, '完成')
  return {
    name: files[0].name,
    outName: audioOutputName(files[0].name, op, format),
    blob,
    mime: audioMime(format),
    inputBytes: files.reduce((acc, f) => acc + f.size, 0),
    outputBytes: blob.size,
    durationSec: outFrames / outSampleRate,
    sampleRate: outSampleRate,
    channels: outChannels,
    elapsedMs: Math.round(performance.now() - started),
  }
}

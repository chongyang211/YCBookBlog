// audio-studio/engine/mp3-lame —— MP3 编码（@breezystack/lamejs 懒加载，DEV-14 批一）
// 注：npm 的 lamejs@1.2.1 有 MPEGMode 未定义缺陷，使用 patched fork @breezystack/lamejs（LGPL，NOTICE 登记）
// 分块 1152 采样帧编码；Float32→Int16；进度按帧推进

import { floatToInt16 } from './pcm'
import type { Mp3Bitrate } from './types'

const FRAME = 1152

type LameOut = ArrayBufferView & { length: number }

interface LameModule {
  Mp3Encoder: new (channels: number, sampleRate: number, kbps: number) => {
    encodeBuffer(left: Int16Array, right?: Int16Array): LameOut
    flush(): LameOut
  }
}

let lamePromise: Promise<LameModule> | null = null

/** 懒加载（独立 chunk，不进入口） */
function loadLame(): Promise<LameModule> {
  if (!lamePromise) {
    lamePromise = import('@breezystack/lamejs') as Promise<LameModule>
  }
  return lamePromise
}

export async function encodeMp3(
  channels: Float32Array[],
  sampleRate: number,
  bitrate: Mp3Bitrate,
  onProgress?: (frac: number) => void,
): Promise<Blob> {
  if (channels.length < 1 || channels.length > 2) throw new Error('MP3 编码仅支持单/双声道')
  const lame = await loadLame()
  const enc = new lame.Mp3Encoder(channels.length, sampleRate, bitrate)
  const left = floatToInt16(channels[0])
  const right = channels.length === 2 ? floatToInt16(channels[1]) : null
  const frames = left.length
  const chunks: LameOut[] = []
  for (let i = 0; i < frames; i += FRAME) {
    const l = left.subarray(i, i + FRAME)
    const out = right ? enc.encodeBuffer(l, right.subarray(i, i + FRAME)) : enc.encodeBuffer(l)
    if (out.length) chunks.push(out)
    onProgress?.(Math.min(1, (i + FRAME) / frames))
  }
  const tail = enc.flush()
  if (tail.length) chunks.push(tail)
  return new Blob(chunks as BlobPart[], { type: 'audio/mpeg' })
}

/** MP3 体积预估（码率 × 时长 / 8 + 容器开销） */
export function estimateMp3Bytes(bitrate: Mp3Bitrate, durationSec: number): number {
  return Math.round((bitrate * 1000 * durationSec) / 8 + 4096)
}

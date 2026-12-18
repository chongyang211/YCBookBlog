// audio-studio/engine/wav-writer —— WAV 封装（RIFF/WAVE + PCM 16/24-bit，DEV-14 批一）
// dithering 关闭（明确口径：Float32→Int 量化不做噪声整形）；24-bit 打包 3 字节小端

import { floatToInt16, floatToInt24Packed } from './pcm'
import type { DecodedAudio } from './types'

export function encodeWavBytes(channels: Float32Array[], sampleRate: number, bitDepth: 16 | 24 = 16): Uint8Array {
  if (bitDepth !== 16 && bitDepth !== 24) throw new Error('WAV 位深仅支持 16/24')
  if (!channels.length || !channels[0].length) throw new Error('无音频数据可写')
  const numChannels = channels.length
  const frames = channels[0].length
  const bytesPerSample = bitDepth / 8
  const blockAlign = numChannels * bytesPerSample
  const dataBytes = frames * blockAlign
  const buffer = new ArrayBuffer(44 + dataBytes)
  const view = new DataView(buffer)

  const writeStr = (off: number, s: string): void => {
    for (let i = 0; i < s.length; i++) view.setUint8(off + i, s.charCodeAt(i))
  }

  writeStr(0, 'RIFF')
  view.setUint32(4, 36 + dataBytes, true)
  writeStr(8, 'WAVE')
  writeStr(12, 'fmt ')
  view.setUint32(16, 16, true) // fmt 块长度（PCM 固定 16）
  view.setUint16(20, 1, true) // audioFormat = PCM
  view.setUint16(22, numChannels, true)
  view.setUint32(24, sampleRate, true)
  view.setUint32(28, sampleRate * blockAlign, true) // byteRate
  view.setUint16(32, blockAlign, true)
  view.setUint16(34, bitDepth, true)
  writeStr(36, 'data')
  view.setUint32(40, dataBytes, true)

  // 交错写样本
  let off = 44
  if (bitDepth === 16) {
    const q = channels.map((ch) => floatToInt16(ch))
    for (let f = 0; f < frames; f++) {
      for (let c = 0; c < numChannels; c++) {
        view.setInt16(off, q[c][f], true)
        off += 2
      }
    }
  } else {
    // 24-bit：逐声道打包后按帧交错
    const bytes = new Uint8Array(buffer)
    const packed = channels.map((ch) => floatToInt24Packed(ch))
    for (let f = 0; f < frames; f++) {
      for (let c = 0; c < numChannels; c++) {
        const p = packed[c]
        bytes[off] = p[f * 3]
        bytes[off + 1] = p[f * 3 + 1]
        bytes[off + 2] = p[f * 3 + 2]
        off += 3
      }
    }
  }
  return new Uint8Array(buffer)
}

export function encodeWav(channels: Float32Array[], sampleRate: number, bitDepth: 16 | 24 = 16): Blob {
  return new Blob([encodeWavBytes(channels, sampleRate, bitDepth).slice().buffer as ArrayBuffer], { type: 'audio/wav' })
}

/** WAV 体积预估（spec §3.3 口径） */
export function estimateWavBytes(sampleRate: number, channels: number, bitDepth: 16 | 24, durationSec: number): number {
  return Math.round(44 + sampleRate * channels * (bitDepth / 8) * durationSec)
}

/** 解码结果直接编码 WAV（bitDepth 默认 16） */
export function encodeWavFromDecoded(decoded: DecodedAudio, bitDepth: 16 | 24 = 16): Blob {
  return encodeWav(decoded.data, decoded.sampleRate, bitDepth)
}

// audio-studio/engine/decode —— 音频解码（主线程 Web Audio decodeAudioData 单轨，DEV-14 批一）
// P0 口径：浏览器原生解容器（MP3/WAV/M4A/OGG 视内核）；mediabunny+WebCodecs 主路径随 DEV-15 补

import type { DecodedAudio } from './types'

type AudioContextCtor = new () => {
  decodeAudioData(data: ArrayBuffer): Promise<AudioBuffer>
  close(): Promise<void>
}

function getAudioContextCtor(): AudioContextCtor | null {
  const w = window as unknown as Record<string, AudioContextCtor | undefined>
  return w.AudioContext ?? w.webkitAudioContext ?? null
}

export function hasWebAudio(): boolean {
  return getAudioContextCtor() !== null
}

/** Blob → Float32 声道数组（解码失败抛中文错误） */
export async function decodeAudioBlob(file: Blob): Promise<DecodedAudio> {
  const Ctor = getAudioContextCtor()
  if (!Ctor) throw new Error('当前环境不支持 Web Audio 解码')
  const buf = await file.arrayBuffer()
  const ctx = new Ctor()
  let audio: AudioBuffer
  try {
    audio = await ctx.decodeAudioData(buf)
  } catch {
    throw new Error('音频解码失败（格式可能不受当前环境支持，或文件已损坏）')
  } finally {
    void ctx.close().catch(() => {})
  }
  const channels = audio.numberOfChannels
  const length = audio.length
  const data: Float32Array[] = []
  for (let c = 0; c < channels; c++) {
    data.push(new Float32Array(audio.getChannelData(c)))
  }
  return {
    sampleRate: audio.sampleRate,
    channels,
    length,
    duration: length / audio.sampleRate,
    data,
  }
}

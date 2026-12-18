// audio-studio/engine/m4a-encode —— PCM → M4A（AAC）编码（DEV-17 批三，铃声用）
// mediabunny AudioSampleSource：WebCodecs AudioEncoder 可用才启用；逐块喂 AudioSample 控制 2h 长轨内存

type MediaBunny = typeof import('mediabunny')

export interface M4aEncodeResult {
  blob: Blob
  bytes: number
}

/** PCM（每声道一份 Float32）→ M4A（AAC-LC） */
export async function encodeM4a(
  channels: Float32Array[],
  sampleRate: number,
  bitrateKbps = 128,
  onProgress?: (frac: number) => void,
): Promise<M4aEncodeResult> {
  let m: MediaBunny
  try {
    m = await import('mediabunny')
  } catch {
    throw new Error('mediabunny 不可用，无法输出 M4A（可改用 MP3 / WAV）')
  }
  if (!(await m.canEncodeAudio('aac', { numberOfChannels: channels.length, sampleRate }))) {
    throw new Error('当前环境不支持 AAC 编码，可改用 MP3 / WAV 输出')
  }
  const target = new m.BufferTarget()
  const output = new m.Output({ format: new m.Mp4OutputFormat(), target: target as never })
  const source = new m.AudioSampleSource({ codec: 'aac', bitrate: bitrateKbps * 1000 })
  output.addAudioTrack(source)
  await output.start()
  const nch = channels.length
  const total = channels[0]?.length ?? 0
  // 每块约 1 秒的样本量，控制单块内存
  const chunk = Math.max(1, sampleRate)
  let written = 0
  for (let start = 0; start < total; start += chunk) {
    const end = Math.min(total, start + chunk)
    const frames = end - start
    const planar = new Float32Array(frames * nch)
    for (let c = 0; c < nch; c++) planar.set(channels[c].subarray(start, end), c * frames)
    const sample = new m.AudioSample({
      format: 'f32-planar',
      sampleRate,
      numberOfChannels: nch,
      timestamp: written / sampleRate,
      data: planar,
    })
    await source.add(sample)
    sample.close()
    written = end
    onProgress?.(total > 0 ? end / total : 1)
  }
  await output.finalize()
  if (!target.buffer) throw new Error('M4A 输出为空')
  return { blob: new Blob([target.buffer], { type: 'audio/mp4' }), bytes: target.buffer.byteLength }
}

// audio-studio/examples —— 示例音频（DEV-14 批二，脚本合成 ≤200KB，无版权素材）
// 正弦和弦 + 包络，运行时生成 WAV File；短音 3s（8kHz 单声道 ≈48KB）、长音 10s（8kHz 单声道 ≈160KB）

import { encodeWavBytes } from './engine/wav-writer'

function chordTone(sampleRate: number, seconds: number, freqs: number[]): Float32Array {
  const n = Math.round(seconds * sampleRate)
  const out = new Float32Array(n)
  const fadeN = Math.min(n, Math.round(sampleRate * 0.05))
  for (let i = 0; i < n; i++) {
    let s = 0
    for (const f of freqs) s += Math.sin((2 * Math.PI * f * i) / sampleRate) / freqs.length
    // 首尾 50ms 线性包络防爆音
    const env = Math.min(1, i / fadeN, (n - 1 - i) / fadeN)
    out[i] = s * 0.6 * env
  }
  return out
}

export type ExampleKind = 'short' | 'long'

export function makeExampleAudio(kind: ExampleKind): File {
  const rate = 8000
  const seconds = kind === 'short' ? 3 : 10
  // 短音：C-E-G 和弦单音；长音：三段音序（便于裁剪/拼接体验）
  const data =
    kind === 'short'
      ? chordTone(rate, seconds, [262, 330, 392])
      : (() => {
          const a = chordTone(rate, seconds / 3, [262, 330, 392])
          const b = chordTone(rate, seconds / 3, [294, 370, 440])
          const c = chordTone(rate, seconds / 3, [220, 277, 330])
          return new Float32Array([...a, ...b, ...c])
        })()
  const bytes = encodeWavBytes([data], rate, 16)
  return new File([bytes.slice().buffer as ArrayBuffer], kind === 'short' ? '示例-和弦短音.wav' : '示例-音序长音.wav', {
    type: 'audio/wav',
    lastModified: Date.now(),
  })
}

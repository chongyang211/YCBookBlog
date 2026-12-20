<!-- MediaBench —— 浏览器基准页探针（DEV-22，DEV-only 懒加载）
     用途：在真实浏览器内核里度量纯函数与 Canvas 编解码路径，为 plan/05 §4.5 质量基线留档。
     访问：npm run dev 后 #/dev/bench；结果可复制 JSON 留档到 packages/project/quality/。 -->
<script setup lang="ts">
import { ref } from 'vue'
import { resampleLinear } from '../workspaces/audio-studio/engine/pcm'
import { computePeaks } from '../workspaces/audio-studio/engine/waveform'
import { encodeWavBytes } from '../workspaces/audio-studio/engine/wav-writer'
import { normCropRect } from '../workspaces/image-studio/engine/image'

interface Row { name: string; ms: number; note: string }
const rows = ref<Row[]>([])
const running = ref(false)
const jsonOut = ref('')

function lcg(seed: number) {
  let s = seed >>> 0
  return () => ((s = (s * 1664525 + 1013904223) >>> 0), s / 0xffffffff)
}
async function bench(name: string, rounds: number, note: string, fn: () => unknown | Promise<unknown>) {
  for (let i = 0; i < 3; i++) await fn()
  const t0 = performance.now()
  for (let i = 0; i < rounds; i++) await fn()
  rows.value.push({ name, ms: +((performance.now() - t0) / rounds).toFixed(4), note })
}

async function makeSourceBlob(w: number, h: number): Promise<Blob> {
  const c = document.createElement('canvas')
  c.width = w
  c.height = h
  const ctx = c.getContext('2d')!
  const img = ctx.createImageData(w, h)
  for (let i = 0; i < img.data.length; i++) img.data[i] = (i * 31) % 256
  ctx.putImageData(img, 0, 0)
  return new Promise((res) => c.toBlob((b) => res(b!), 'image/png'))
}

async function run() {
  running.value = true
  rows.value = []
  try {
    const rand = lcg(42)
    const mono = Float32Array.from({ length: 48000 * 10 }, () => rand() * 2 - 1)
    const stereo = [mono, Float32Array.from(mono)]
    await bench('resampleLinear 48k→8k 10s 立体声', 10, '纯函数（与 Node 基线同口径）', () => resampleLinear(stereo, 48000, 8000))
    await bench('computePeaks 10s 立体声 → 1000 桶', 50, '纯函数', () => computePeaks(stereo, 1000))
    await bench('encodeWavBytes 10s 单声道 16-bit', 20, '纯函数', () => encodeWavBytes([mono], 48000, 16))
    await bench('normCropRect 100 万次', 5, '纯函数', () => {
      for (let i = 0; i < 1_000_000; i++) normCropRect(1920, 1080, { x: 0.1, y: 0.2, w: 0.5, h: 0.5 })
    })

    // Canvas 编解码探针（仅浏览器可测）
    const blob = await makeSourceBlob(1920, 1080)
    await bench('createImageBitmap 解码 1920×1080 PNG', 20, '浏览器解码路径', async () => {
      const bmp = await createImageBitmap(blob)
      bmp.close()
    })
    const bmp = await createImageBitmap(blob)
    const c = document.createElement('canvas')
    c.width = 1920
    c.height = 1080
    const ctx = c.getContext('2d')!
    ctx.drawImage(bmp, 0, 0)
    for (const type of ['image/png', 'image/jpeg', 'image/webp']) {
      await bench(`canvas.toBlob 编码 ${type} 1920×1080`, 10, '浏览器编码路径', () =>
        new Promise<void>((res) => c.toBlob(() => res(), type)),
      )
    }
    bmp.close()
    jsonOut.value = JSON.stringify(
      { date: new Date().toISOString(), ua: navigator.userAgent, rows: rows.value },
      null,
      2,
    )
  } finally {
    running.value = false
  }
}
</script>

<template>
  <div style="max-width: 860px; margin: 0 auto; padding: 24px; font-family: system-ui, sans-serif">
    <h1 style="font-size: 20px">媒体基准探针（DEV-only）</h1>
    <p style="color: #5e6a7e; font-size: 13px">
      结果可复制留档到 <code>packages/project/quality/</code>；机器口径见 JSON 内 userAgent。
    </p>
    <button :disabled="running" style="padding: 8px 16px" @click="run">{{ running ? '运行中…' : '运行基准' }}</button>
    <table v-if="rows.length" style="width: 100%; margin-top: 16px; border-collapse: collapse; font-size: 13px">
      <thead>
        <tr style="text-align: left; border-bottom: 1px solid #ddd">
          <th style="padding: 6px">用例</th>
          <th style="padding: 6px">均值</th>
          <th style="padding: 6px">口径</th>
        </tr>
      </thead>
      <tbody>
        <tr v-for="r in rows" :key="r.name" style="border-bottom: 1px solid #eee">
          <td style="padding: 6px">{{ r.name }}</td>
          <td style="padding: 6px">{{ r.ms }} ms</td>
          <td style="padding: 6px; color: #5e6a7e">{{ r.note }}</td>
        </tr>
      </tbody>
    </table>
    <textarea
      v-if="jsonOut"
      readonly
      :value="jsonOut"
      style="width: 100%; height: 320px; margin-top: 16px; font-family: monospace; font-size: 12px"
    ></textarea>
  </div>
</template>

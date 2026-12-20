// bench-media —— Node 纯函数基准（DEV-22）
// 运行：npx vite-node scripts/bench-media.ts（或 npm run bench:media）
// 产出：packages/project/quality/baseline-node.json（入库留档；不设硬门禁，回归对比靠报告）
// 口径：只测无 DOM/解码依赖的纯函数；每组 预热 + 固定轮数取均值；结果附机器口径字段。
import { writeFileSync, mkdirSync } from 'node:fs'
import { join, dirname } from 'node:path'
import { fileURLToPath } from 'node:url'
import { resampleLinear } from '../src/workspaces/audio-studio/engine/pcm'
import { computePeaks } from '../src/workspaces/audio-studio/engine/waveform'
import { encodeWavBytes } from '../src/workspaces/audio-studio/engine/wav-writer'
import { normCropRect } from '../src/workspaces/image-studio/engine/image'
import { gifEstimateBytes } from '../src/workspaces/video-studio/engine/gif'
import { bitrateForTargetSize } from '../src/workspaces/video-studio/engine/types'

const root = join(dirname(fileURLToPath(import.meta.url)), '..', '..', '..', '..')
const outDir = join(root, 'quality')
mkdirSync(outDir, { recursive: true })

/** 确定性伪随机（LCG），避免 Math.random 造成轮间差异 */
function lcg(seed: number) {
  let s = seed >>> 0
  return () => ((s = (s * 1664525 + 1013904223) >>> 0), s / 0xffffffff)
}

interface CaseResult {
  name: string
  unit: string
  rounds: number
  meanMs: number
  opsPerSec: number
  note: string
}

function bench(name: string, rounds: number, note: string, fn: () => unknown): CaseResult {
  for (let i = 0; i < 3; i++) fn() // 预热
  const t0 = performance.now()
  for (let i = 0; i < rounds; i++) fn()
  const meanMs = (performance.now() - t0) / rounds
  return { name, unit: 'ms', rounds, meanMs: +meanMs.toFixed(4), opsPerSec: +(1000 / meanMs).toFixed(1), note }
}

// ---- 数据集（确定性） ----
const rand = lcg(42)
const mono60s = Float32Array.from({ length: 48000 * 60 }, () => rand() * 2 - 1) // 60s @48kHz
const stereo2x = [mono60s, Float32Array.from(mono60s)]
const pixels = new Uint8ClampedArray(1920 * 1080 * 4)
for (let i = 0; i < pixels.length; i++) pixels[i] = (i * 31) % 256

const results: CaseResult[] = [
  bench('resampleLinear 48k→8k 60s 立体声', 5, '音频变速/提取路径的线性插值重采样', () => {
    resampleLinear(stereo2x, 48000, 8000)
  }),
  bench('computePeaks 60s 立体声 → 2000 桶', 20, '波形渲染分桶', () => {
    computePeaks(stereo2x, 2000)
  }),
  bench('encodeWavBytes 60s 单声道 16-bit', 10, 'WAV 导出封装（含量化）', () => {
    encodeWavBytes([mono60s], 48000, 16)
  }),
  bench('grayscale 单遍像素循环 1920×1080', 20, '像素级单遍遍历参考实现（滤镜类上界估计）', () => {
    for (let i = 0; i < pixels.length; i += 4) {
      const g = (pixels[i] * 299 + pixels[i + 1] * 587 + pixels[i + 2] * 114) / 1000
      pixels[i] = pixels[i + 1] = pixels[i + 2] = g
    }
  }),
  bench('normCropRect 100 万次', 3, '裁剪矩形归一化（纯数值）', () => {
    for (let i = 0; i < 1_000_000; i++) normCropRect(1920, 1080, { x: 0.1, y: 0.2, w: 0.5, h: 0.5 })
  }),
  bench('gifEstimateBytes/bitrateForTargetSize 各 100 万次', 3, '预估与码率换算（纯数值）', () => {
    let acc = 0
    for (let i = 0; i < 1_000_000; i++) acc += gifEstimateBytes(640, 360, 100) + (bitrateForTargetSize(8, 60) ?? 0)
    return acc
  }),
]

const report = {
  schema: 'quality/baseline-node/v1',
  date: new Date().toISOString(),
  env: {
    node: process.version,
    platform: `${process.platform}-${process.arch}`,
    cpuModel: typeof process.env.BENCH_CPU === 'string' ? process.env.BENCH_CPU : '未记录（可经 BENCH_CPU 注入）',
  },
  disclaimer: '基线不设硬门禁（plan/05 决策 5）；数值仅供跨版本对比，机器差异以本行 env 为准',
  results,
}
const out = join(outDir, 'baseline-node.json')
writeFileSync(out, JSON.stringify(report, null, 2) + '\n')
console.log(`基线写入 ${out}`)
for (const r of results) console.log(`  ${r.name}: ${r.meanMs}ms/轮（${r.opsPerSec} ops/s）`)

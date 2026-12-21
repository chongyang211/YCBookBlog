<script setup lang="ts">
// 图片工坊 · 图片对比（DEV-20）：文件槽前两张图滑块对比 + 逐像素差异统计与差异高亮图
import { nextTick, onBeforeUnmount, ref, shallowRef, watch } from 'vue'
import { Button, ErrorPanel, Slider, useToast } from 'box-ui'
import { useMediaContext } from '../../../media/components/context-key'
import { derivedName } from '../../../media/core/download'
import { formatMediaError } from '../../../media/core/errors'
import { fmtBytes } from '../../../media/core/format'
import { checkDiffTolerance, diffStats, diffTargetSize, renderDiff, type DiffStats } from '../engine/diff'
import { canvasToBlob, loadToCanvas } from './common'

const toast = useToast()
const media = useMediaContext()
const err = ref('')
const busy = ref(false)
const tolerance = ref(0)
const position = ref(50)
const stats = shallowRef<DiffStats | null>(null)
const resized = ref(false)
const urls: string[] = []
const urlA = ref('')
const urlB = ref('')
const diffCanvas = shallowRef<HTMLCanvasElement | null>(null)
onBeforeUnmount(() => urls.forEach((u) => URL.revokeObjectURL(u)))

const pair = (): [File, File] | null => {
  const list = media.files.value.map((f) => f.file)
  return list.length >= 2 ? [list[0], list[1]] : null
}

function track(url: string): string {
  urls.push(url)
  return url
}

async function run(): Promise<void> {
  const p = pair()
  if (!p || busy.value) return
  const invalid = checkDiffTolerance(tolerance.value)
  if (invalid) {
    err.value = invalid
    return
  }
  err.value = ''
  busy.value = true
  try {
    const [a, b] = p
    const ca = await loadToCanvas(a)
    const cb0 = await loadToCanvas(b)
    const target = diffTargetSize(ca.canvas.width, ca.canvas.height, cb0.canvas.width, cb0.canvas.height)
    resized.value = target.resized
    let cb = cb0.canvas
    if (target.resized) {
      cb = document.createElement('canvas')
      cb.width = target.width
      cb.height = target.height
      const ctx = cb.getContext('2d')!
      ctx.imageSmoothingQuality = 'high'
      ctx.drawImage(cb0.canvas, 0, 0, target.width, target.height)
    }
    const da = ca.canvas.getContext('2d')!.getImageData(0, 0, target.width, target.height).data
    const db = cb.getContext('2d')!.getImageData(0, 0, target.width, target.height).data
    const s = diffStats(da, db, tolerance.value)
    stats.value = s
    const blob = await canvasToBlob(await renderDiffCanvas(da, db, tolerance.value, target.width, target.height), 'image/png')
    urlA.value = track(URL.createObjectURL(a))
    urlB.value = track(URL.createObjectURL(b))
    media.emitResults([{ name: derivedName(a.name, 'diff', 'png'), blob, note: `差异 ${s.different} 像素（${(s.ratio * 100).toFixed(2)}%）`, toolId: 'media.image.diff' }], true)
    toast.push('对比完成，差异高亮图在下方结果区', 'success')
  } catch (e: unknown) {
    err.value = formatMediaError(e)
  } finally {
    busy.value = false
  }
}

async function renderDiffCanvas(da: Uint8ClampedArray, db: Uint8ClampedArray, tol: number, w: number, h: number): Promise<HTMLCanvasElement> {
  const out = document.createElement('canvas')
  out.width = w
  out.height = h
  out.getContext('2d')!.putImageData(new ImageData(renderDiff(da, db, tol), w, h), 0, 0)
  await nextTick()
  const dom = diffCanvas.value
  if (dom) {
    dom.width = w
    dom.height = h
    dom.getContext('2d')!.drawImage(out, 0, 0)
  }
  return out
}

watch(
  () => media.files.value.length,
  () => {
    err.value = ''
    stats.value = null
    urlA.value = ''
    urlB.value = ''
  },
)
</script>

<template>
  <div class="df">
    <ErrorPanel v-if="err" tone="danger" title="对比失败" :detail="err" />
    <div class="grid">
      <section class="left">
        <div v-if="urlA && urlB" class="compare" aria-label="滑块对比：左为第一张，右为第二张">
          <img :src="urlB" alt="第二张图" class="layer" />
          <img :src="urlA" alt="第一张图" class="layer top" :style="{ clipPath: `inset(0 ${100 - position}% 0 0)` }" />
          <input v-model.number="position" type="range" min="0" max="100" class="range" aria-label="对比位置" />
        </div>
        <p v-else class="muted">在文件槽放入两张图片：第 1 张为基准，第 2 张与它比较。</p>
        <template v-if="stats">
          <p class="muted">
            差异 <strong>{{ stats.different }}</strong> / {{ stats.total }} 像素（{{ (stats.ratio * 100).toFixed(2) }}%）<template v-if="resized">；第二张已缩放到第一张的尺寸</template>
          </p>
          <canvas ref="diffCanvas" class="diff" aria-label="差异高亮图"></canvas>
          <p class="muted">红色 = 不同的像素，灰色 = 相同的像素。</p>
        </template>
      </section>
      <aside class="params">
        <Slider v-model="tolerance" :min="0" :max="255" label="容差（通道差值不超过则视为相同）" />
        <div class="ops">
          <Button variant="primary" :loading="busy" :disabled="!pair()" @click="run">开始对比</Button>
        </div>
        <p class="muted">差异高亮图以 PNG 进结果区；文件大小 {{ media.files.value[0] ? fmtBytes(media.files.value[0].file.size) : '—' }}。</p>
      </aside>
    </div>
  </div>
</template>

<style scoped>
.df { display: flex; flex-direction: column; gap: var(--space-3); }
.grid { display: grid; grid-template-columns: 1fr 300px; gap: var(--space-3); align-items: start; }
@media (max-width: 960px) { .grid { grid-template-columns: 1fr; } }
.left { display: flex; flex-direction: column; gap: var(--space-2); align-items: flex-start; min-width: 0; }
.compare { position: relative; display: inline-block; max-width: 100%; line-height: 0; }
.layer { max-width: 100%; max-height: 460px; display: block; }
.layer.top { position: absolute; inset: 0; width: 100%; height: 100%; object-fit: contain; }
.range { position: absolute; left: 8px; right: 8px; bottom: 8px; width: calc(100% - 16px); }
.diff { max-width: 100%; max-height: 360px; border-radius: 8px; background: var(--surface-2); }
.params { display: flex; flex-direction: column; gap: var(--space-2); }
.ops { display: flex; gap: var(--space-2); flex-wrap: wrap; }
.muted { color: var(--text-muted); font-size: 12px; margin: 0; }
</style>

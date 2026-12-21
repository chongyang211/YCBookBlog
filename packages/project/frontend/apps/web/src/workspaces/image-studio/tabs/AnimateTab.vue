<script setup lang="ts">
// 图片工坊 · 序列帧合成 GIF（DEV-20）：文件槽内多张图片按文件名自然排序 → GIF（复用 gifenc）
import { computed, ref, watch } from 'vue'
import { Button, ErrorPanel, Input, Slider, Switch, useToast } from 'box-ui'
import { GIFEncoder, applyPalette, quantize } from 'gifenc'
import { useMediaContext } from '../../../media/components/context-key'
import { derivedName } from '../../../media/core/download'
import { formatMediaError } from '../../../media/core/errors'
import { ANIMATE_LIMITS, checkAnimateParams, gifDelayMs, naturalSort } from '../engine/frames'
import { loadToCanvas } from './common'

const toast = useToast()
const media = useMediaContext()
const err = ref('')
const busy = ref(false)
const progress = ref('')

const fps = ref(5)
const widthStr = ref('480')
const loop = ref(true)

const names = computed(() => naturalSort(media.files.value.map((f) => f.file.name)))
const canRun = computed(() => media.files.value.length >= 2 && !busy.value)

async function run(): Promise<void> {
  const byName = new Map(media.files.value.map((f) => [f.file.name, f.file]))
  const files = naturalSort([...byName.keys()])
    .map((n) => byName.get(n))
    .filter((f): f is File => Boolean(f))
  const width = Number(widthStr.value) || 0
  const invalid = checkAnimateParams(files.length, fps.value, width)
  if (invalid) {
    err.value = invalid
    return
  }
  err.value = ''
  busy.value = true
  try {
    // 以第一张图的宽高比为准，全部帧缩放到同一尺寸
    const first = await loadToCanvas(files[0])
    const targetW = Math.min(width, ANIMATE_LIMITS.widthMax)
    const scale = targetW / first.canvas.width
    const w = Math.max(1, Math.round(first.canvas.width * scale))
    const h = Math.max(1, Math.round(first.canvas.height * scale))
    const enc = GIFEncoder()
    const delay = gifDelayMs(fps.value)
    let palette: number[][] | null = null
    for (let i = 0; i < files.length; i++) {
      progress.value = `编码第 ${i + 1}/${files.length} 帧…`
      const { canvas } = await loadToCanvas(files[i])
      const frame = document.createElement('canvas')
      frame.width = w
      frame.height = h
      const ctx = frame.getContext('2d')!
      ctx.imageSmoothingQuality = 'high'
      ctx.drawImage(canvas, 0, 0, w, h)
      const { data } = ctx.getImageData(0, 0, w, h)
      if (!palette) palette = quantize(data, 256, { format: 'rgb565' })
      const index = applyPalette(data, palette, 'rgb565')
      enc.writeFrame(index, w, h, {
        palette: i === 0 ? palette : undefined,
        delay,
        repeat: i === 0 ? (loop.value ? 0 : -1) : undefined,
      })
    }
    enc.finish()
    const blob = new Blob([enc.bytes() as unknown as BlobPart], { type: 'image/gif' })
    const outName = derivedName(files[0].name, 'animate', 'gif')
    media.emitResults([{ name: outName, blob, note: `${files.length} 帧 · ${w}×${h} · ${fps.value}fps`, toolId: 'media.image.animate' }], true)
    toast.push(`已合成 ${outName}（${files.length} 帧），结果在下方结果区`, 'success')
  } catch (e: unknown) {
    err.value = formatMediaError(e)
  } finally {
    busy.value = false
    progress.value = ''
  }
}

watch(
  names,
  () => {
    err.value = ''
  },
)
</script>

<template>
  <div class="an">
    <ErrorPanel v-if="err" tone="danger" title="合成失败" :detail="err" />
    <div class="params">
      <p class="muted">
        把文件槽里的多张图片合成 GIF，按文件名自然排序（name_2 在 name_10 之前）。上限：{{ ANIMATE_LIMITS.framesMax }} 张、宽度 ≤ {{ ANIMATE_LIMITS.widthMax }}px。
      </p>
      <p class="muted">文件槽现有 {{ media.files.value.length }} 张图片<span v-if="names.length">：{{ names.slice(0, 6).join('、') }}<template v-if="names.length > 6"> 等</template></span>。</p>
      <Slider v-model="fps" :min="ANIMATE_LIMITS.fpsMin" :max="ANIMATE_LIMITS.fpsMax" label="帧率 fps" />
      <Input v-model="widthStr" type="number" label="输出宽度（px，等比缩放）" />
      <Switch v-model="loop" label="循环播放" />
      <div class="ops">
        <Button variant="primary" :loading="busy" :disabled="!canRun" @click="run">合成 GIF</Button>
      </div>
      <p v-if="progress" class="muted">{{ progress }}</p>
    </div>
  </div>
</template>

<style scoped>
.an { display: flex; flex-direction: column; gap: var(--space-3); max-width: 640px; }
.params { display: flex; flex-direction: column; gap: var(--space-2); }
.ops { display: flex; gap: var(--space-2); flex-wrap: wrap; }
.muted { color: var(--text-muted); font-size: 12px; margin: 0; }
</style>

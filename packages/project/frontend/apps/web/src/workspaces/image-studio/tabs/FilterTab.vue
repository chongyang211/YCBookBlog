<script setup lang="ts">
// 图片工坊 P1 · 滤镜 tab（DEV-17）：九滤镜实时预览（低清代理）+ 原分辨率导出
import { nextTick, onBeforeUnmount, ref, shallowRef, watch } from 'vue'
import { Button, ErrorPanel, Slider, Switch, useToast } from 'box-ui'
import { applyFilterPixels, applySharpen, blurFilterCss, defaultFilters, isFilterNeutral, type FilterParams } from '../engine/filters'
import { canvasToBlob, loadToCanvas } from './common'
import { useMediaContext } from '../../../media/components/context-key'
import { derivedName } from '../../../media/core/download'
import { formatMediaError } from '../../../media/core/errors'

const toast = useToast()
const err = ref('')
const busy = ref(false)
const media = useMediaContext()
const file = media.current
const p = ref<FilterParams>(defaultFilters())
const compare = ref(false)

const hasImage = ref(false)
const domCanvas = ref<HTMLCanvasElement | null>(null)
// 低清代理基底（未加滤镜）
const baseImageData = shallowRef<ImageData | null>(null)
const blurSupported = ref(true)
const urls: string[] = []
onBeforeUnmount(() => urls.forEach((u) => URL.revokeObjectURL(u)))

async function loadPreview(): Promise<void> {
  if (!file.value) return
  try {
    const probe = document.createElement('canvas').getContext('2d')
    blurSupported.value = Boolean(probe && 'filter' in probe)
    const { canvas } = await loadToCanvas(file.value, 1024)
    baseImageData.value = canvas.getContext('2d')!.getImageData(0, 0, canvas.width, canvas.height)
    hasImage.value = true
    await nextTick()
    render()
  } catch (e: unknown) {
    err.value = formatMediaError(e)
  }
}

function render(): void {
  const dom = domCanvas.value
  const base = baseImageData.value
  if (!dom || !base) return
  if (dom.width !== base.width || dom.height !== base.height) {
    dom.width = base.width
    dom.height = base.height
  }
  const ctx = dom.getContext('2d')!
  if (compare.value || isFilterNeutral(p.value)) {
    ctx.putImageData(base, 0, 0)
    return
  }
  // 模糊走 ctx.filter 重绘基底，再叠加像素运算
  const css = blurFilterCss(p.value)
  if (css && blurSupported.value) {
    const tmp = document.createElement('canvas')
    tmp.width = base.width
    tmp.height = base.height
    tmp.getContext('2d')!.putImageData(base, 0, 0)
    ctx.clearRect(0, 0, dom.width, dom.height)
    ctx.filter = css
    ctx.drawImage(tmp, 0, 0)
    ctx.filter = 'none'
  } else {
    ctx.putImageData(base, 0, 0)
  }
  const data = ctx.getImageData(0, 0, dom.width, dom.height)
  applyFilterPixels(data.data, p.value)
  applySharpen(data.data, dom.width, dom.height, p.value.sharpen)
  ctx.putImageData(data, 0, 0)
}

watch(p, () => render(), { deep: true })
watch(compare, () => render())

function reset(): void {
  p.value = defaultFilters()
}

const canExport = (): boolean => Boolean(file.value) && !isFilterNeutral(p.value)

async function exportPng(): Promise<void> {
  if (!file.value || !canExport()) return
  err.value = ''
  busy.value = true
  try {
    const { canvas } = await loadToCanvas(file.value)
    const ctx = canvas.getContext('2d')!
    const css = blurFilterCss(p.value)
    if (css && blurSupported.value) {
      const blurred = document.createElement('canvas')
      blurred.width = canvas.width
      blurred.height = canvas.height
      const bctx = blurred.getContext('2d')!
      bctx.filter = css
      bctx.drawImage(canvas, 0, 0)
      ctx.drawImage(blurred, 0, 0)
    }
    const data = ctx.getImageData(0, 0, canvas.width, canvas.height)
    applyFilterPixels(data.data, p.value)
    applySharpen(data.data, canvas.width, canvas.height, p.value.sharpen)
    ctx.putImageData(data, 0, 0)
    const blob = await canvasToBlob(canvas, 'image/png')
    media.emitResults([{ name: derivedName(file.value.name, 'filter', 'png'), blob, note: `原分辨率 ${canvas.width}×${canvas.height}`, toolId: 'media.image.filter' }], true)
    toast.push('已导出，结果在下方结果区', 'success')
  } catch (e: unknown) {
    err.value = formatMediaError(e)
  } finally {
    busy.value = false
  }
}

/* ---- 统一文件槽：当前文件变化时重建预览 ---- */
watch(
  file,
  (f) => {
    err.value = ''
    hasImage.value = false
    baseImageData.value = null
    if (f) void loadPreview()
  },
  { immediate: true },
)
</script>

<template>
  <div class="ft">
    <ErrorPanel v-if="err" tone="danger" title="处理失败" :detail="err" />
    <div class="grid">
      <section class="left">
        <div v-if="hasImage" class="canvas-wrap">
          <canvas ref="domCanvas" class="preview" />
          <label class="inline"><Switch v-model="compare" /> 对比原图</label>
        </div>
        <p v-else class="muted">在上方文件槽选择图片后在此实时预览（低清代理 ≤1024px，导出按原分辨率重算）。</p>
      </section>
      <aside class="params">
        <p class="title">参数</p>
        <Slider v-model="p.brightness" :min="-100" :max="100" label="亮度" />
        <Slider v-model="p.contrast" :min="-100" :max="100" label="对比度" />
        <Slider v-model="p.saturation" :min="-100" :max="100" label="饱和度" />
        <Slider v-model="p.hue" :min="-180" :max="180" label="色相 °" />
        <Slider v-model="p.temperature" :min="-100" :max="100" label="色温（冷 ← → 暖）" />
        <Slider v-model="p.grayscale" :min="0" :max="100" label="灰度" />
        <Slider v-model="p.sepia" :min="0" :max="100" label="褐色 Sepia" />
        <Slider v-model="p.invert" :min="0" :max="100" label="反相" />
        <Slider v-model="p.blur" :min="0" :max="20" :step="0.5" label="模糊 px" />
        <Slider v-model="p.sharpen" :min="0" :max="100" label="锐化" />
        <div class="ops">
          <Button variant="secondary" @click="reset">重置</Button>
          <Button variant="primary" :loading="busy" :disabled="!canExport()" @click="exportPng">
            导出 PNG
          </Button>
        </div>
        <p class="muted">滤镜组合按固定顺序单次像素遍历；模糊走 GPU（ctx.filter）。预览与导出同一管线。</p>
      </aside>
    </div>
  </div>
</template>

<style scoped>
.ft { display: flex; flex-direction: column; gap: var(--space-3); }
.grid { display: grid; grid-template-columns: 1fr 300px; gap: var(--space-3); align-items: start; }
@media (max-width: 960px) { .grid { grid-template-columns: 1fr; } }
.left { display: flex; flex-direction: column; gap: var(--space-2); align-items: flex-start; }
.drop { border: 1.5px dashed var(--border); border-radius: 8px; padding: var(--space-3); cursor: pointer; font-size: 13px; color: var(--text-muted); display: block; width: 100%; box-sizing: border-box; }
.drop:hover { border-color: var(--accent); color: var(--text); }
.canvas-wrap { display: flex; flex-direction: column; gap: var(--space-2); align-items: flex-start; }
.preview { max-width: 100%; max-height: 480px; border-radius: 8px; background: var(--surface-2); }
.params { display: flex; flex-direction: column; gap: var(--space-2); }
.title { font-weight: 600; font-size: 13px; margin: 0; }
.ops { display: flex; gap: var(--space-2); flex-wrap: wrap; }
.inline { display: flex; align-items: center; gap: var(--space-2); font-size: 13px; }
.muted { color: var(--text-muted); font-size: 12px; margin: 0; }
</style>

<script setup lang="ts">
// 图片工坊 P1 · 水印 tab（DEV-17）：文字/Logo 水印，九宫格/偏移/平铺，所见即所得
import { nextTick, onBeforeUnmount, ref, shallowRef, watch } from 'vue'
import { Button, ErrorPanel, Input, Select, Slider, useToast } from 'box-ui'
import { drawWatermark, measureTextSize, type WatermarkCommonParams, type WatermarkTextParams } from '../engine/watermark'
import { canvasToBlob, loadToCanvas } from './common'

const toast = useToast()
const err = ref('')
const busy = ref(false)
const file = shallowRef<File | null>(null)
const logoFile = shallowRef<File | null>(null)
const logoImg = shallowRef<HTMLImageElement | null>(null)
const mode = ref<'text' | 'logo'>('text')

const text = ref<WatermarkTextParams>({
  text: '© 示例水印',
  fontSize: 32,
  color: '#ffffff',
  strokeColor: '#000000',
  strokeWidth: 2,
  shadowColor: 'rgba(0,0,0,0.5)',
  shadowBlur: 4,
})

const common = ref<WatermarkCommonParams>({
  grid: 'bottom-right',
  offsetX: 0,
  offsetY: 0,
  opacity: 80,
  rotation: 0,
  margin: 16,
  tileSpacing: 0,
})

const hasImage = ref(false)
const domCanvas = ref<HTMLCanvasElement | null>(null)
// 基底（无水印）代理画布
const baseCanvas = shallowRef<HTMLCanvasElement | null>(null)
const wmSizeHint = ref('')
const urls: string[] = []
onBeforeUnmount(() => urls.forEach((u) => URL.revokeObjectURL(u)))

function onPick(e: Event): void {
  const input = e.target as HTMLInputElement
  const f = input.files?.[0]
  input.value = ''
  if (!f) return
  err.value = ''
  file.value = f
  void loadPreview()
}

function onLogoPick(e: Event): void {
  const input = e.target as HTMLInputElement
  const f = input.files?.[0]
  input.value = ''
  if (!f) return
  if (f.type !== 'image/png' && f.type !== 'image/webp') {
    err.value = 'Logo 建议使用带透明的 PNG / WebP'
  }
  logoFile.value = f
  const url = URL.createObjectURL(f)
  urls.push(url)
  const img = new Image()
  img.onload = () => {
    logoImg.value = img
    updateHint()
    draw()
  }
  img.onerror = () => {
    err.value = 'Logo 图片解码失败'
  }
  img.src = url
}

async function loadPreview(): Promise<void> {
  if (!file.value) return
  try {
    const { canvas } = await loadToCanvas(file.value, 1200)
    baseCanvas.value = canvas
    hasImage.value = true
    await nextTick()
    updateHint()
    draw()
  } catch (e: unknown) {
    err.value = e instanceof Error ? e.message : String(e)
  }
}

function draw(): void {
  const dom = domCanvas.value
  const base = baseCanvas.value
  if (!dom || !base) return
  if (dom.width !== base.width || dom.height !== base.height) {
    dom.width = base.width
    dom.height = base.height
  }
  const ctx = dom.getContext('2d')!
  ctx.clearRect(0, 0, dom.width, dom.height)
  ctx.drawImage(base, 0, 0)
  drawWatermark(dom, mode.value === 'text' ? text.value : null, mode.value === 'logo' ? logoImg.value : null, common.value)
}

function updateHint(): void {
  const ctx = domCanvas.value?.getContext('2d') ?? null
  if (mode.value === 'text') {
    const s = measureTextSize(ctx, text.value)
    wmSizeHint.value = `文字水印约 ${s.width}×${s.height}px`
  } else if (logoImg.value) {
    wmSizeHint.value = `Logo ${logoImg.value.naturalWidth}×${logoImg.value.naturalHeight}px`
  } else {
    wmSizeHint.value = ''
  }
}

watch([common, text, mode], () => {
  updateHint()
  draw()
}, { deep: true })

async function exportPng(): Promise<void> {
  if (!file.value) return
  err.value = ''
  busy.value = true
  try {
    const { canvas } = await loadToCanvas(file.value)
    drawWatermark(canvas, mode.value === 'text' ? text.value : null, mode.value === 'logo' ? logoImg.value : null, common.value)
    const blob = await canvasToBlob(canvas, 'image/png')
    const url = URL.createObjectURL(blob)
    urls.push(url)
    const a = document.createElement('a')
    a.href = url
    const dot = file.value.name.lastIndexOf('.')
    a.download = `${dot > 0 ? file.value.name.slice(0, dot) : file.value.name}-watermark.png`
    a.click()
    toast.push('已导出（原分辨率）', 'success')
  } catch (e: unknown) {
    err.value = e instanceof Error ? e.message : String(e)
  } finally {
    busy.value = false
  }
}
</script>

<template>
  <div class="wt">
    <ErrorPanel v-if="err" tone="danger" title="处理失败" :detail="err" />
    <div class="grid">
      <section class="left">
        <label class="drop">
          <input type="file" accept="image/*" hidden @change="onPick" />
          {{ file ? file.name : '选择一张图片（水印为单图交互）' }}
        </label>
        <canvas v-if="hasImage" ref="domCanvas" class="preview" />
        <p v-else class="muted">选择图片后实时预览水印位置与效果。</p>
      </section>
      <aside class="params">
        <Select
          v-model="mode"
          label="水印类型"
          :options="[
            { value: 'text', label: '文字水印' },
            { value: 'logo', label: '图片 Logo（本地 PNG 透明支持）' },
          ]"
        />
        <template v-if="mode === 'text'">
          <Input v-model="text.text" type="text" label="水印文字" />
          <Slider v-model="text.fontSize" :min="8" :max="200" label="字号 px" />
          <div class="row">
            <label class="color"><input v-model="text.color" type="color" /> 文字颜色</label>
            <label class="color"><input v-model="text.strokeColor" type="color" /> 描边颜色</label>
          </div>
          <Slider v-model="text.strokeWidth" :min="0" :max="12" label="描边宽度" />
          <Slider v-model="text.shadowBlur" :min="0" :max="24" label="阴影模糊" />
          <p class="muted">字体随系统（sans-serif），跨端渲染略有差异。</p>
        </template>
        <template v-else>
          <label class="drop small">
            <input type="file" accept="image/png,image/webp" hidden @change="onLogoPick" />
            {{ logoFile ? logoFile.name : '选择 Logo 图片（PNG / WebP）' }}
          </label>
        </template>
        <p v-if="wmSizeHint" class="muted">{{ wmSizeHint }}</p>
        <Select
          v-model="common.grid"
          label="位置（九宫格）"
          :options="[
            { value: 'top-left', label: '上左' },
            { value: 'top-center', label: '上中' },
            { value: 'top-right', label: '上右' },
            { value: 'middle-left', label: '中左' },
            { value: 'center', label: '居中' },
            { value: 'middle-right', label: '中右' },
            { value: 'bottom-left', label: '下左' },
            { value: 'bottom-center', label: '下中' },
            { value: 'bottom-right', label: '下右' },
          ]"
        />
        <Slider v-model="common.offsetX" :min="-500" :max="500" label="水平偏移 px" />
        <Slider v-model="common.offsetY" :min="-500" :max="500" label="垂直偏移 px" />
        <Slider v-model="common.opacity" :min="0" :max="100" label="不透明度 %" />
        <Slider v-model="common.rotation" :min="-180" :max="180" label="旋转 °" />
        <Slider v-model="common.margin" :min="0" :max="200" label="边距 px" />
        <Slider v-model="common.tileSpacing" :min="0" :max="600" label="平铺间距（0=不平铺）" />
        <div class="ops">
          <Button variant="primary" :loading="busy" :disabled="!file" @click="exportPng">导出 PNG（原分辨率）</Button>
        </div>
      </aside>
    </div>
  </div>
</template>

<style scoped>
.wt { display: flex; flex-direction: column; gap: var(--space-3); }
.grid { display: grid; grid-template-columns: 1fr 320px; gap: var(--space-3); align-items: start; }
@media (max-width: 960px) { .grid { grid-template-columns: 1fr; } }
.left { display: flex; flex-direction: column; gap: var(--space-2); align-items: flex-start; }
.drop { border: 1.5px dashed var(--border); border-radius: 8px; padding: var(--space-3); cursor: pointer; font-size: 13px; color: var(--text-muted); display: block; width: 100%; box-sizing: border-box; }
.drop:hover { border-color: var(--accent); color: var(--text); }
.drop.small { padding: var(--space-2); }
.preview { max-width: 100%; max-height: 480px; border-radius: 8px; background: var(--surface-2); }
.params { display: flex; flex-direction: column; gap: var(--space-2); }
.row { display: grid; grid-template-columns: 1fr 1fr; gap: var(--space-2); }
.color { display: flex; align-items: center; gap: var(--space-1); font-size: 12px; }
.color input { width: 32px; height: 24px; padding: 0; border: 1px solid var(--border); background: transparent; }
.ops { display: flex; gap: var(--space-2); flex-wrap: wrap; }
.muted { color: var(--text-muted); font-size: 12px; margin: 0; }
</style>

<script setup lang="ts">
// 图片工坊 P1 · 主色提取 tab（DEV-17）：直方图量化 top-K + 点图取色（放大镜）
import { nextTick, onBeforeUnmount, ref, shallowRef } from 'vue'
import { Button, ErrorPanel, Slider, useToast } from 'box-ui'
import { extractPalette, PALETTE_MAX_K, PALETTE_MIN_K, pickColorAt, type PaletteColor } from '../engine/palette'
import { loadToCanvas } from './common'

const toast = useToast()
const err = ref('')
const busy = ref(false)
const file = shallowRef<File | null>(null)
const k = ref(6)

const hasImage = ref(false)
const domCanvas = ref<HTMLCanvasElement | null>(null)
const magCanvas = shallowRef<HTMLCanvasElement | null>(null)
const baseCanvas = shallowRef<HTMLCanvasElement | null>(null)
const baseData = shallowRef<ImageData | null>(null)
const colors = ref<PaletteColor[]>([])
const picked = ref('')
const urls: string[] = []
onBeforeUnmount(() => {
  urls.forEach((u) => URL.revokeObjectURL(u))
})

function onPick(e: Event): void {
  const input = e.target as HTMLInputElement
  const f = input.files?.[0]
  input.value = ''
  if (!f) return
  err.value = ''
  file.value = f
  colors.value = []
  picked.value = ''
  void load()
}

async function load(): Promise<void> {
  if (!file.value) return
  try {
    const { canvas } = await loadToCanvas(file.value, 1024)
    baseCanvas.value = canvas
    baseData.value = canvas.getContext('2d')!.getImageData(0, 0, canvas.width, canvas.height)
    hasImage.value = true
    await nextTick()
    const dom = domCanvas.value
    if (dom) {
      dom.width = canvas.width
      dom.height = canvas.height
      dom.getContext('2d')!.drawImage(canvas, 0, 0)
    }
  } catch (e: unknown) {
    err.value = e instanceof Error ? e.message : String(e)
  }
}

async function extract(): Promise<void> {
  if (!baseData.value) return
  err.value = ''
  busy.value = true
  try {
    colors.value = extractPalette(baseData.value.data, k.value)
    if (!colors.value.length) toast.push('图片全透明，没有可提取的主色', 'danger')
  } catch (e: unknown) {
    err.value = e instanceof Error ? e.message : String(e)
  } finally {
    busy.value = false
  }
}

async function copyHex(hex: string): Promise<void> {
  try {
    await navigator.clipboard.writeText(hex)
    toast.push(`已复制 ${hex}`, 'success')
  } catch {
    toast.push('复制失败，请手动记录', 'danger')
  }
}

function toHslCss(c: PaletteColor): string {
  return `hsl(${c.hsl.h}, ${c.hsl.s}%, ${c.hsl.l}%)`
}

/* ---- 点取色 + 放大镜 ---- */
function onMove(ev: MouseEvent): void {
  const dom = domCanvas.value
  const data = baseData.value
  if (!dom || !data) return
  const rect = dom.getBoundingClientRect()
  const x = ((ev.clientX - rect.left) / rect.width) * dom.width
  const y = ((ev.clientY - rect.top) / rect.height) * dom.height
  const px = pickColorAt(data.data, data.width, data.height, x, y)
  if (!px) {
    picked.value = ''
    return
  }
  const hex = `#${[px.r, px.g, px.b].map((v) => v.toString(16).padStart(2, '0')).join('')}`
  picked.value = `${hex} ｜ rgba(${px.r}, ${px.g}, ${px.b}, ${(px.a / 255).toFixed(2)})`
  // 放大镜：光标周围 15×15 像素放大 10 倍
  const mag = magCanvas.value
  if (!mag) return
  const mctx = mag.getContext('2d')!
  const R = 7
  const scale = 10
  mag.width = (R * 2 + 1) * scale
  mag.height = mag.width
  mctx.imageSmoothingEnabled = false
  mctx.fillStyle = '#222'
  mctx.fillRect(0, 0, mag.width, mag.height)
  for (let dy = -R; dy <= R; dy++) {
    for (let dx = -R; dx <= R; dx++) {
      const sx = Math.round(x) + dx
      const sy = Math.round(y) + dy
      if (sx < 0 || sy < 0 || sx >= data.width || sy >= data.height) continue
      const i = (sy * data.width + sx) * 4
      mctx.fillStyle = `rgba(${data.data[i]},${data.data[i + 1]},${data.data[i + 2]},${data.data[i + 3] / 255})`
      mctx.fillRect((dx + R) * scale, (dy + R) * scale, scale, scale)
    }
  }
}
</script>

<template>
  <div class="pl">
    <ErrorPanel v-if="err" tone="danger" title="提取失败" :detail="err" />
    <div class="grid">
      <section class="left">
        <label class="drop">
          <input type="file" accept="image/*" hidden @change="onPick" />
          {{ file ? file.name : '选择一张图片' }}
        </label>
        <canvas v-if="hasImage" ref="domCanvas" class="preview" @mousemove="onMove" />
        <p v-else class="muted">选择图片后：提取主色，或把光标移到图上用放大镜取色。</p>
      </section>
      <aside class="params">
        <Slider v-model="k" :min="PALETTE_MIN_K" :max="PALETTE_MAX_K" :step="1" label="主色数量 K" />
        <Button variant="primary" :loading="busy" :disabled="!file" @click="extract">提取主色</Button>
        <ul v-if="colors.length" class="swatches">
          <li v-for="c in colors" :key="c.hex" class="swatch" role="button" tabindex="0" @click="copyHex(c.hex)" @keydown.enter="copyHex(c.hex)">
            <span class="chip" :style="{ background: c.hex }" />
            <span class="mono">{{ c.hex }}</span>
            <span class="muted">{{ c.ratio }}%</span>
            <span class="muted mono">{{ toHslCss(c) }}</span>
          </li>
        </ul>
        <p v-if="colors.length" class="muted">点击色块复制 HEX（RGB/HSL 口径与 calc.color 一致）。</p>
        <div v-if="hasImage" class="picker">
          <canvas ref="magCanvas" class="mag" />
          <p class="mono pick">{{ picked || '把光标移到左侧图上取色' }}</p>
        </div>
      </aside>
    </div>
  </div>
</template>

<style scoped>
.pl { display: flex; flex-direction: column; gap: var(--space-3); }
.grid { display: grid; grid-template-columns: 1fr 340px; gap: var(--space-3); align-items: start; }
@media (max-width: 960px) { .grid { grid-template-columns: 1fr; } }
.left { display: flex; flex-direction: column; gap: var(--space-2); }
.drop { border: 1.5px dashed var(--border); border-radius: 8px; padding: var(--space-3); cursor: pointer; font-size: 13px; color: var(--text-muted); display: block; box-sizing: border-box; }
.drop:hover { border-color: var(--accent); color: var(--text); }
.preview { max-width: 100%; max-height: 480px; border-radius: 8px; background: var(--surface-2); cursor: crosshair; }
.params { display: flex; flex-direction: column; gap: var(--space-2); }
.swatches { list-style: none; margin: 0; padding: 0; display: flex; flex-direction: column; gap: 6px; }
.swatch { display: flex; align-items: center; gap: var(--space-2); font-size: 12px; cursor: pointer; padding: 2px 4px; border-radius: 6px; }
.swatch:hover { background: var(--surface-2); }
.chip { width: 24px; height: 24px; border-radius: 6px; border: 1px solid var(--border); flex: none; }
.mono { font-family: var(--font-mono); font-size: 11px; }
.picker { display: flex; flex-direction: column; gap: var(--space-2); border-top: 1px solid var(--border); padding-top: var(--space-2); }
.mag { border-radius: 8px; border: 1px solid var(--border); max-width: 100%; image-rendering: pixelated; }
.pick { font-size: 12px; margin: 0; min-height: 18px; }
.muted { color: var(--text-muted); font-size: 12px; margin: 0; }
</style>

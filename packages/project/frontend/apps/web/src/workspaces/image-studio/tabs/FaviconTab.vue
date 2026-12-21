<script setup lang="ts">
// 图片工坊 P1 · 图标生成 tab（DEV-17）：多尺寸 PNG + favicon.ico（PNG-in-ICO 自写封装）
import { computed, onBeforeUnmount, ref, shallowRef, watch } from 'vue'
import { Button, ErrorPanel, Slider, StatusBadge, Switch, useToast } from 'box-ui'
import { buildIco, FAVICON_ICO_SIZES, FAVICON_PNG_SIZES, icoName, pngName, type FaviconStyle } from '../engine/favicon'
import { canvasToBlob, loadToCanvas } from './common'
import { useMediaContext } from '../../../media/components/context-key'
import { formatMediaError } from '../../../media/core/errors'

const toast = useToast()
const err = ref('')
const busy = ref(false)
const media = useMediaContext()
const file = media.current
const fileName = computed(() => file.value?.name ?? 'favicon')
const style = ref<FaviconStyle>({ roundRatio: 0, opaque: false })

interface OutItem {
  name: string
  bytes: Uint8Array
  mime: string
  size: number
}

const outputs = shallowRef<OutItem[]>([])
const preview16 = ref('')
const urls: string[] = []
onBeforeUnmount(() => {
  urls.forEach((u) => URL.revokeObjectURL(u))
  preview16.value = ''
})

/** 单尺寸绘制：缩放 + 可选圆角/白底 */
function drawSize(src: HTMLCanvasElement, size: number): HTMLCanvasElement {
  const canvas = document.createElement('canvas')
  canvas.width = size
  canvas.height = size
  const ctx = canvas.getContext('2d')!
  if (style.value.opaque) {
    ctx.fillStyle = '#ffffff'
    ctx.fillRect(0, 0, size, size)
  }
  if (style.value.roundRatio > 0) {
    const r = size * Math.min(0.5, style.value.roundRatio)
    ctx.beginPath()
    ctx.moveTo(r, 0)
    ctx.arcTo(size, 0, size, size, r)
    ctx.arcTo(size, size, 0, size, r)
    ctx.arcTo(0, size, 0, 0, r)
    ctx.arcTo(0, 0, size, 0, r)
    ctx.closePath()
    ctx.clip()
  }
  ctx.imageSmoothingQuality = 'high'
  ctx.drawImage(src, 0, 0, size, size)
  return canvas
}

async function generate(): Promise<void> {
  if (!file.value) return
  err.value = ''
  busy.value = true
  outputs.value = []
  try {
    const { canvas: src } = await loadToCanvas(file.value)
    const pngs = new Map<number, Uint8Array>()
    const items: OutItem[] = []
    for (const size of FAVICON_PNG_SIZES) {
      const blob = await canvasToBlob(drawSize(src, size), 'image/png')
      const bytes = new Uint8Array(await blob.arrayBuffer())
      pngs.set(size, bytes)
      items.push({ name: pngName(fileName.value, size), bytes, mime: 'image/png', size })
    }
    // ICO：四档 PNG-in-ICO
    const icoBytes = buildIco(FAVICON_ICO_SIZES.map((s) => ({ size: s, png: pngs.get(s)! })))
    items.push({ name: icoName(fileName.value), bytes: icoBytes, mime: 'image/x-icon', size: 0 })
    outputs.value = items
    media.emitResults(
      items.map((o) => ({ name: o.name, blob: new Blob([o.bytes as BlobPart], { type: o.mime }), note: o.size ? `${o.size}px` : 'ICO 含 16/32/48/64 四档', toolId: 'media.image.favicon' })),
      true,
    )
    // 16px 预览
    const prevBlob = new Blob([pngs.get(16) as BlobPart], { type: 'image/png' })
    const url = URL.createObjectURL(prevBlob)
    urls.push(url)
    preview16.value = url
    toast.push(`已生成 ${items.length} 个产物`, 'success')
  } catch (e: unknown) {
    err.value = formatMediaError(e)
  } finally {
    busy.value = false
  }
}

/* ---- 统一文件槽：当前文件变化时清空产物 ---- */
watch(file, () => (outputs.value = []), { immediate: true })
</script>

<template>
  <div class="fv">
    <ErrorPanel v-if="err" tone="danger" title="生成失败" :detail="err" />
    <div class="row-wrap">
      <div class="opts">
        <Slider v-model="style.roundRatio" :min="0" :max="0.5" :step="0.05" label="圆角比例（0=直角）" />
        <label class="inline"><Switch v-model="style.opaque" /> 白底衬底（关闭=保留透明）</label>
        <Button variant="primary" :loading="busy" :disabled="!file" @click="generate">生成</Button>
      </div>
    </div>

    <div v-if="outputs.length" class="results">
      <div class="head-row">
        <img v-if="preview16" :src="preview16" alt="16px 预览" class="p16" />
        <StatusBadge tone="success">ICO 含 16/32/48/64 四档（PNG-in-ICO）</StatusBadge>
      </div>
      <ul class="list">
        <li v-for="o in outputs" :key="o.name" class="item">
          <span class="name">{{ o.name }}</span>
          <span class="muted">{{ o.size ? `${o.size}px` : 'ICO' }} ｜ {{ o.bytes.length }} B</span>
        </li>
      </ul>
      <p class="muted">ICO 可直接作为站点 favicon；手测方式：下载后放到站点根目录并在页面加 &lt;link rel="icon" href="favicon.ico"&gt;。</p>
    </div>
  </div>
</template>

<style scoped>
.fv { display: flex; flex-direction: column; gap: var(--space-3); }
.row-wrap { display: flex; gap: var(--space-3); flex-wrap: wrap; align-items: flex-start; }
.drop { border: 1.5px dashed var(--border); border-radius: 8px; padding: var(--space-3); cursor: pointer; font-size: 13px; color: var(--text-muted); display: block; flex: 1; min-width: 240px; box-sizing: border-box; }
.drop:hover { border-color: var(--accent); color: var(--text); }
.opts { display: flex; flex-direction: column; gap: var(--space-2); min-width: 260px; }
.inline { display: flex; align-items: center; gap: var(--space-2); font-size: 13px; }
.results { display: flex; flex-direction: column; gap: var(--space-2); }
.head-row { display: flex; align-items: center; gap: var(--space-2); flex-wrap: wrap; }
.p16 { width: 16px; height: 16px; image-rendering: pixelated; }
.list { list-style: none; margin: 0; padding: 0; display: flex; flex-direction: column; gap: var(--space-1); max-height: 320px; overflow: auto; }
.item { display: flex; align-items: center; gap: var(--space-2); font-size: 12px; border-bottom: 1px dashed var(--border); padding: 2px 0; }
.name { flex: 1; overflow: hidden; text-overflow: ellipsis; white-space: nowrap; }
.muted { color: var(--text-muted); font-size: 12px; margin: 0; }
</style>

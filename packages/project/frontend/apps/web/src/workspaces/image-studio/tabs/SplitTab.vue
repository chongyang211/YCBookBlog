<script setup lang="ts">
// 图片工坊 · 九宫格切图 tab：N×M 等分 + 自定义边距 + 间隙/白边/圆角装饰 + 编号预览
// 装饰语义（FR-2/3/4）：gap=块间留白（每块外扩 ⌈gap/2⌉ 补白，拼回网格时块间正好 gap）；
// border=内容四周描边；borderRadius=整块外沿圆角；默认零参走原始直切路径（像素级回归）
import { computed, onBeforeUnmount, ref, shallowRef, watch } from 'vue'
import { Button, ErrorPanel, Input, useToast } from 'box-ui'
import {
  checkSplitCap,
  isSplitDecorateNeutral,
  splitGrid,
  splitTileGeometry,
  type SplitCell,
  type SplitDecorateOptions,
} from '../engine/split'
import { roundedClip } from '../engine/collage'
import { canvasToBlob, loadToCanvas } from './common'
import { useMediaContext } from '../../../media/components/context-key'
import { formatMediaError } from '../../../media/core/errors'

const toast = useToast()
const err = ref('')
const busy = ref(false)
const media = useMediaContext()
const file = media.current
const colsStr = ref('3')
const rowsStr = ref('3')
const insetStr = ref('0')
const gapStr = ref('0')
const borderStr = ref('0')
const borderColor = ref('#ffffff')
const radiusStr = ref('0')
const bgColor = ref('#ffffff')

const decoOpts = computed<SplitDecorateOptions>(() => ({
  gap: Math.max(0, Number(gapStr.value) || 0),
  border: Math.max(0, Number(borderStr.value) || 0),
  borderColor: borderColor.value,
  borderRadius: Math.max(0, Number(radiusStr.value) || 0),
  background: bgColor.value,
}))
const decoNeutral = computed(() => isSplitDecorateNeutral(decoOpts.value))

const cells = shallowRef<Array<SplitCell & { blob: Blob; url: string }> | null>(null)
const gridCanvas = shallowRef<HTMLCanvasElement | null>(null)
const baseCanvas = shallowRef<HTMLCanvasElement | null>(null)
const urls: string[] = []
onBeforeUnmount(() => {
  urls.forEach((u) => URL.revokeObjectURL(u))
  cells.value = null
})

async function loadBase(): Promise<void> {
  if (!file.value) return
  try {
    const { canvas } = await loadToCanvas(file.value)
    baseCanvas.value = canvas
    drawGrid()
  } catch (e: unknown) {
    err.value = formatMediaError(e)
  }
}

function currentGrid(): Array<SplitCell> | null {
  const base = baseCanvas.value
  if (!base) return null
  const cols = Math.max(1, Number(colsStr.value) || 1)
  const rows = Math.max(1, Number(rowsStr.value) || 1)
  if (cols * rows > 100) return null
  try {
    return splitGrid(base.width, base.height, cols, rows, Number(insetStr.value) || 0, 'preview')
  } catch {
    return null
  }
}

/** 网格叠加预览：真实 cell 边界 + 装饰示意 + 每格编号（行_列） */
function drawGrid(): void {
  const base = baseCanvas.value
  const grid = gridCanvas.value
  if (!base || !grid) return
  grid.width = base.width
  grid.height = base.height
  const ctx = grid.getContext('2d')!
  ctx.drawImage(base, 0, 0)
  const list = currentGrid()
  if (!list) return

  const gap = decoOpts.value.gap ?? 0
  const padBorder = Math.ceil(Math.max(0, gap) / 2) + Math.max(0, decoOpts.value.border ?? 0)
  ctx.lineWidth = Math.max(1, Math.round(base.width / 500))
  for (const cell of list) {
    // 内容矩形（真实切分边界，含 inset）
    ctx.strokeStyle = 'rgba(255,0,0,0.7)'
    ctx.strokeRect(cell.x, cell.y, cell.width, cell.height)
    // 装饰开启时叠加外沿虚线（补白 + 描边后的整块范围）
    if (padBorder > 0) {
      ctx.save()
      ctx.strokeStyle = 'rgba(255,215,0,0.9)'
      ctx.setLineDash([6, 4])
      ctx.strokeRect(
        cell.x - padBorder,
        cell.y - padBorder,
        cell.width + padBorder * 2,
        cell.height + padBorder * 2,
      )
      ctx.restore()
    }
  }

  // 每格编号：行_列（与输出文件名对应），半透明底块 + 描边保证可读
  const fs = Math.max(12, Math.round(Math.min(base.width, base.height) / 30))
  ctx.font = `bold ${fs}px system-ui, sans-serif`
  ctx.textAlign = 'center'
  ctx.textBaseline = 'middle'
  for (const cell of list) {
    const label = `${cell.row}_${cell.col}`
    const cx = cell.x + cell.width / 2
    const cy = cell.y + cell.height / 2
    const tw = ctx.measureText(label).width
    ctx.fillStyle = 'rgba(0,0,0,0.45)'
    ctx.fillRect(cx - tw / 2 - fs * 0.4, cy - fs * 0.75, tw + fs * 0.8, fs * 1.5)
    ctx.lineWidth = Math.max(2, fs / 8)
    ctx.strokeStyle = 'rgba(0,0,0,0.8)'
    ctx.strokeText(label, cx, cy)
    ctx.fillStyle = '#fff'
    ctx.fillText(label, cx, cy)
  }
}

function baseName(): string {
  const n = file.value?.name ?? 'split'
  const dot = n.lastIndexOf('.')
  return dot > 0 ? n.slice(0, dot) : n
}

async function generate(): Promise<void> {
  if (!file.value || !baseCanvas.value) return
  const cols = Number(colsStr.value) || 0
  const rows = Number(rowsStr.value) || 0
  const invalid = checkSplitCap(cols, rows, baseCanvas.value.width, baseCanvas.value.height)
  if (invalid) {
    err.value = invalid
    return
  }
  err.value = ''
  busy.value = true
  try {
    const deco = decoNeutral.value ? undefined : decoOpts.value
    const list = splitGrid(baseCanvas.value.width, baseCanvas.value.height, cols, rows, Number(insetStr.value) || 0, baseName(), deco)
    const base = baseCanvas.value
    const out: Array<SplitCell & { blob: Blob; url: string }> = []
    for (const cell of list) {
      let c: HTMLCanvasElement
      if (!deco) {
        // 默认零参：与改动前完全一致的直切路径（像素级回归）
        c = document.createElement('canvas')
        c.width = cell.width
        c.height = cell.height
        const ctx = c.getContext('2d')!
        ctx.drawImage(base, cell.x, cell.y, cell.width, cell.height, 0, 0, cell.width, cell.height)
      } else {
        const geo = splitTileGeometry(cell.width, cell.height, deco)
        c = document.createElement('canvas')
        c.width = geo.tileW
        c.height = geo.tileH
        const ctx = c.getContext('2d')!
        ctx.save()
        if (geo.radius > 0) roundedClip(ctx, 0, 0, geo.tileW, geo.tileH, geo.radius)
        ctx.clip()
        // 底色（补白区），再描边环，最后贴内容
        ctx.fillStyle = deco.background ?? '#ffffff'
        ctx.fillRect(0, 0, geo.tileW, geo.tileH)
        if (geo.border > 0) {
          ctx.strokeStyle = deco.borderColor ?? '#ffffff'
          ctx.lineWidth = geo.border
          ctx.strokeRect(geo.border / 2, geo.border / 2, geo.tileW - geo.border, geo.tileH - geo.border)
        }
        ctx.drawImage(base, cell.x, cell.y, cell.width, cell.height, geo.pad + geo.border, geo.pad + geo.border, cell.width, cell.height)
        ctx.restore()
      }
      const blob = await canvasToBlob(c, 'image/png')
      const url = URL.createObjectURL(blob)
      urls.push(url)
      out.push({ ...cell, blob, url })
    }
    cells.value = out
    const first = splitTileGeometry(out[0].width, out[0].height, deco)
    media.emitResults(out.map((c) => ({ name: c.name, blob: c.blob, note: `${first.tileW}×${first.tileH}`, toolId: 'media.image.split' })), true)
    toast.push(`已切出 ${out.length} 块，结果在下方结果区`, 'success')
  } catch (e: unknown) {
    err.value = formatMediaError(e)
  } finally {
    busy.value = false
  }
}

/* ---- 统一文件槽：当前文件变化时重载底图 ---- */
watch(
  file,
  (f) => {
    err.value = ''
    cells.value = null
    baseCanvas.value = null
    if (f) void loadBase()
  },
  { immediate: true },
)
watch([colsStr, rowsStr, insetStr, gapStr, borderStr, radiusStr], () => drawGrid())
</script>

<template>
  <div class="sp">
    <ErrorPanel v-if="err" tone="danger" title="切图失败" :detail="err" />
    <div class="grid">
      <section class="left">
        <canvas v-if="baseCanvas" ref="gridCanvas" class="preview" />
      </section>
      <aside class="params">
        <div class="row">
          <Input v-model="colsStr" type="number" label="列数" />
          <Input v-model="rowsStr" type="number" label="行数" />
        </div>
        <Input v-model="insetStr" type="number" label="每块边距内缩 px" />
        <div class="row">
          <Input v-model="gapStr" type="number" label="块间留白 px" />
          <Input v-model="borderStr" type="number" label="白边 px" />
        </div>
        <div class="row">
          <Input v-model="radiusStr" type="number" label="圆角 px" />
          <label class="color" title="白边颜色">
            <input v-model="borderColor" type="color" /> 边色
          </label>
        </div>
        <label class="color" title="补白/缝隙区底色（拼回九宫格时块间露出）">
          <input v-model="bgColor" type="color" /> 补白底色
        </label>
        <div class="ops">
          <Button variant="primary" :loading="busy" :disabled="!file" @click="generate">切图</Button>
        </div>
        <p class="muted">命名 {原名}_{行}_{列}.png；预览红框=切分边界、黄虚线=装饰外沿；留白按每块 ⌈gap/2⌉ 外扩，拼回网格块间正好 gap。</p>
      </aside>
    </div>
    <div v-if="cells?.length" class="thumbs">
      <figure v-for="c in cells" :key="c.name">
        <img :src="c.url" :alt="c.name" />
        <figcaption class="muted">{{ c.name }}</figcaption>
      </figure>
    </div>
  </div>
</template>

<style scoped>
.sp { display: flex; flex-direction: column; gap: var(--space-3); }
.grid { display: grid; grid-template-columns: 1fr 300px; gap: var(--space-3); align-items: start; }
@media (max-width: 960px) { .grid { grid-template-columns: 1fr; } }
.left { display: flex; flex-direction: column; gap: var(--space-2); }
.preview { max-width: 100%; max-height: 420px; border-radius: 8px; background: var(--surface-2); }
.params { display: flex; flex-direction: column; gap: var(--space-2); }
.row { display: grid; grid-template-columns: 1fr 1fr; gap: var(--space-2); }
.color { display: flex; align-items: center; gap: var(--space-1); font-size: 12px; }
.color input { width: 32px; height: 24px; padding: 0; border: 1px solid var(--border); background: transparent; }
.ops { display: flex; gap: var(--space-2); flex-wrap: wrap; }
.thumbs { display: grid; grid-template-columns: repeat(auto-fill, minmax(140px, 1fr)); gap: var(--space-2); }
.thumbs img { width: 100%; height: auto; border-radius: 6px; background: var(--surface-2); }
.thumbs figure { margin: 0; display: flex; flex-direction: column; gap: 2px; }
.muted { color: var(--text-muted); font-size: 12px; margin: 0; }
</style>

<script setup lang="ts">
// 图片工坊 P1 · 九宫格切图 tab（DEV-17）：N×M 等分 + 自定义边距，批量下载或 zip
import { onBeforeUnmount, ref, shallowRef, watch } from 'vue'
import { Button, ErrorPanel, Input, useToast } from 'box-ui'
import { checkSplitCap, splitGrid, type SplitCell } from '../engine/split'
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

/** 网格线叠加预览 */
function drawGrid(): void {
  const base = baseCanvas.value
  const grid = gridCanvas.value
  if (!base || !grid) return
  grid.width = base.width
  grid.height = base.height
  const ctx = grid.getContext('2d')!
  ctx.drawImage(base, 0, 0)
  const cols = Math.max(1, Number(colsStr.value) || 1)
  const rows = Math.max(1, Number(rowsStr.value) || 1)
  if (cols * rows > 100) return
  ctx.strokeStyle = 'rgba(255,0,0,0.7)'
  ctx.lineWidth = Math.max(1, Math.round(base.width / 500))
  for (let c = 1; c < cols; c++) {
    const x = Math.round((base.width / cols) * c)
    ctx.beginPath()
    ctx.moveTo(x, 0)
    ctx.lineTo(x, base.height)
    ctx.stroke()
  }
  for (let r = 1; r < rows; r++) {
    const y = Math.round((base.height / rows) * r)
    ctx.beginPath()
    ctx.moveTo(0, y)
    ctx.lineTo(base.width, y)
    ctx.stroke()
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
    const list = splitGrid(baseCanvas.value.width, baseCanvas.value.height, cols, rows, Number(insetStr.value) || 0, baseName())
    const out: Array<SplitCell & { blob: Blob; url: string }> = []
    for (const cell of list) {
      const c = document.createElement('canvas')
      c.width = cell.width
      c.height = cell.height
      const ctx = c.getContext('2d')!
      ctx.drawImage(baseCanvas.value, cell.x, cell.y, cell.width, cell.height, 0, 0, cell.width, cell.height)
      const blob = await canvasToBlob(c, 'image/png')
      const url = URL.createObjectURL(blob)
      urls.push(url)
      out.push({ ...cell, blob, url })
    }
    cells.value = out
    media.emitResults(out.map((c) => ({ name: c.name, blob: c.blob, note: `${c.width}×${c.height}`, toolId: 'media.image.split' })), true)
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
        <div class="ops">
          <Button variant="primary" :loading="busy" :disabled="!file" @click="generate">切图</Button>
        </div>
        <p class="muted">命名 {原名}_{行}_{列}.png；上限：单边 10000px、100 块；末行末列吸收取整余数。</p>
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
.drop { border: 1.5px dashed var(--border); border-radius: 8px; padding: var(--space-3); cursor: pointer; font-size: 13px; color: var(--text-muted); display: block; box-sizing: border-box; }
.drop:hover { border-color: var(--accent); color: var(--text); }
.preview { max-width: 100%; max-height: 420px; border-radius: 8px; background: var(--surface-2); }
.params { display: flex; flex-direction: column; gap: var(--space-2); }
.row { display: grid; grid-template-columns: 1fr 1fr; gap: var(--space-2); }
.ops { display: flex; gap: var(--space-2); flex-wrap: wrap; }
.thumbs { display: grid; grid-template-columns: repeat(auto-fill, minmax(140px, 1fr)); gap: var(--space-2); }
.thumbs img { width: 100%; height: auto; border-radius: 6px; background: var(--surface-2); }
.thumbs figure { margin: 0; display: flex; flex-direction: column; gap: 2px; }
.muted { color: var(--text-muted); font-size: 12px; margin: 0; }
</style>

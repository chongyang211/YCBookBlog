<script setup lang="ts">
// 图片工坊 · 九宫格拼图 tab（FR-1）：多张图合成 N×M 网格大图
// 素材=整个文件槽（按加入顺序填充格子，左上到右下）；居中裁方；统一边长=输入裁方中位数
// 不足时其余格留白（可配背景色）；超出时提示仅取前 N 张
import { computed, onBeforeUnmount, ref } from 'vue'
import { Button, ErrorPanel, Input, useToast } from 'box-ui'
import { checkGridCollageCap, gridCollageLayout } from '../engine/gridCollage'
import { canvasToBlob, loadToCanvas } from './common'
import { useMediaContext } from '../../../media/components/context-key'
import { formatMediaError } from '../../../media/core/errors'

const toast = useToast()
const err = ref('')
const busy = ref(false)
const media = useMediaContext()
/** 文件槽即拼图素材（按加入顺序填格） */
const files = computed(() => media.files.value.map((f) => f.file))
const colsStr = ref('3')
const rowsStr = ref('3')
const gapStr = ref('0')
const bgColor = ref('#ffffff')
const transparent = ref(false)

const resultUrl = ref('')
const urls: string[] = []
onBeforeUnmount(() => {
  urls.forEach((u) => URL.revokeObjectURL(u))
  resultUrl.value = ''
})

async function generate(): Promise<void> {
  const cols = Number(colsStr.value) || 0
  const rows = Number(rowsStr.value) || 0
  if (!Number.isInteger(cols) || !Number.isInteger(rows) || cols < 1 || rows < 1) {
    err.value = '行列数必须为正整数'
    return
  }
  if (files.value.length === 0) {
    err.value = '请先在上方文件槽加入至少 1 张图片'
    return
  }
  err.value = ''
  busy.value = true
  try {
    if (files.value.length > cols * rows) {
      toast.push(`共 ${files.value.length} 张，仅取前 ${cols * rows} 张填格`, 'neutral')
    }
    const loaded = []
    for (const f of files.value) loaded.push(await loadToCanvas(f))
    const gap = Math.max(0, Number(gapStr.value) || 0)
    const layout = gridCollageLayout(
      loaded.map((l) => ({ width: l.canvas.width, height: l.canvas.height })),
      cols,
      rows,
      gap,
    )
    checkGridCollageCap(layout.width, layout.height)
    const canvas = document.createElement('canvas')
    canvas.width = layout.width
    canvas.height = layout.height
    const ctx = canvas.getContext('2d')!
    if (!transparent.value) {
      ctx.fillStyle = bgColor.value
      ctx.fillRect(0, 0, canvas.width, canvas.height)
    }
    for (const p of layout.placements) {
      const src = loaded[p.index].canvas
      ctx.drawImage(src, p.crop.x, p.crop.y, p.crop.size, p.crop.size, p.x, p.y, p.size, p.size)
    }
    const blob = await canvasToBlob(canvas, 'image/png')
    const url = URL.createObjectURL(blob)
    urls.push(url)
    resultUrl.value = url
    media.emitResults([{
      name: `grid-collage-${Date.now()}.png`,
      blob,
      note: `${canvas.width}×${canvas.height} · ${cols}×${rows} 格 · ${layout.placements.length} 张`,
      toolId: 'media.image.grid-collage',
    }], true)
    toast.push('九宫格拼图已生成，结果在下方结果区', 'success')
  } catch (e: unknown) {
    err.value = formatMediaError(e)
  } finally {
    busy.value = false
  }
}
</script>

<template>
  <div class="gc">
    <ErrorPanel v-if="err" tone="danger" title="生成失败" :detail="err" />
    <div class="grid">
      <section class="left">
        <p v-if="files.length" class="muted">共 {{ files.length }} 张，按加入顺序从左上到右下填格</p>
        <p v-else class="muted">把图片加入上方文件槽后即可拼图</p>
      </section>
      <aside class="params">
        <div class="row">
          <Input v-model="colsStr" type="number" label="列数" />
          <Input v-model="rowsStr" type="number" label="行数" />
        </div>
        <Input v-model="gapStr" type="number" label="格子间距 px" />
        <label class="inline"><input v-model="transparent" type="checkbox" /> 留白格透明</label>
        <label v-if="!transparent" class="color"><input v-model="bgColor" type="color" /> 留白底色</label>
        <div class="ops">
          <Button variant="primary" :loading="busy" :disabled="files.length === 0" @click="generate">生成拼图</Button>
        </div>
        <p class="muted">每张居中裁方；统一边长取各图裁方尺寸中位数；不足的格子留白；总像素上限 8000 万。</p>
      </aside>
    </div>
    <div v-if="resultUrl" class="preview">
      <img :src="resultUrl" alt="九宫格拼图结果" />
    </div>
  </div>
</template>

<style scoped>
.gc { display: flex; flex-direction: column; gap: var(--space-3); }
.grid { display: grid; grid-template-columns: 1fr 300px; gap: var(--space-3); align-items: start; }
@media (max-width: 960px) { .grid { grid-template-columns: 1fr; } }
.left { display: flex; flex-direction: column; gap: var(--space-2); }
.params { display: flex; flex-direction: column; gap: var(--space-2); }
.row { display: grid; grid-template-columns: 1fr 1fr; gap: var(--space-2); }
.inline { display: flex; align-items: center; gap: var(--space-2); font-size: 13px; }
.color { display: flex; align-items: center; gap: var(--space-1); font-size: 12px; }
.color input { width: 32px; height: 24px; padding: 0; border: 1px solid var(--border); background: transparent; }
.ops { display: flex; gap: var(--space-2); flex-wrap: wrap; }
.preview img { max-width: 100%; max-height: 520px; border-radius: 8px; background: var(--surface-2); }
.muted { color: var(--text-muted); font-size: 12px; margin: 0; }
</style>

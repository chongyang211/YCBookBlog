<script setup lang="ts">
// 图片工坊 P1 · 拼图长图 tab（DEV-17）：横/纵拼接，对齐/间距/圆角/背景色
import { computed, onBeforeUnmount, ref, shallowRef } from 'vue'
import { Button, ErrorPanel, Input, Select } from 'box-ui'
import { checkCollageCap, collageLayout, roundedClip, type CollageAlign, type CollageOrientation } from '../engine/collage'
import { canvasToBlob, loadToCanvas } from './common'
import { useMediaContext } from '../../../media/components/context-key'
import { formatMediaError } from '../../../media/core/errors'

const err = ref('')
const busy = ref(false)
const media = useMediaContext()
/** 文件槽即拼图素材（按加入顺序拼接） */
const files = computed(() => media.files.value.map((f) => f.file))
const orientation = ref<CollageOrientation>('vertical')
const align = ref<CollageAlign>('start')
const gapStr = ref('0')
const roundStr = ref('0')
const bgColor = ref('#ffffff')
const transparent = ref(true)

const resultCanvas = shallowRef<HTMLCanvasElement | null>(null)
const resultUrl = ref('')
const resultBlob = shallowRef<Blob | null>(null)
const urls: string[] = []
onBeforeUnmount(() => {
  urls.forEach((u) => URL.revokeObjectURL(u))
  resultUrl.value = ''
})

async function generate(): Promise<void> {
  if (files.value.length < 2) {
    err.value = '拼接至少需要 2 张图片'
    return
  }
  err.value = ''
  busy.value = true
  try {
    const loaded = []
    for (const f of files.value) loaded.push(await loadToCanvas(f))
    const gap = Number(gapStr.value) || 0
    const layout = collageLayout(
      orientation.value,
      loaded.map((l) => ({ width: l.canvas.width, height: l.canvas.height })),
      gap,
      align.value,
    )
    checkCollageCap(layout.totalWidth, layout.totalHeight)
    const canvas = document.createElement('canvas')
    canvas.width = layout.totalWidth
    canvas.height = layout.totalHeight
    const ctx = canvas.getContext('2d')!
    if (!transparent.value) {
      ctx.fillStyle = bgColor.value
      ctx.fillRect(0, 0, canvas.width, canvas.height)
    }
    const round = Number(roundStr.value) || 0
    loaded.forEach((l, i) => {
      const pos = layout.positions[i]
      ctx.save()
      if (round > 0) {
        roundedClip(ctx, pos.x, pos.y, l.canvas.width, l.canvas.height, round)
      }
      ctx.drawImage(l.canvas, pos.x, pos.y)
      ctx.restore()
    })
    resultCanvas.value = canvas
    resultBlob.value = await canvasToBlob(canvas, 'image/png')
    const url = URL.createObjectURL(resultBlob.value)
    urls.push(url)
    resultUrl.value = url
    media.emitResults([{ name: `collage-${Date.now()}.png`, blob: resultBlob.value, note: `${canvas.width}×${canvas.height} · ${files.value.length} 张`, toolId: 'media.image.collage' }], true)
  } catch (e: unknown) {
    err.value = formatMediaError(e)
  } finally {
    busy.value = false
  }
}
</script>

<template>
  <div class="cg">
    <ErrorPanel v-if="err" tone="danger" title="生成失败" :detail="err" />
    <div class="grid">
      <section class="left">
        <p v-if="files.length" class="muted">共 {{ files.length }} 张</p>
      </section>
      <aside class="params">
        <Select
          v-model="orientation"
          label="方向"
          :options="[
            { value: 'vertical', label: '纵向（长图）' },
            { value: 'horizontal', label: '横向' },
          ]"
        />
        <Select
          v-model="align"
          label="交叉轴对齐"
          :options="[
            { value: 'start', label: '起点对齐' },
            { value: 'center', label: '居中' },
            { value: 'end', label: '终点对齐' },
          ]"
        />
        <Input v-model="gapStr" type="number" label="间距 px" />
        <Input v-model="roundStr" type="number" label="圆角半径 px（0=直角）" />
        <label class="inline"><input v-model="transparent" type="checkbox" /> 透明背景</label>
        <label v-if="!transparent" class="color"><input v-model="bgColor" type="color" /> 背景色</label>
        <div class="ops">
          <Button variant="primary" :loading="busy" :disabled="files.length < 2" @click="generate">生成拼图</Button>
        </div>
        <p class="muted">总像素上限 8000 万；输出尺寸 = 各段主轴和 + 间距。</p>
      </aside>
    </div>
    <div v-if="resultUrl" class="preview">
      <img :src="resultUrl" alt="拼图结果" />
    </div>
  </div>
</template>

<style scoped>
.cg { display: flex; flex-direction: column; gap: var(--space-3); }
.grid { display: grid; grid-template-columns: 1fr 300px; gap: var(--space-3); align-items: start; }
@media (max-width: 960px) { .grid { grid-template-columns: 1fr; } }
.left { display: flex; flex-direction: column; gap: var(--space-2); }
.drop { border: 1.5px dashed var(--border); border-radius: 8px; padding: var(--space-3); cursor: pointer; font-size: 13px; color: var(--text-muted); display: block; box-sizing: border-box; }
.drop:hover { border-color: var(--accent); color: var(--text); }
.list { list-style: none; margin: 0; padding: 0; display: flex; flex-direction: column; gap: 4px; max-height: 260px; overflow: auto; }
.item { display: flex; align-items: center; gap: var(--space-2); font-size: 12px; }
.name { flex: 1; overflow: hidden; text-overflow: ellipsis; white-space: nowrap; }
.x { border: none; background: transparent; color: var(--text-muted); cursor: pointer; }
.params { display: flex; flex-direction: column; gap: var(--space-2); }
.inline { display: flex; align-items: center; gap: var(--space-2); font-size: 13px; }
.color { display: flex; align-items: center; gap: var(--space-1); font-size: 12px; }
.color input { width: 32px; height: 24px; padding: 0; border: 1px solid var(--border); background: transparent; }
.ops { display: flex; gap: var(--space-2); flex-wrap: wrap; }
.preview img { max-width: 100%; max-height: 520px; border-radius: 8px; background: var(--surface-2); }
.muted { color: var(--text-muted); font-size: 12px; margin: 0; }
</style>

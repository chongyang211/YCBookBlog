<script setup lang="ts">
// 图片工坊 · 动图拆帧（DEV-20）：GIF/APNG/WebP 动图 → PNG 帧序列，打包 zip 进结果区
// 逐帧解码走浏览器原生 ImageDecoder；不支持的浏览器禁用并提示
import { computed, ref, shallowRef, watch } from 'vue'
import { Button, ErrorPanel, StatusBadge, useToast } from 'box-ui'
import { useMediaContext } from '../../../media/components/context-key'
import { baseName, derivedName } from '../../../media/core/download'
import { formatMediaError } from '../../../media/core/errors'
import { fmtBytes } from '../../../media/core/format'
import { zipFiles } from '../../../media/core/zip'
import { FRAME_LIMITS, canDecodeAnimation, decodeAnimation, frameName } from '../engine/frames'
import { canvasToBlob } from './common'

const toast = useToast()
const media = useMediaContext()
const file = media.current
const err = ref('')
const busy = ref(false)
const progress = ref('')
const last = shallowRef<{ frames: number; width: number; height: number; zipName: string } | null>(null)

const supported = canDecodeAnimation()
const canRun = computed(() => Boolean(file.value) && !busy.value && supported)

async function run(): Promise<void> {
  const f = file.value
  if (!f || busy.value) return
  err.value = ''
  busy.value = true
  try {
    const data = await f.arrayBuffer()
    const items: Array<{ outName: string; blob: Blob }> = []
    const base = baseName(f.name)
    const info = await decodeAnimation(data, f.type, async ({ index, image }) => {
      const canvas = document.createElement('canvas')
      canvas.width = image.displayWidth
      canvas.height = image.displayHeight
      const ctx = canvas.getContext('2d')!
      ctx.drawImage(image, 0, 0, canvas.width, canvas.height)
      items.push({ outName: frameName(base, index), blob: await canvasToBlob(canvas, 'image/png') })
      progress.value = `已拆出 ${index + 1} 帧…`
    })
    const zipped = await zipFiles(items)
    const zipName = derivedName(f.name, 'frames', 'zip')
    const blob = new Blob([zipped as unknown as BlobPart], { type: 'application/zip' })
    media.emitResults([{ name: zipName, blob, note: `${info.frameCount} 帧 · ${info.width}×${info.height}`, toolId: 'media.image.frames' }], true)
    last.value = { frames: info.frameCount, width: info.width, height: info.height, zipName }
    toast.push(`已拆出 ${info.frameCount} 帧，打包在结果区`, 'success')
  } catch (e: unknown) {
    err.value = formatMediaError(e)
  } finally {
    busy.value = false
    progress.value = ''
  }
}

watch(
  file,
  () => {
    err.value = ''
    last.value = null
  },
  { immediate: true },
)
</script>

<template>
  <div class="fr">
    <ErrorPanel v-if="err" tone="danger" title="拆帧失败" :detail="err" />
    <ErrorPanel v-if="!supported" tone="warning" title="当前浏览器不支持" detail="动图逐帧解码需要 ImageDecoder（Chrome / Edge 支持）。请换用支持该能力的浏览器，或先用其他工具拆帧。" />
    <div class="params">
      <p class="muted">
        把 GIF / APNG / WebP 动图拆成 PNG 帧序列，按「原名_001.png」命名并打包 zip。上限：{{ FRAME_LIMITS.frames }} 帧、单帧任一边 ≤ {{ FRAME_LIMITS.edge }}px。
      </p>
      <p v-if="file" class="muted">当前文件：{{ file.name }} ｜ {{ fmtBytes(file.size) }}</p>
      <p v-else class="muted">先在上方文件槽选择一张动图。</p>
      <div class="ops">
        <Button variant="primary" :loading="busy" :disabled="!canRun" @click="run">拆帧</Button>
      </div>
      <p v-if="progress" class="muted">{{ progress }}</p>
      <p v-if="last" class="muted">
        <StatusBadge tone="success">完成</StatusBadge>
        {{ last.zipName }}：{{ last.frames }} 帧，{{ last.width }}×{{ last.height }}
      </p>
    </div>
  </div>
</template>

<style scoped>
.fr { display: flex; flex-direction: column; gap: var(--space-3); max-width: 640px; }
.params { display: flex; flex-direction: column; gap: var(--space-2); }
.ops { display: flex; gap: var(--space-2); flex-wrap: wrap; }
.muted { color: var(--text-muted); font-size: 12px; margin: 0; }
</style>

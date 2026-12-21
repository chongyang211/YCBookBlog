<script setup lang="ts">
// video-studio/tabs/ThumbnailsTab —— 雪碧图：数量抽帧 + 网格布局 + 可选时间戳叠加 + 单图或逐帧 zip（DEV-18 G6；DEV-19 自原「更多」tab 拆平）
// ≤100 帧、单边 ≤8192
import { onBeforeUnmount, ref, shallowRef, watch } from 'vue'
import { Button, EmptyState, ErrorPanel, Input, Select, Slider, Switch, useToast } from 'box-ui'
import { useMediaContext } from '../../../media/components/context-key'
import { derivedName } from '../../../media/core/download'
import { formatMediaError } from '../../../media/core/errors'
import { zipFiles } from '../../../media/core/zip'
import { probeVideoFile } from '../engine/probe'
import { fmtDuration, type VideoFileMeta } from '../engine/types'
import { runSpritesheetOp, SPRITESHEET_MAX_FRAMES } from '../engine/spritesheet'
import { fmtBytes } from '../../../media/core/format'

const toast = useToast()

const media = useMediaContext()
const file = media.current
const meta = shallowRef<VideoFileMeta | null>(null)
const url = ref('')
const busy = ref(false)
const progress = ref('')
const err = ref('')

let urlToRevoke = ''
onBeforeUnmount(() => {
  if (urlToRevoke) URL.revokeObjectURL(urlToRevoke)
})

async function load(f: File | null): Promise<void> {
  if (!f) return
  err.value = ''
  if (urlToRevoke) URL.revokeObjectURL(urlToRevoke)
  meta.value = null
  try {
    meta.value = await probeVideoFile(f, f.name)
    urlToRevoke = URL.createObjectURL(f)
    url.value = urlToRevoke
  } catch (e: unknown) {
    err.value = formatMediaError(e)
  }
}

/* ---- 雪碧图 ---- */
const spCount = ref(12)
const spColsStr = ref('0')
const spFormat = ref<'png' | 'jpeg' | 'webp'>('jpeg')
const spQuality = ref(85)
const spLabels = ref(false)
const spZip = ref(false)

async function runSpritesheet(): Promise<void> {
  if (!file.value || busy.value) return
  err.value = ''
  busy.value = true
  try {
    const res = await runSpritesheetOp(file.value, {
      start: 0,
      end: meta.value?.durationSec ?? 0,
      count: spCount.value,
      cols: Number(spColsStr.value) || 0,
      format: spFormat.value,
      jpegQuality: spQuality.value,
      labelTimestamps: spLabels.value,
      perFrame: spZip.value,
    }, {
      onProgress: (frac, text) => (progress.value = `${text} ${Math.round(frac * 100)}%`),
    })
    const base = derivedName(file.value.name, 'sheet', spFormat.value === 'jpeg' ? 'jpg' : spFormat.value)
    const items = [{ name: base, blob: res.blob, note: `${res.count} 帧 · ${res.width}×${res.height}`, toolId: 'media.video.thumbnails' }]
    if (res.frames?.length) {
      const zip = await zipFiles(res.frames.map((f) => ({ outName: f.name, blob: f.blob })))
      items.push({ name: derivedName(file.value.name, 'frames', 'zip'), blob: new Blob([zip as BlobPart], { type: 'application/zip' }), note: `逐帧 PNG ${res.frames.length} 张`, toolId: 'media.video.thumbnails' })
    }
    media.emitResults(items, true)
    toast.push(`雪碧图完成：${base}（${res.count} 帧 · ${res.width}×${res.height} · ${fmtBytes(res.blob.size)}）`, 'success')
  } catch (e: unknown) {
    err.value = formatMediaError(e)
  } finally {
    busy.value = false
    progress.value = ''
  }
}

/* ---- 统一文件槽：当前文件变化时重新探测 ---- */
watch(
  file,
  (f) => {
    meta.value = null
    url.value = ''
    if (f) void load(f)
  },
  { immediate: true },
)
</script>
<template>
  <div class="tab">
    <p class="hint">按数量抽帧拼成网格雪碧图（≤{{ SPRITESHEET_MAX_FRAMES }} 帧、单边 ≤8192px），可选叠加时间戳与逐帧 PNG。</p>
    <ErrorPanel v-if="err" tone="danger" title="处理失败" :detail="err" />

    <div v-if="file && meta" class="grid wide">
      <section class="left">
        <video :src="url" class="player" controls preload="metadata" />
        <p class="muted">{{ meta.container }} · {{ meta.width }}×{{ meta.height }}<template v-if="meta.durationSec != null"> · {{ fmtDuration(meta.durationSec) }}</template> · {{ fmtBytes(meta.sizeBytes) }}</p>
      </section>
      <section class="right">
        <Slider v-model="spCount" :min="2" :max="SPRITESHEET_MAX_FRAMES" :step="1" label="帧数" />
        <div class="row2">
          <Input v-model="spColsStr" type="number" label="列数（0=自动）" />
          <Select
            v-model="spFormat"
            label="格式"
            :options="[
              { value: 'jpeg', label: 'JPEG' },
              { value: 'webp', label: 'WebP' },
              { value: 'png', label: 'PNG' },
            ]"
          />
        </div>
        <Slider v-if="spFormat === 'jpeg'" v-model="spQuality" :min="1" :max="100" :step="1" label="JPEG 质量" />
        <label class="inline"><Switch v-model="spLabels" /> 叠加时间戳（mm:ss）</label>
        <label class="inline"><Switch v-model="spZip" /> 同时导出逐帧 PNG（zip）</label>
        <Button variant="primary" :loading="busy" :disabled="!file || busy" @click="runSpritesheet">生成雪碧图</Button>

      </section>
    </div>
    <EmptyState v-else-if="!file" title="尚未选择视频" hint="在上方文件槽拖入或选择视频文件。" />
  </div>
</template>

<style scoped src="./tab.css"></style>

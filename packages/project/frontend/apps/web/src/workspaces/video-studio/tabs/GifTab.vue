<script setup lang="ts">
// video-studio/tabs/GifTab —— 视频转 GIF（DEV-18 G3）
// 片段 + fps 5–25 + 宽 ≤800 + 循环；预估体积前置警告（spec §3.2 口径），完成后显示实际偏差
import { computed, onBeforeUnmount, ref, shallowRef, watch } from 'vue'
import { Button, EmptyState, ErrorPanel, Input, Slider, Switch, useToast } from 'box-ui'
import { useMediaContext } from '../../../media/components/context-key'
import { derivedName } from '../../../media/core/download'
import { formatMediaError } from '../../../media/core/errors'
import { probeVideoFile } from '../engine/probe'
import { runGifOp, gifSize, gifTimestamps, gifEstimateBytes, GIF_MAX_WIDTH, GIF_SIZE_WARN_BYTES } from '../engine/gif'
import { fmtDuration, type VideoFileMeta } from '../engine/types'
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
    const dur = meta.value.durationSec ?? 0
    startStr.value = '0'
    endStr.value = Math.min(10, dur).toFixed(2)
    urlToRevoke = URL.createObjectURL(f)
    url.value = urlToRevoke
  } catch (e: unknown) {
    err.value = formatMediaError(e)
  }
}

/* ---- 参数（数值输入走字符串态，运行时转换） ---- */
const startStr = ref('0')
const endStr = ref('0')
const fps = ref(10)
const widthStr = ref('480')
const loop = ref(true)

const frameCount = computed(() => {
  const start = Number(startStr.value) || 0
  const end = Number(endStr.value) || 0
  return gifTimestamps(start, end, fps.value).length
})

const estimate = computed(() => {
  if (!meta.value) return null
  const { w, h } = gifSize(meta.value.width, meta.value.height, Number(widthStr.value) || 0)
  return gifEstimateBytes(w, h, frameCount.value)
})

const estimateWarn = computed(() => (estimate.value != null && estimate.value > GIF_SIZE_WARN_BYTES ? '预估体积偏大（>20MB），可降低帧率、宽度或缩短片段' : null))

async function run(): Promise<void> {
  if (!file.value || busy.value) return
  err.value = ''
  busy.value = true
  try {
    const res = await runGifOp(file.value, {
      start: Number(startStr.value) || 0,
      end: Number(endStr.value) || 0,
      fps: fps.value,
      width: Number(widthStr.value) || 0,
      loop: loop.value,
    }, {
      onProgress: (frac, text) => (progress.value = `${text} ${Math.round(frac * 100)}%`),
    })
    const outName = derivedName(file.value.name, 'gif', 'gif')
    media.emitResults([{ name: outName, blob: res.blob, note: `${res.frameCount} 帧 · ${res.width}×${res.height}`, toolId: 'media.video.gif' }], true)
    const delta = res.blob.size - (estimate.value ?? 0)
    toast.push(
      `GIF 完成：${outName}（${res.frameCount} 帧 · ${res.width}×${res.height} · ${fmtBytes(res.blob.size)}；与预估偏差 ${delta >= 0 ? '+' : ''}${fmtBytes(Math.abs(delta))}）${res.warn ? ` ⚠ ${res.warn}` : ''}`,
      res.warn ? 'neutral' : 'success',
    )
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
    <p class="hint">视频片段转 GIF：帧率 5–25fps、宽 ≤{{ GIF_MAX_WIDTH }}、片段建议 ≤60s；预估超 20MB 提醒（仍可执行）。</p>
    <ErrorPanel v-if="err" tone="danger" title="处理失败" :detail="err" />

    <div v-if="file && meta" class="grid">
      <section class="left">
        <video :src="url" class="player" controls preload="metadata" />
        <p class="muted">{{ meta.container }} · {{ meta.width }}×{{ meta.height }}<template v-if="meta.durationSec != null"> · {{ fmtDuration(meta.durationSec) }}</template> · {{ fmtBytes(meta.sizeBytes) }}</p>
      </section>
      <section class="right">
        <div class="row2">
          <Input v-model="startStr" type="number" label="起点（秒）" />
          <Input v-model="endStr" type="number" label="终点（秒）" />
        </div>
        <Slider v-model="fps" :min="5" :max="25" :step="1" label="帧率（fps）" />
        <Input v-model="widthStr" type="number" label="输出宽度（≤800）" />
        <label class="inline"><Switch v-model="loop" /> 无限循环（关闭=只播一次）</label>
        <p class="muted">{{ frameCount }} 帧 ｜ 预估体积 {{ estimate != null ? fmtBytes(estimate) : '—' }}</p>
        <ErrorPanel v-if="estimateWarn" tone="warning" title="体积提醒" :detail="estimateWarn" />
        <p v-if="progress" class="muted">{{ progress }}</p>
        <Button variant="primary" :loading="busy" :disabled="!file || busy" @click="run">生成 GIF</Button>
      </section>
    </div>
    <EmptyState v-else-if="!file" title="尚未选择视频" hint="在上方文件槽拖入或选择视频文件。" />
  </div>
</template>

<style scoped src="./tab.css"></style>

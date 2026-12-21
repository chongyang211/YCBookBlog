<script setup lang="ts">
// video-studio/tabs/SpeedTab —— 视频变速（DEV-18 G4）
// 0.25×–4× 变速变调（UI 明示口径）；输出时长 = 原时长 / 倍率；音画同步（时间戳同比例缩放）
import { computed, onBeforeUnmount, ref, shallowRef, watch } from 'vue'
import { Button, EmptyState, ErrorPanel, Select, Slider, useToast } from 'box-ui'
import { useMediaContext } from '../../../media/components/context-key'
import { probeVideoFile } from '../engine/probe'
import { runSpeedOp, speedOutDuration, SPEED_MIN_RATE, SPEED_MAX_RATE } from '../engine/speed-video'
import { fmtDuration, type VideoFileMeta } from '../engine/types'
import { fmtBytes } from '../../../media/core/format'
import { formatMediaError } from '../../../media/core/errors'
import { reEncodeAvailable } from './common'

const toast = useToast()

const media = useMediaContext()
const file = media.current
const meta = shallowRef<VideoFileMeta | null>(null)
const url = ref('')
const busy = ref(false)
const progress = ref('')
const err = ref('')
const encodeOk = ref(true)
void reEncodeAvailable().then((v) => (encodeOk.value = v))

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

/* ---- 参数 ---- */
const rate = ref(1)
const container = ref<'mp4' | 'mov' | 'webm' | 'mkv'>('mp4')
const audio = ref<'aac' | 'opus' | 'none'>('aac')

const outDur = computed(() => {
  const d = meta.value?.durationSec ?? 0
  return d > 0 ? fmtDuration(speedOutDuration(d, rate.value)) : '—'
})

async function run(): Promise<void> {
  if (!file.value || busy.value) return
  err.value = ''
  busy.value = true
  try {
    const result = await runSpeedOp(file.value, {
      rate: rate.value,
      container: container.value,
      codec: 'avc',
      audio: audio.value,
    }, {
      onProgress: (frac, text) => (progress.value = `${text} ${Math.round(frac * 100)}%`),
    })
    media.emitResults([{ name: result.outName, blob: result.blob, note: `${rate.value}×${result.durationSec ? ` · ${fmtDuration(result.durationSec)}` : ''}`, toolId: 'media.video.speed' }], true)
    toast.push(`变速完成：${result.outName}（${rate.value}× · ${fmtBytes(result.outputBytes)}）`, 'success')
  } catch (e: unknown) {
    if (e instanceof DOMException && e.name === 'AbortError') return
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
    <p class="hint">视频变速 {{ SPEED_MIN_RATE }}×–{{ SPEED_MAX_RATE }}×（变速变调：加速音调升高、减速音调降低；不变调为 P2）。视频与音频重编码，耗时与分辨率成正比。</p>
    <ErrorPanel v-if="!encodeOk" tone="warning" title="能力降级" detail="当前环境不支持视频重编码，变速不可用。建议换用 Chrome / Edge。" />
    <ErrorPanel v-if="err" tone="danger" title="处理失败" :detail="err" />

    <div v-if="file && meta" class="grid">
      <section class="left">
        <video :src="url" class="player" controls preload="metadata" />
        <p class="muted">{{ meta.container }} · {{ meta.width }}×{{ meta.height }}<template v-if="meta.durationSec != null"> · {{ fmtDuration(meta.durationSec) }}</template> · {{ fmtBytes(meta.sizeBytes) }}</p>
      </section>
      <section class="right">
        <Slider v-model="rate" :min="0.25" :max="4" :step="0.05" label="倍率（×）" />
        <div class="row4">
          <Button variant="ghost" @click="rate = 0.5">0.5×</Button>
          <Button variant="ghost" @click="rate = 1">1×</Button>
          <Button variant="ghost" @click="rate = 2">2×</Button>
          <Button variant="ghost" @click="rate = 4">4×</Button>
        </div>
        <Select
          v-model="container"
          label="输出容器"
          :options="[
            { value: 'mp4', label: 'MP4' },
            { value: 'mov', label: 'MOV' },
            { value: 'webm', label: 'WebM' },
            { value: 'mkv', label: 'MKV' },
          ]"
        />
        <Select
          v-model="audio"
          label="音频"
          :options="[
            { value: 'aac', label: 'AAC（随变速重采样）' },
            { value: 'opus', label: 'Opus（随变速重采样）' },
            { value: 'none', label: '去除音轨' },
          ]"
        />
        <p class="muted">输出时长预估：{{ outDur }}</p>
        <p v-if="progress" class="muted">{{ progress }}</p>
        <Button variant="primary" :loading="busy" :disabled="!file || busy || !encodeOk" @click="run">开始变速</Button>
      </section>
    </div>
    <EmptyState v-else-if="!file" title="尚未选择视频" hint="在上方文件槽拖入或选择视频文件。" />
  </div>
</template>

<style scoped src="./tab.css"></style>

<script setup lang="ts">
// video-studio/tabs/SplitTab —— 分段切割：段数/段长等分，默认极速（关键帧重封装、起点对齐提示），精确可选，≤20 段，失败隔离（DEV-18 G7；DEV-19 自原「更多」tab 拆平）
import { computed, onBeforeUnmount, ref, shallowRef, watch } from 'vue'
import { Button, EmptyState, ErrorPanel, Input, Select, Switch, useToast } from 'box-ui'
import { useMediaContext } from '../../../media/components/context-key'
import { probeVideoFile } from '../engine/probe'
import { runSplitOp, SPLIT_MAX_SEGMENTS } from '../engine/segments'
import { fmtDuration, type VideoFileMeta, type VideoResultItem } from '../engine/types'
import { fmtBytes } from '../../../media/core/format'
import { formatMediaError } from '../../../media/core/errors'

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
  splitResults.value = []
  try {
    meta.value = await probeVideoFile(f, f.name)
    urlToRevoke = URL.createObjectURL(f)
    url.value = urlToRevoke
  } catch (e: unknown) {
    err.value = formatMediaError(e)
  }
}

/* ---- 分段切割 ---- */
const splitBasis = ref<'count' | 'seconds'>('count')
const splitValueStr = ref('4')
const splitPrecise = ref(false)
const splitResults = shallowRef<VideoResultItem[]>([])
const splitRunId = ref(0)

const splitHint = computed(() => {
  const d = meta.value?.durationSec
  if (d == null || !(d > 0)) return ''
  const value = Number(splitValueStr.value) || 0
  if (splitBasis.value === 'count') return `${Math.min(SPLIT_MAX_SEGMENTS, Math.max(2, Math.floor(value)))} 段，每段约 ${(d / Math.min(SPLIT_MAX_SEGMENTS, Math.max(2, Math.floor(value)))).toFixed(1)}s`
  return `段长 ${value}s，约 ${Math.ceil(d / value)} 段（≤${SPLIT_MAX_SEGMENTS} 段）`
})

async function runSplit(): Promise<void> {
  if (!file.value || !meta.value?.durationSec || busy.value) return
  err.value = ''
  busy.value = true
  const runId = ++splitRunId.value
  try {
    const results = await runSplitOp(file.value, {
      basis: splitBasis.value,
      value: Number(splitValueStr.value) || 0,
      precise: splitPrecise.value,
    }, meta.value.durationSec, {
      onProgress: (frac, text) => (progress.value = `${text} ${Math.round(frac * 100)}%`),
    })
    if (runId === splitRunId.value) splitResults.value = results
    media.emitResults(
      results.map((r) => ({ name: r.outName, blob: r.blob, note: `${fmtDuration(r.durationSec)} · ${fmtBytes(r.outputBytes)}${r.actualStart !== undefined ? ` · 入点 ${r.actualStart.toFixed(2)}s` : ''}`, toolId: 'media.video.split' })),
      true,
    )
    const aligned = results.filter((r) => r.actualStart !== undefined).length
    toast.push(`分段完成：${results.length} 段${aligned ? `（${aligned} 段入点已对齐关键帧）` : ''}`, 'success')
  } catch (e: unknown) {
    err.value = formatMediaError(e)
  } finally {
    if (runId === splitRunId.value) {
      busy.value = false
      progress.value = ''
    }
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
    <p class="hint">按段数等分或按段长切分；默认极速（关键帧重封装，起点对齐到关键帧，提示实际入点），≤{{ SPLIT_MAX_SEGMENTS }} 段，失败段隔离。</p>
    <ErrorPanel v-if="err" tone="danger" title="处理失败" :detail="err" />

    <div v-if="file && meta" class="grid">
      <section class="left">
        <video :src="url" class="player" controls preload="metadata" />
        <p class="muted">{{ meta.container }} · {{ meta.width }}×{{ meta.height }}<template v-if="meta.durationSec != null"> · {{ fmtDuration(meta.durationSec) }}</template> · {{ fmtBytes(meta.sizeBytes) }}</p>
      </section>
      <section class="right">
        <Select
          v-model="splitBasis"
          label="切分方式"
          :options="[
            { value: 'count', label: '按段数等分' },
            { value: 'seconds', label: '按段长切分' },
          ]"
        />
        <Input v-model="splitValueStr" type="number" :label="splitBasis === 'count' ? '段数' : '段长（秒）'" />
        <p class="muted">{{ splitHint }}</p>
        <label class="inline"><Switch v-model="splitPrecise" /> 精确模式（重编码，帧级准确；默认极速重封装）</label>
        <p v-if="progress" class="muted">{{ progress }}</p>
        <Button variant="primary" :loading="busy" :disabled="!file || busy || !meta?.durationSec" @click="runSplit">开始切割</Button>
      </section>
    </div>
    <EmptyState v-else-if="!file" title="尚未选择视频" hint="在上方文件槽拖入或选择视频文件。" />
  </div>
</template>

<style scoped src="./tab.css"></style>

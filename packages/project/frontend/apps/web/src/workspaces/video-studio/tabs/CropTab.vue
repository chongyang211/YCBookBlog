<script setup lang="ts">
// video-studio/tabs/CropTab —— 裁剪旋转：裁剪框/旋转/翻转（DEV-18 G1；DEV-19 自原「画面」tab 拆出）
// 帧管线逐帧重编码（无重编码能力时禁用）；输出分辨率实时预览（planTransform 纯函数）
import { computed, onBeforeUnmount, ref, shallowRef, watch } from 'vue'
import { Button, EmptyState, ErrorPanel, Input, Select, Switch, useToast } from 'box-ui'
import { useMediaContext } from '../../../media/components/context-key'
import { derivedName } from '../../../media/core/download'
import { formatMediaError } from '../../../media/core/errors'
import { probeVideoFile } from '../engine/probe'
import { runVideoTransform, planTransform, ratioCropRect, type CropRatio } from '../engine/transform'
import { fmtDuration } from '../engine/types'
import type { VideoFileMeta } from '../engine/types'
import { fmtBytes } from '../../../media/core/format'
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

/* ---- 参数（数值输入走字符串态，运行时转换） ---- */
const ratio = ref<CropRatio>('free')
const cropXStr = ref('0')
const cropYStr = ref('0')
const cropWStr = ref('100')
const cropHStr = ref('100')
const rotate = ref<'0' | '90' | '180' | '270'>('0')
const flipH = ref(false)
const flipV = ref(false)

const srcDims = computed(() => ({ w: meta.value?.width || 0, h: meta.value?.height || 0 }))

function buildTransform(): Parameters<typeof runVideoTransform>[0]['params'] {
  const cropX = Number(cropXStr.value) || 0
  const cropY = Number(cropYStr.value) || 0
  const cropW = Number(cropWStr.value) || 0
  const cropH = Number(cropHStr.value) || 0
  const crop =
    ratio.value === 'free'
      ? cropW > 0 && cropH > 0
        ? { x: cropX / 100, y: cropY / 100, w: cropW / 100, h: cropH / 100 }
        : null
      : ratioCropRect(srcDims.value.w, srcDims.value.h, ratio.value)
  return {
    crop,
    rotate: Number(rotate.value) as 0 | 90 | 180 | 270,
    flipH: flipH.value,
    flipV: flipV.value,
    target: null,
  }
}

/** 输出分辨率预览（planTransform 纯函数实时换算） */
const outDims = computed(() => {
  if (!srcDims.value.w || !srcDims.value.h) return ''
  const p = planTransform(srcDims.value.w, srcDims.value.h, buildTransform())
  return `${p.outW}×${p.outH}`
})

const canRun = computed(() => !!file.value && !busy.value && encodeOk.value)

async function run(): Promise<void> {
  if (!file.value || busy.value) return
  err.value = ''
  busy.value = true
  try {
    const blob = await runVideoTransform({
      file: file.value,
      params: buildTransform(),
      container: 'mp4',
      codec: 'avc',
      bitrateKbps: 6000,
      hooks: {
        onProgress: (frac, text) => (progress.value = `${text} ${Math.round(frac * 100)}%`),
      },
    })
    const outName = derivedName(file.value.name, 'crop', 'mp4')
    media.emitResults([{ name: outName, blob, note: `${outDims.value} · ${fmtBytes(blob.size)}`, toolId: 'media.video.crop' }], true)
    toast.push(`画面处理完成：${outName}（${fmtBytes(blob.size)}，${outDims.value}）`, 'success')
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
    <p class="hint">裁剪框（比例预设或手填百分比）+ 旋转 90°/180°/270° + 水平/垂直翻转。逐帧重编码，耗时与分辨率成正比；缩放与竖屏适配请用「分辨率与竖屏」工具。</p>
    <ErrorPanel v-if="!encodeOk" tone="warning" title="能力降级" detail="当前环境不支持视频重编码，裁剪旋转不可用。建议换用 Chrome / Edge。" />
    <ErrorPanel v-if="err" tone="danger" title="处理失败" :detail="err" />

    <div v-if="file && meta" class="grid">
      <section class="left">
        <video :src="url" class="player" controls preload="metadata" />
        <p class="muted">{{ meta.container }} · {{ meta.width }}×{{ meta.height }}<template v-if="meta.durationSec != null"> · {{ fmtDuration(meta.durationSec) }}</template> · {{ fmtBytes(meta.sizeBytes) }}</p>
      </section>
      <section class="right">
        <Select
          v-model="ratio"
          label="裁剪比例"
          :options="[
            { value: 'free', label: '自由（手填百分比）' },
            { value: '16:9', label: '16:9' },
            { value: '9:16', label: '9:16（竖屏）' },
            { value: '1:1', label: '1:1' },
            { value: '4:3', label: '4:3' },
          ]"
        />
        <div v-if="ratio === 'free'" class="row4">
          <Input v-model="cropXStr" type="number" label="X %" />
          <Input v-model="cropYStr" type="number" label="Y %" />
          <Input v-model="cropWStr" type="number" label="宽 %" />
          <Input v-model="cropHStr" type="number" label="高 %" />
        </div>
        <div class="row2">
          <Select
            v-model="rotate"
            label="旋转"
            :options="[
              { value: '0', label: '不旋转' },
              { value: '90', label: '90°' },
              { value: '180', label: '180°' },
              { value: '270', label: '270°' },
            ]"
          />
          <div class="switches">
            <label class="inline"><Switch v-model="flipH" /> 水平翻转</label>
            <label class="inline"><Switch v-model="flipV" /> 垂直翻转</label>
          </div>
        </div>
        <p class="muted">输出分辨率：{{ outDims || '—' }}</p>
        <p v-if="progress" class="muted">{{ progress }}</p>
        <Button variant="primary" :loading="busy" :disabled="!canRun" @click="run">开始处理（重编码 MP4）</Button>
      </section>
    </div>
    <EmptyState v-else-if="!file" title="尚未选择视频" hint="在上方文件槽拖入或选择视频文件。" />
  </div>
</template>

<style scoped src="./tab.css"></style>

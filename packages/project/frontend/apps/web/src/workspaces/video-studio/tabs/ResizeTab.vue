<script setup lang="ts">
// video-studio/tabs/ResizeTab —— 分辨率与竖屏适配：缩放 + 模糊背景/纯色/裁切填满（DEV-18 G2；DEV-19 自原「画面」tab 拆出）
// 帧管线逐帧重编码（无重编码能力时禁用）；输出分辨率实时预览（planTransform 纯函数）
import { computed, onBeforeUnmount, ref, shallowRef, watch } from 'vue'
import { Button, EmptyState, ErrorPanel, Input, Select, useToast } from 'box-ui'
import { useMediaContext } from '../../../media/components/context-key'
import { derivedName } from '../../../media/core/download'
import { formatMediaError } from '../../../media/core/errors'
import { probeVideoFile } from '../engine/probe'
import { runVideoTransform, planTransform, type PadMode } from '../engine/transform'
import { fmtDuration } from '../engine/types'
import type { VideoFileMeta } from '../engine/types'
import { fmtBytes } from '../../../media/core/format'
import { usePresetBridge } from '../../../media/core/preset-bridge'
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
const targetWStr = ref('720')
const targetHStr = ref('1280')
const pad = ref<PadMode>('blur')
const bgColor = ref('#000000')

function buildTransform(): Parameters<typeof runVideoTransform>[0]['params'] {
  return {
    crop: null,
    rotate: 0,
    flipH: false,
    flipV: false,
    target: { width: Number(targetWStr.value) || 0, height: Number(targetHStr.value) || 0, pad: pad.value, bgColor: bgColor.value },
  }
}

/* ---- 预设：登记参数读写器（DEV-20；字段 = 表单态键） ---- */
usePresetBridge(
  media,
  shallowRef('media.video.resize'),
  () => ({ width: targetWStr.value, height: targetHStr.value, pad: pad.value, bgColor: bgColor.value }),
  (p) => {
    if (p.width !== undefined) targetWStr.value = String(p.width)
    if (p.height !== undefined) targetHStr.value = String(p.height)
    if (p.pad === 'blur' || p.pad === 'solid' || p.pad === 'cover') pad.value = p.pad
    if (typeof p.bgColor === 'string' && /^#[0-9a-f]{6}$/i.test(p.bgColor)) bgColor.value = p.bgColor
  },
)

const srcDims = computed(() => ({ w: meta.value?.width || 0, h: meta.value?.height || 0 }))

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
    const outName = derivedName(file.value.name, 'resize', 'mp4')
    media.emitResults([{ name: outName, blob, note: `${outDims.value} · ${fmtBytes(blob.size)}`, toolId: 'media.video.resize' }], true)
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
    <p class="hint">缩放到目标分辨率；横转竖三模式：模糊背景填充 / 纯色填充 / 裁切填满。逐帧重编码，耗时与分辨率成正比。</p>
    <ErrorPanel v-if="!encodeOk" tone="warning" title="能力降级" detail="当前环境不支持视频重编码，分辨率调整不可用。建议换用 Chrome / Edge。" />
    <ErrorPanel v-if="err" tone="danger" title="处理失败" :detail="err" />

    <div v-if="file && meta" class="grid">
      <section class="left">
        <video :src="url" class="player" controls preload="metadata" />
        <p class="muted">{{ meta.container }} · {{ meta.width }}×{{ meta.height }}<template v-if="meta.durationSec != null"> · {{ fmtDuration(meta.durationSec) }}</template> · {{ fmtBytes(meta.sizeBytes) }}</p>
      </section>
      <section class="right">
        <div class="row2">
          <Input v-model="targetWStr" type="number" label="目标宽" />
          <Input v-model="targetHStr" type="number" label="目标高" />
        </div>
        <Select
          v-model="pad"
          label="适配模式"
          :options="[
            { value: 'blur', label: '模糊背景填充' },
            { value: 'solid', label: '纯色填充' },
            { value: 'cover', label: '裁切填满' },
          ]"
        />
        <div v-if="pad === 'solid'" class="color-row">
          <span class="muted">填充色</span>
          <input v-model="bgColor" type="color" class="color" />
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

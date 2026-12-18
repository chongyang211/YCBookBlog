<script setup lang="ts">
// video-studio/tabs/PictureTab —— 画面：裁剪/旋转/翻转/分辨率缩放/竖屏三模式（DEV-18 G1/G2）
// 帧管线逐帧重编码（无重编码能力时禁用）；输出分辨率实时预览（planTransform 纯函数）
import { computed, onBeforeUnmount, ref, shallowRef } from 'vue'
import { Button, ErrorPanel, Input, Select, Switch, useToast } from 'box-ui'
import { downloadBlob } from '../../qr-studio/export'
import { probeVideoFile } from '../engine/probe'
import { runVideoTransform, planTransform, ratioCropRect, type CropRatio, type PadMode } from '../engine/transform'
import { fmtDuration } from '../engine/types'
import type { VideoFileMeta } from '../engine/types'
import { firstVideoFile, fmtBytes, reEncodeAvailable } from './common'

const toast = useToast()

const file = shallowRef<File | null>(null)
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

function onPick(e: Event): void {
  const input = e.target as HTMLInputElement
  const f = input.files?.length ? firstVideoFile(input.files) : null
  input.value = ''
  void load(f)
}

function onDrop(e: DragEvent): void {
  e.preventDefault()
  void load(e.dataTransfer?.files.length ? firstVideoFile(e.dataTransfer.files) : null)
}

async function load(f: File | null): Promise<void> {
  if (!f) return
  err.value = ''
  if (urlToRevoke) URL.revokeObjectURL(urlToRevoke)
  file.value = f
  meta.value = null
  try {
    meta.value = await probeVideoFile(f, f.name)
    urlToRevoke = URL.createObjectURL(f)
    url.value = urlToRevoke
  } catch (e: unknown) {
    err.value = e instanceof Error ? e.message : String(e)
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
const useTarget = ref(false)
const targetWStr = ref('720')
const targetHStr = ref('1280')
const pad = ref<PadMode>('blur')
const bgColor = ref('#000000')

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
    target: useTarget.value
      ? { width: Number(targetWStr.value) || 0, height: Number(targetHStr.value) || 0, pad: pad.value, bgColor: bgColor.value }
      : null,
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
    const dot = file.value.name.lastIndexOf('.')
    const base = dot > 0 ? file.value.name.slice(0, dot) : file.value.name
    const outName = `${base}-picture.mp4`
    downloadBlob(blob, outName)
    toast.push(`画面处理完成：${outName}（${fmtBytes(blob.size)}，${outDims.value}）`, 'success')
  } catch (e: unknown) {
    if (e instanceof DOMException && e.name === 'AbortError') return
    err.value = e instanceof Error ? e.message : String(e)
  } finally {
    busy.value = false
    progress.value = ''
  }
}
</script>

<template>
  <div class="tab" @dragover.prevent @drop="onDrop">
    <p class="hint">画面裁剪 / 旋转 / 翻转 / 分辨率与竖屏适配（模糊背景 · 纯色填充 · 裁切填满）。逐帧重编码，耗时与分辨率成正比。</p>
    <ErrorPanel v-if="!encodeOk" tone="warning" title="能力降级" detail="当前环境不支持视频重编码，画面处理不可用。建议换用 Chrome / Edge。" />
    <ErrorPanel v-if="err" tone="danger" title="处理失败" :detail="err" />

    <label class="drop">
      <input type="file" accept="video/*" hidden @change="onPick" />
      {{ file ? file.name : '拖入视频，或点击选择（单文件）' }}
    </label>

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
        <label class="inline"><Switch v-model="useTarget" /> 缩放 / 竖屏适配</label>
        <template v-if="useTarget">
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
        </template>
        <p class="muted">输出分辨率：{{ outDims || '—' }}</p>
        <p v-if="progress" class="muted">{{ progress }}</p>
        <Button variant="primary" :loading="busy" :disabled="!canRun" @click="run">开始处理（重编码 MP4）</Button>
      </section>
    </div>
  </div>
</template>

<style scoped src="./tab.css"></style>

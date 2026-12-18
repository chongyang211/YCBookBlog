<script setup lang="ts">
// video-studio/tabs/WatermarkTab —— 视频水印（DEV-18 G5）
// 文字/Logo 水印：九宫格/平铺/偏移/透明度/旋转，逐帧一致（复用 DEV-17 watermark 内核 + 批一 drawWatermarkLayer）
// 预览即所得：预览画布与帧绘制共用同一份 drawWatermarkLayer
import { onBeforeUnmount, ref, shallowRef, watch } from 'vue'
import { Button, ErrorPanel, Input, Select, Slider, Switch, useToast } from 'box-ui'
import { downloadBlob } from '../../qr-studio/export'
import { probeVideoFile } from '../engine/probe'
import { runVideoTransform, drawWatermarkLayer } from '../engine/transform'
import { measureTextSize, type NineGrid, type WatermarkTextParams, type WatermarkCommonParams } from '../../image-studio/engine/watermark'
import { fmtDuration, type VideoFileMeta } from '../engine/types'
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

/* ---- 水印参数（对齐 DEV-17 水印内核） ---- */
const mode = ref<'text' | 'logo'>('text')
const text = ref('百宝箱')
const fontSize = ref(36)
const color = ref('#ffffff')
const strokeColor = ref('')
const strokeWidth = ref(0)
const shadowColor = ref('#000000')
const shadowBlur = ref(4)
const grid = ref<NineGrid>('bottom-right')
const offsetXStr = ref('0')
const offsetYStr = ref('0')
const opacity = ref(80)
const rotation = ref(0)
const margin = ref(16)
const tiled = ref(false)
const tileSpacing = ref(60)
const logoEl = shallowRef<HTMLImageElement | null>(null)

function onLogoPick(e: Event): void {
  const input = e.target as HTMLInputElement
  const f = input.files?.[0]
  input.value = ''
  if (!f) return
  const img = new Image()
  img.onload = () => {
    logoEl.value = img
    mode.value = 'logo'
  }
  img.onerror = () => toast.push('Logo 图片解码失败', 'danger')
  img.src = URL.createObjectURL(f)
}

function commonParams(): WatermarkCommonParams {
  return { grid: grid.value, offsetX: Number(offsetXStr.value) || 0, offsetY: Number(offsetYStr.value) || 0, opacity: opacity.value, rotation: rotation.value, margin: margin.value, tileSpacing: tiled.value ? tileSpacing.value : 0 }
}

function textParams(): WatermarkTextParams {
  return { text: text.value, fontSize: fontSize.value, color: color.value, strokeColor: strokeColor.value, strokeWidth: strokeWidth.value, shadowColor: shadowColor.value, shadowBlur: shadowBlur.value }
}

/** 预渲染水印实例画布（帧管线逐帧 drawImage 用） */
function buildWmCanvas(): HTMLCanvasElement | null {
  const c = document.createElement('canvas')
  const ctx = c.getContext('2d')
  if (!ctx) return null
  if (mode.value === 'text' && text.value.trim()) {
    const size = measureTextSize(ctx, textParams())
    c.width = Math.max(1, size.width)
    c.height = Math.max(1, size.height)
    ctx.font = `${fontSize.value}px sans-serif`
    ctx.textBaseline = 'top'
    if (shadowColor.value) {
      ctx.shadowColor = shadowColor.value
      ctx.shadowBlur = shadowBlur.value
    }
    if (strokeColor.value && strokeWidth.value > 0) {
      ctx.lineWidth = strokeWidth.value
      ctx.strokeStyle = strokeColor.value
      ctx.strokeText(text.value, 0, 0)
    }
    ctx.fillStyle = color.value
    ctx.fillText(text.value, 0, 0)
    return c
  }
  if (mode.value === 'logo' && logoEl.value) {
    c.width = Math.max(1, logoEl.value.naturalWidth || logoEl.value.width)
    c.height = Math.max(1, logoEl.value.naturalHeight || logoEl.value.height)
    ctx.drawImage(logoEl.value, 0, 0)
    return c
  }
  return null
}

/* ---- 预览（与帧绘制同一函数） ---- */
const previewEl = ref<HTMLCanvasElement | null>(null)

function redrawPreview(): void {
  const canvas = previewEl.value
  if (!canvas) return
  const ctx = canvas.getContext('2d')
  if (!ctx) return
  ctx.fillStyle = '#101418'
  ctx.fillRect(0, 0, canvas.width, canvas.height)
  const wm = buildWmCanvas()
  if (wm) drawWatermarkLayer(ctx, wm, commonParams())
}

watch([mode, text, fontSize, color, strokeColor, strokeWidth, shadowColor, shadowBlur, grid, offsetXStr, offsetYStr, opacity, rotation, margin, tiled, tileSpacing, logoEl], redrawPreview, { flush: 'post' })
watch([file, meta], redrawPreview, { flush: 'post' })

async function run(): Promise<void> {
  if (!file.value || busy.value) return
  const wm = buildWmCanvas()
  if (!wm) {
    err.value = '请填写水印文字或选择 Logo 图片'
    return
  }
  err.value = ''
  busy.value = true
  try {
    const blob = await runVideoTransform({
      file: file.value,
      params: { crop: null, rotate: 0, flipH: false, flipV: false, target: null },
      container: 'mp4',
      codec: 'avc',
      bitrateKbps: 6000,
      watermarkCanvas: wm,
      watermark: commonParams(),
      hooks: { onProgress: (frac, t) => (progress.value = `${t} ${Math.round(frac * 100)}%`) },
    })
    const dot = file.value.name.lastIndexOf('.')
    const base = dot > 0 ? file.value.name.slice(0, dot) : file.value.name
    const outName = `${base}-watermark.mp4`
    downloadBlob(blob, outName)
    toast.push(`水印完成：${outName}（${fmtBytes(blob.size)}）`, 'success')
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
    <p class="hint">文字 / Logo 水印（位置 · 大小 · 透明度 · 旋转 · 平铺），逐帧一致绘制后重编码；显示时间段为 P2。</p>
    <ErrorPanel v-if="!encodeOk" tone="warning" title="能力降级" detail="当前环境不支持视频重编码，水印不可用。建议换用 Chrome / Edge。" />
    <ErrorPanel v-if="err" tone="danger" title="处理失败" :detail="err" />

    <label class="drop">
      <input type="file" accept="video/*" hidden @change="onPick" />
      {{ file ? file.name : '拖入视频，或点击选择（单文件）' }}
    </label>

    <div v-if="file && meta" class="grid">
      <section class="left">
        <video :src="url" class="player" controls preload="metadata" />
        <p class="muted">{{ meta.container }} · {{ meta.width }}×{{ meta.height }}<template v-if="meta.durationSec != null"> · {{ fmtDuration(meta.durationSec) }}</template> · {{ fmtBytes(meta.sizeBytes) }}</p>
        <canvas ref="previewEl" width="320" height="180" class="preview" />
        <p class="muted">水印预览（与逐帧绘制同内核）</p>
      </section>
      <section class="right">
        <Select
          v-model="mode"
          label="水印类型"
          :options="[
            { value: 'text', label: '文字水印' },
            { value: 'logo', label: 'Logo 图片' },
          ]"
        />
        <template v-if="mode === 'text'">
          <Input v-model="text" label="水印文字" />
          <Slider v-model="fontSize" :min="12" :max="128" :step="1" label="字号（px）" />
          <div class="row2">
            <div class="color-row"><span class="muted">颜色</span><input v-model="color" type="color" class="color" /></div>
            <div class="color-row"><span class="muted">阴影</span><input v-model="shadowColor" type="color" class="color" /></div>
          </div>
          <Slider v-model="shadowBlur" :min="0" :max="24" :step="1" label="阴影强度" />
        </template>
        <label v-else class="drop small">
          <input type="file" accept="image/png,image/*" hidden @change="onLogoPick" />
          {{ logoEl ? '已选择 Logo（点击更换）' : '选择 Logo 图片（建议 PNG 透明底）' }}
        </label>
        <Select
          v-model="grid"
          label="位置（九宫格）"
          :options="[
            { value: 'top-left', label: '上左' },
            { value: 'top-center', label: '上中' },
            { value: 'top-right', label: '上右' },
            { value: 'middle-left', label: '中左' },
            { value: 'center', label: '居中' },
            { value: 'middle-right', label: '中右' },
            { value: 'bottom-left', label: '下左' },
            { value: 'bottom-center', label: '下中' },
            { value: 'bottom-right', label: '下右' },
          ]"
        />
        <div class="row2">
          <Input v-model="offsetXStr" type="number" label="X 偏移 px" />
          <Input v-model="offsetYStr" type="number" label="Y 偏移 px" />
        </div>
        <Slider v-model="opacity" :min="0" :max="100" :step="1" label="不透明度 %" />
        <Slider v-model="rotation" :min="-180" :max="180" :step="1" label="旋转（度）" />
        <Slider v-model="margin" :min="0" :max="120" :step="1" label="安全边距 px" />
        <label class="inline"><Switch v-model="tiled" /> 平铺</label>
        <Slider v-if="tiled" v-model="tileSpacing" :min="20" :max="400" :step="10" label="平铺间距 px" />
        <p v-if="progress" class="muted">{{ progress }}</p>
        <Button variant="primary" :loading="busy" :disabled="!file || busy || !encodeOk" @click="run">开始处理（重编码 MP4）</Button>
      </section>
    </div>
  </div>
</template>

<style scoped src="./tab.css"></style>

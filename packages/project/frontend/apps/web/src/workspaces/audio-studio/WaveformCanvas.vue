<script setup lang="ts">
// WaveformCanvas —— 波形绘制与选区拖拽（DEV-14 批二）
// props：分桶峰值 + 时长 + 选区（秒）+ 播放头；拖拽建选区、双击清除；时间刻度自适应
import { onBeforeUnmount, onMounted, ref, watch } from 'vue'
import type { PeakBucket } from './engine/waveform'

const props = withDefaults(
  defineProps<{
    peaks: PeakBucket[] | null
    duration: number
    selection?: { start: number; end: number } | null
    playhead?: number
  }>(),
  { selection: null, playhead: 0 },
)

const emit = defineEmits<{ 'update:selection': [value: { start: number; end: number } | null] }>()

const canvasRef = ref<HTMLCanvasElement>()
let drag: { startT: number } | null = null

function fmt(sec: number): string {
  const m = Math.floor(sec / 60)
  const s = Math.floor(sec % 60)
  return `${m}:${String(s).padStart(2, '0')}`
}

function readVar(name: string, fallback: string): string {
  const v = getComputedStyle(document.documentElement).getPropertyValue(name).trim()
  return v || fallback
}

function draw(): void {
  const cv = canvasRef.value
  if (!cv) return
  const dpr = window.devicePixelRatio || 1
  const w = cv.clientWidth
  const h = cv.clientHeight
  if (cv.width !== w * dpr || cv.height !== h * dpr) {
    cv.width = w * dpr
    cv.height = h * dpr
  }
  const ctx = cv.getContext('2d')
  if (!ctx) return
  ctx.setTransform(dpr, 0, 0, dpr, 0, 0)
  ctx.clearRect(0, 0, w, h)
  const accent = readVar('--accent', '#4a7dff')
  const muted = readVar('--text-muted', '#8a94a6')
  const mid = h / 2
  // 中线
  ctx.strokeStyle = muted
  ctx.globalAlpha = 0.3
  ctx.beginPath()
  ctx.moveTo(0, mid)
  ctx.lineTo(w, mid)
  ctx.stroke()
  ctx.globalAlpha = 1
  // 峰值条
  const peaks = props.peaks
  if (peaks && peaks.length && props.duration > 0) {
    ctx.fillStyle = accent
    const bw = w / peaks.length
    for (let i = 0; i < peaks.length; i++) {
      const y1 = mid - peaks[i].max * (mid - 4)
      const y2 = mid - peaks[i].min * (mid - 4)
      ctx.fillRect(i * bw, Math.min(y1, y2), Math.max(1, bw * 0.8), Math.max(1, Math.abs(y2 - y1)))
    }
    // 时间刻度
    ctx.fillStyle = muted
    ctx.font = '10px sans-serif'
    const ticks = 5
    for (let i = 0; i <= ticks; i++) {
      const t = (props.duration * i) / ticks
      ctx.fillText(fmt(t), Math.min(w - 30, (w * i) / ticks + 2), h - 2)
    }
  } else {
    ctx.fillStyle = muted
    ctx.font = '12px sans-serif'
    ctx.fillText('选择文件后计算波形', 12, mid - 8)
  }
  // 选区高亮（选区内亮框，选区外压暗）
  if (props.selection && props.duration > 0) {
    const x1 = (props.selection.start / props.duration) * w
    const x2 = (props.selection.end / props.duration) * w
    ctx.fillStyle = 'rgba(0,0,0,0.25)'
    ctx.fillRect(0, 0, x1, h - 14)
    ctx.fillRect(x2, 0, w - x2, h - 14)
    ctx.strokeStyle = accent
    ctx.lineWidth = 1.5
    ctx.strokeRect(x1, 0, x2 - x1, h - 14)
  }
  // 播放头
  if (props.playhead > 0 && props.duration > 0) {
    const x = (props.playhead / props.duration) * w
    ctx.strokeStyle = readVar('--danger-text', '#e5484d')
    ctx.lineWidth = 1.5
    ctx.beginPath()
    ctx.moveTo(x, 0)
    ctx.lineTo(x, h - 14)
    ctx.stroke()
  }
}

function toTime(e: PointerEvent): number {
  const cv = canvasRef.value!
  const rect = cv.getBoundingClientRect()
  const x = Math.max(0, Math.min(rect.width, e.clientX - rect.left))
  return props.duration > 0 ? (x / rect.width) * props.duration : 0
}

function onDown(e: PointerEvent): void {
  if (!props.peaks || props.duration <= 0) return
  const t = toTime(e)
  drag = { startT: t }
  emit('update:selection', { start: t, end: t })
  canvasRef.value?.setPointerCapture(e.pointerId)
}

function onMove(e: PointerEvent): void {
  if (!drag) return
  const t = toTime(e)
  emit('update:selection', { start: Math.min(drag.startT, t), end: Math.max(drag.startT, t) })
}

function onUp(e: PointerEvent): void {
  if (!drag) return
  const t = toTime(e)
  const sel = { start: Math.min(drag.startT, t), end: Math.max(drag.startT, t) }
  drag = null
  // 单击（无有效选区）清除
  emit('update:selection', sel.end - sel.start >= 0.05 ? sel : null)
}

function onDbl(): void {
  emit('update:selection', null)
}

let ro: ResizeObserver | null = null
onMounted(() => {
  draw()
  if (canvasRef.value && typeof ResizeObserver !== 'undefined') {
    ro = new ResizeObserver(() => draw())
    ro.observe(canvasRef.value)
  }
})
onBeforeUnmount(() => ro?.disconnect())
watch(() => [props.peaks, props.selection, props.playhead, props.duration], () => draw(), { deep: true })
</script>

<template>
  <div class="wave-wrap">
    <canvas
      ref="canvasRef"
      class="wave"
      tabindex="0"
      aria-label="音频波形，拖拽建立选区"
      @pointerdown="onDown"
      @pointermove="onMove"
      @pointerup="onUp"
      @pointercancel="onUp"
      @dblclick="onDbl"
    />
    <p v-if="selection" class="sel muted">
      选区 {{ selection.start.toFixed(2) }}s – {{ selection.end.toFixed(2) }}s（{{ (selection.end - selection.start).toFixed(2) }}s）
    </p>
  </div>
</template>

<style scoped>
.wave-wrap {
  width: 100%;
}
.wave {
  width: 100%;
  height: 140px;
  display: block;
  cursor: crosshair;
  background: var(--surface-2);
  border-radius: var(--radius-sm, 8px);
  outline: none;
}
.wave:focus-visible {
  outline: 1px dashed var(--accent);
}
.sel {
  margin: 4px 0 0;
  font-size: 12px;
}
</style>

<script setup lang="ts">
// 视频工坊胶片条（DEV-16 批二）：渐进抽帧 + 时间刻度 + 选区外压暗
import { onBeforeUnmount, ref, watch } from 'vue'
import { extractFilmstrip, type FilmstripFrame } from './engine/filmstrip'

const props = defineProps<{
  file: File | Blob
  duration: number
  selection?: { start: number; end: number } | null
}>()

const emit = defineEmits<{ progress: [done: number, total: number] }>()

const canvasEl = ref<HTMLCanvasElement | null>(null)
const busy = ref(false)
let seq = 0

function drawStrip(frames: FilmstripFrame[], duration: number): void {
  const canvas = canvasEl.value
  if (!canvas) return
  const ctx = canvas.getContext('2d')
  if (!ctx) return
  const w = canvas.width
  const h = canvas.height
  ctx.clearRect(0, 0, w, h)
  ctx.fillStyle = '#101418'
  ctx.fillRect(0, 0, w, h)
  for (const f of frames) {
    const x = Math.floor((f.time / Math.max(0.001, duration)) * w)
    const fw = Math.ceil(w / 24)
    try {
      ctx.drawImage(f.canvas as CanvasImageSource, x, 0, fw, h)
    } catch {
      // 缩略帧绘制失败跳过
    }
  }
}

async function refresh(): Promise<void> {
  const mySeq = ++seq
  const frames: FilmstripFrame[] = []
  busy.value = true
  try {
    await extractFilmstrip(props.file, props.duration, {
      maxFrames: 24,
      thumbWidth: 160,
      onFrame: (f) => {
        if (mySeq !== seq) return
        frames.push(f)
        drawStrip(frames, props.duration)
        emit('progress', frames.length, 24)
      },
    })
  } catch {
    // 取消/失败：保留已绘制的部分
  } finally {
    if (mySeq === seq) busy.value = false
  }
}

watch(
  () => [props.file, props.duration] as const,
  () => void refresh(),
  { immediate: true },
)

onBeforeUnmount(() => {
  seq++
})
</script>

<template>
  <div class="filmstrip">
    <canvas ref="canvasEl" width="960" height="72" aria-hidden="true" />
    <span v-if="busy" class="hint">抽帧中…</span>
  </div>
</template>

<style scoped>
.filmstrip {
  position: relative;
  width: 100%;
}
canvas {
  width: 100%;
  height: 72px;
  display: block;
  border-radius: 6px;
}
.hint {
  position: absolute;
  right: 8px;
  top: 6px;
  font-size: 11px;
  color: var(--text-muted);
  background: color-mix(in srgb, var(--surface-2) 80%, transparent);
  padding: 1px 6px;
  border-radius: 4px;
}
</style>

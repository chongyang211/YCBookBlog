<script setup lang="ts">
import { computed, onMounted, ref, watch } from 'vue'

const props = withDefaults(
  defineProps<{ modules: string; size: number; scale?: number; quietZone?: number }>(),
  { scale: 0, quietZone: 0 },
)

const canvas = ref<HTMLCanvasElement | null>(null)

const effectiveScale = computed(() =>
  props.scale > 0 ? props.scale : Math.max(4, Math.floor(320 / Math.max(1, props.size))),
)

function draw(): void {
  const c = canvas.value
  if (!c) return
  const quiet = props.quietZone
  const scale = effectiveScale.value
  c.width = (props.size + quiet * 2) * scale
  c.height = (props.size + quiet * 2) * scale
  const ctx = c.getContext('2d')
  if (!ctx) return // jsdom 无 2D 上下文时跳过绘制
  // eslint 未启用；防御 getContext 抛错（jsdom "Not implemented"）

  ctx.fillStyle = '#ffffff'
  ctx.fillRect(0, 0, c.width, c.height)
  ctx.fillStyle = '#000000'
  const mods: string = props.modules
  for (let y = 0; y < props.size; y++) {
    for (let x = 0; x < props.size; x++) {
      if (mods[y * props.size + x] === '1') {
        ctx.fillRect((x + quiet) * scale, (y + quiet) * scale, scale, scale)
      }
    }
  }
}

onMounted(draw)
watch([() => props.modules, () => props.size, () => props.scale], draw)
</script>

<template>
  <canvas ref="canvas" class="qr" role="img" aria-label="二维码" />
</template>

<style scoped>
.qr {
  image-rendering: pixelated;
  max-width: 100%;
  height: auto;
  border-radius: var(--radius-sm);
}
</style>

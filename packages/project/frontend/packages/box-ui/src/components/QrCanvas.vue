<script setup lang="ts">
// QrCanvas（DEV-9 扩展）：样式参数全部带默认值，旧调用（QrRenderer）零改动
import { computed, onMounted, ref, watch } from 'vue'

const props = withDefaults(
  defineProps<{
    modules: string
    size: number
    scale?: number
    quietZone?: number
    fg?: string
    bg?: string
    dotStyle?: 'square' | 'dot' | 'rounded'
    finderStyle?: 'square' | 'circle' | 'rounded'
    logo?: string | null
    logoRatio?: number
  }>(),
  {
    scale: 0,
    quietZone: -1, // -1 = 使用默认静区 2
    fg: '#000000',
    bg: '#ffffff',
    dotStyle: 'square',
    finderStyle: 'square',
    logo: null,
    logoRatio: 0.22,
  },
)

const canvas = ref<HTMLCanvasElement | null>(null)

const margin = computed(() => (props.quietZone >= 0 ? props.quietZone : 2))
const effectiveScale = computed(() =>
  props.scale > 0 ? props.scale : Math.max(4, Math.floor(320 / Math.max(1, props.size))),
)

// drawQrCanvas 挪到 apps/web 的 qr-studio/render.ts 会造成包间反向依赖；
// box-ui 内保持自包含实现（同几何口径），DEV-9 起支持样式。
function roundedRectPath(
  ctx: CanvasRenderingContext2D,
  x: number,
  y: number,
  w: number,
  h: number,
  r: number,
): void {
  const rr = Math.min(r, w / 2, h / 2)
  ctx.beginPath()
  ctx.moveTo(x + rr, y)
  ctx.arcTo(x + w, y, x + w, y + h, rr)
  ctx.arcTo(x + w, y + h, x, y + h, rr)
  ctx.arcTo(x, y + h, x, y, rr)
  ctx.arcTo(x, y, x + w, y, rr)
  ctx.closePath()
}

function findersOf(size: number): Array<{ x: number; y: number }> {
  return [
    { x: 0, y: 0 },
    { x: size - 7, y: 0 },
    { x: 0, y: size - 7 },
  ]
}

function isFinder(x: number, y: number, size: number): boolean {
  return findersOf(size).some((f) => x >= f.x && x < f.x + 7 && y >= f.y && y < f.y + 7)
}

function drawFinderStyled(
  ctx: CanvasRenderingContext2D,
  fx: number,
  fy: number,
  sc: number,
): void {
  const x = (fx + margin.value) * sc
  const y = (fy + margin.value) * sc
  const s = sc * 7
  if (props.finderStyle === 'circle') {
    const cx = x + s / 2
    const cy = y + s / 2
    ctx.fillStyle = props.fg
    ctx.beginPath()
    ctx.arc(cx, cy, 3.5 * sc, 0, Math.PI * 2)
    ctx.fill()
    ctx.fillStyle = props.bg
    ctx.beginPath()
    ctx.arc(cx, cy, 2.5 * sc, 0, Math.PI * 2)
    ctx.fill()
    ctx.fillStyle = props.fg
    ctx.beginPath()
    ctx.arc(cx, cy, 1.5 * sc, 0, Math.PI * 2)
    ctx.fill()
  } else {
    ctx.fillStyle = props.fg
    roundedRectPath(ctx, x, y, s, s, 2 * sc)
    ctx.fill()
    ctx.fillStyle = props.bg
    roundedRectPath(ctx, x + sc, y + sc, 5 * sc, 5 * sc, 1.5 * sc)
    ctx.fill()
    ctx.fillStyle = props.fg
    roundedRectPath(ctx, x + 2 * sc, y + 2 * sc, 3 * sc, 3 * sc, sc)
    ctx.fill()
  }
}

function draw(): void {
  const c = canvas.value
  if (!c) return
  const sc = effectiveScale.value
  const m = margin.value
  c.width = (props.size + m * 2) * sc
  c.height = (props.size + m * 2) * sc
  const ctx = c.getContext('2d')
  if (!ctx) return // jsdom 无 2D 上下文时跳过绘制
  ctx.fillStyle = props.bg
  ctx.fillRect(0, 0, c.width, c.height)

  for (const f of findersOf(props.size)) {
    if (props.finderStyle === 'square') {
      for (let dy = 0; dy < 7; dy++) {
        for (let dx = 0; dx < 7; dx++) {
          if (props.modules[(f.y + dy) * props.size + (f.x + dx)] === '1') {
            ctx.fillStyle = props.fg
            ctx.fillRect((f.x + dx + m) * sc, (f.y + dy + m) * sc, sc, sc)
          }
        }
      }
    } else {
      drawFinderStyled(ctx, f.x, f.y, sc)
    }
  }

  ctx.fillStyle = props.fg
  for (let y = 0; y < props.size; y++) {
    for (let x = 0; x < props.size; x++) {
      if (props.modules[y * props.size + x] === '1' && !isFinder(x, y, props.size)) {
        const px = (x + m) * sc
        const py = (y + m) * sc
        if (props.dotStyle === 'dot') {
          ctx.beginPath()
          ctx.arc(px + sc / 2, py + sc / 2, sc * 0.45, 0, Math.PI * 2)
          ctx.fill()
        } else if (props.dotStyle === 'rounded') {
          roundedRectPath(ctx, px, py, sc, sc, sc * 0.3)
          ctx.fill()
        } else {
          ctx.fillRect(px, py, sc, sc)
        }
      }
    }
  }

  if (props.logo) {
    const img = new Image()
    img.onload = () => {
      const lw = c.width * props.logoRatio
      const pad = lw * 0.12
      ctx.fillStyle = '#ffffff'
      ctx.fillRect((c.width - lw) / 2 - pad, (c.height - lw) / 2 - pad, lw + pad * 2, lw + pad * 2)
      ctx.drawImage(img, (c.width - lw) / 2, (c.height - lw) / 2, lw, lw)
    }
    img.src = props.logo
  }
}

onMounted(draw)
watch(
  [
    () => props.modules,
    () => props.size,
    () => props.scale,
    () => props.fg,
    () => props.bg,
    () => props.dotStyle,
    () => props.finderStyle,
    () => props.logo,
    () => props.quietZone,
  ],
  draw,
)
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

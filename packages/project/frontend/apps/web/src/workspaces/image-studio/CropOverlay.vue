<script setup lang="ts">
// CropOverlay —— 自由裁剪框（DEV-13 批次二 B2-T2）
// 归一化 rect（0-1）；拖拽新建 / 移动 / 四角手柄 / 方向键微调（Shift 调右下边）/ Esc 清除
import { computed, ref } from 'vue'
import type { CropRect } from './engine/types'

const props = defineProps<{ src: string; modelValue: CropRect | null }>()
const emit = defineEmits<{ 'update:modelValue': [value: CropRect | null] }>()

const overlayRef = ref<HTMLDivElement>()

const rect = computed(() => props.modelValue)

function clampRect(r: CropRect): CropRect {
  const w = Math.min(1, Math.max(0, r.w))
  const h = Math.min(1, Math.max(0, r.h))
  return {
    x: Math.min(1 - w, Math.max(0, r.x)),
    y: Math.min(1 - h, Math.max(0, r.y)),
    w,
    h,
  }
}

type Mode = 'create' | 'move' | 'nw' | 'ne' | 'sw' | 'se'
let mode: Mode | null = null
let start = { x: 0, y: 0 }
let startRect: CropRect | null = null

function norm(e: PointerEvent): { x: number; y: number } {
  const b = overlayRef.value!.getBoundingClientRect()
  return {
    x: Math.min(1, Math.max(0, (e.clientX - b.left) / b.width)),
    y: Math.min(1, Math.max(0, (e.clientY - b.top) / b.height)),
  }
}

function inRect(p: { x: number; y: number }, r: CropRect): boolean {
  return p.x >= r.x && p.x <= r.x + r.w && p.y >= r.y && p.y <= r.y + r.h
}

function onDown(e: PointerEvent): void {
  const p = norm(e)
  start = p
  const cur = props.modelValue
  const handle = (e.target as HTMLElement).dataset.handle as Mode | undefined
  if (handle && cur) {
    mode = handle
    startRect = { ...cur }
  } else if (cur && inRect(p, cur)) {
    mode = 'move'
    startRect = { ...cur }
  } else {
    mode = 'create'
    emit('update:modelValue', { x: p.x, y: p.y, w: 0, h: 0 })
  }
  overlayRef.value?.setPointerCapture(e.pointerId)
}

function onMove(e: PointerEvent): void {
  if (!mode || !overlayRef.value) return
  const p = norm(e)
  if (mode === 'create') {
    emit('update:modelValue', clampRect({
      x: Math.min(start.x, p.x),
      y: Math.min(start.y, p.y),
      w: Math.abs(p.x - start.x),
      h: Math.abs(p.y - start.y),
    }))
  } else if (mode === 'move' && startRect) {
    emit('update:modelValue', clampRect({
      ...startRect,
      x: startRect.x + p.x - start.x,
      y: startRect.y + p.y - start.y,
    }))
  } else if (startRect) {
    // 角手柄：对角固定，拖动角到 p
    const fx = mode === 'nw' || mode === 'sw' ? startRect.x + startRect.w : startRect.x
    const fy = mode === 'nw' || mode === 'ne' ? startRect.y + startRect.h : startRect.y
    emit('update:modelValue', clampRect({
      x: Math.min(fx, p.x),
      y: Math.min(fy, p.y),
      w: Math.abs(p.x - fx),
      h: Math.abs(p.y - fy),
    }))
  }
}

function onUp(): void {
  const cur = props.modelValue
  mode = null
  startRect = null
  if (cur && (cur.w < 0.02 || cur.h < 0.02)) emit('update:modelValue', null)
}

function onKey(e: KeyboardEvent): void {
  const cur = props.modelValue
  if (e.key === 'Escape') {
    emit('update:modelValue', null)
    return
  }
  if (!cur) return
  const step = e.shiftKey ? 0.05 : 0.01
  const dirs: Record<string, [number, number]> = {
    ArrowLeft: [-1, 0],
    ArrowRight: [1, 0],
    ArrowUp: [0, -1],
    ArrowDown: [0, 1],
  }
  const d = dirs[e.key]
  if (!d) return
  e.preventDefault()
  if (e.shiftKey) {
    // Shift+方向键：调右/下边（右下角手柄的键盘替代）
    const w = Math.min(1 - cur.x, Math.max(0.02, cur.w + d[0] * step))
    const h = Math.min(1 - cur.y, Math.max(0.02, cur.h + d[1] * step))
    emit('update:modelValue', { ...cur, w, h })
  } else {
    emit('update:modelValue', clampRect({ ...cur, x: cur.x + d[0] * step, y: cur.y + d[1] * step }))
  }
}

const rectStyle = computed(() => {
  const r = rect.value
  if (!r) return null
  return {
    left: `${r.x * 100}%`,
    top: `${r.y * 100}%`,
    width: `${r.w * 100}%`,
    height: `${r.h * 100}%`,
  }
})

const handles = ['nw', 'ne', 'sw', 'se'] as const
</script>

<template>
  <div class="crop-wrap" tabindex="0" @keydown="onKey">
    <img :src="src" alt="裁剪预览" draggable="false" />
    <div ref="overlayRef" class="overlay" @pointerdown="onDown" @pointermove="onMove" @pointerup="onUp" @pointercancel="onUp">
      <div v-if="rectStyle" class="rect" :style="rectStyle">
        <button
          v-for="h in handles"
          :key="h"
          class="handle"
          :class="h"
          type="button"
          :data-handle="h"
          :aria-label="`手柄 ${h}`"
          tabindex="-1"
        />
      </div>
      <p v-else class="hint">在图上拖拽框选裁剪区域</p>
    </div>
  </div>
</template>

<style scoped>
/* 包裹层 shrink-wrap 图片：overlay 与图片渲染框严格重合（不用 object-fit） */
.crop-wrap {
  position: relative;
  display: inline-block;
  max-width: 100%;
  line-height: 0;
  outline: none;
}
.crop-wrap:focus-visible .overlay {
  outline: 1px dashed var(--accent);
  outline-offset: 2px;
}
.crop-wrap img {
  max-width: 100%;
  max-height: 420px;
  display: block;
  user-select: none;
}
.overlay {
  position: absolute;
  inset: 0;
  cursor: crosshair;
  overflow: hidden;
  touch-action: none;
}
.rect {
  position: absolute;
  border: 1px solid var(--accent);
  box-shadow: 0 0 0 9999px rgba(0, 0, 0, 0.5);
  cursor: move;
}
.handle {
  position: absolute;
  width: 10px;
  height: 10px;
  background: var(--accent);
  border: 1px solid var(--surface, #fff);
  border-radius: 2px;
  padding: 0;
  cursor: pointer;
}
.handle.nw { left: -5px; top: -5px; cursor: nwse-resize; }
.handle.ne { right: -5px; top: -5px; cursor: nesw-resize; }
.handle.sw { left: -5px; bottom: -5px; cursor: nesw-resize; }
.handle.se { right: -5px; bottom: -5px; cursor: nwse-resize; }
.hint {
  position: absolute;
  left: 50%;
  top: 50%;
  transform: translate(-50%, -50%);
  color: #fff;
  background: rgba(0, 0, 0, 0.55);
  border-radius: 6px;
  padding: 4px 10px;
  font-size: 12px;
  line-height: 1.5;
  pointer-events: none;
  margin: 0;
  white-space: nowrap;
}
</style>

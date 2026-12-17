<script setup lang="ts">
import { computed, ref } from 'vue'

const props = withDefaults(
  defineProps<{
    /** 方向：h=左右分栏（first 左），v=上下分栏 */
    direction?: 'h' | 'v'
    /** first 区占比 0..1 */
    ratio?: number
  }>(),
  { direction: 'h', ratio: 0.5 },
)
const emit = defineEmits<{ 'update:ratio': [number] }>()

const container = ref<HTMLElement | null>(null)
const dragging = ref(false)
const ratio = computed({
  get: () => Math.min(0.85, Math.max(0.15, props.ratio)),
  set: (v: number) => emit('update:ratio', Math.min(0.85, Math.max(0.15, v))),
})

function onPointerDown(e: PointerEvent): void {
  dragging.value = true
  ;(e.target as HTMLElement).setPointerCapture(e.pointerId)
}
function onPointerMove(e: PointerEvent): void {
  if (!dragging.value || !container.value) return
  const r = container.value.getBoundingClientRect()
  const p =
    props.direction === 'h' ? (e.clientX - r.left) / r.width : (e.clientY - r.top) / r.height
  ratio.value = p
}
function onKeydown(e: KeyboardEvent): void {
  const step = 0.02
  if (e.key === 'ArrowLeft' || e.key === 'ArrowUp') ratio.value -= step
  else if (e.key === 'ArrowRight' || e.key === 'ArrowDown') ratio.value += step
  else return
  e.preventDefault()
}
</script>

<template>
  <div ref="container" class="split" :class="props.direction">
    <div class="pane first"><slot name="first" /></div>
    <div
      class="divider"
      role="separator"
      :aria-orientation="props.direction === 'h' ? 'vertical' : 'horizontal'"
      tabindex="0"
      @pointerdown="onPointerDown"
      @pointermove="onPointerMove"
      @pointerup="dragging = false"
      @pointercancel="dragging = false"
      @keydown="onKeydown"
    />
    <div class="pane second"><slot name="second" /></div>
  </div>
</template>

<style scoped>
.split {
  display: flex;
  min-height: 0;
}
.split.h {
  flex-direction: row;
}
.split.v {
  flex-direction: column;
}
.pane {
  min-width: 0;
  min-height: 0;
  display: flex;
  flex-direction: column;
  gap: var(--space-3);
}
.split.h .first {
  flex: 0 0 calc(v-bind(ratio) * 100%);
}
.split.h .second {
  flex: 1;
}
.split.v .first {
  flex: 0 0 calc(v-bind(ratio) * 100%);
}
.split.v .second {
  flex: 1;
}
.divider {
  flex: 0 0 6px;
  background: transparent;
  position: relative;
  cursor: col-resize;
  touch-action: none;
}
.split.v .divider {
  cursor: row-resize;
}
.divider::after {
  content: '';
  position: absolute;
  background: var(--border);
  border-radius: 3px;
}
.split.h .divider::after {
  top: 0;
  bottom: 0;
  left: 2px;
  width: 2px;
}
.split.v .divider::after {
  left: 0;
  right: 0;
  top: 2px;
  height: 2px;
}
.divider:focus-visible::after {
  background: var(--accent);
}
</style>

<script setup lang="ts">
// BeforeAfterStage —— 原/后对比组件（DEV-23）
// 三模式：slider（分割滑块）/ side（并排）/ hold（按住看原图）；无 afterSrc 时退化为单图预览
import { computed, ref } from 'vue'

const props = defineProps<{
  beforeSrc: string
  beforeLabel?: string
  afterSrc?: string
  afterLabel?: string
}>()

type Mode = 'slider' | 'side' | 'hold'
const mode = ref<Mode>('slider')
const split = ref(50)
const holding = ref(false)

const canCompare = computed(() => Boolean(props.afterSrc))

function onPointerState(down: boolean): void {
  if (mode.value === 'hold') holding.value = down
}
</script>

<template>
  <div class="ba" :class="{ comparing: canCompare }">
    <div v-if="canCompare" class="modes" role="tablist" aria-label="对比模式">
      <button
        v-for="m in (['slider', 'side', 'hold'] as const)"
        :key="m"
        type="button"
        class="mode"
        :class="{ active: mode === m }"
        :aria-pressed="mode === m"
        @click="mode = m"
      >
        {{ m === 'slider' ? '滑块' : m === 'side' ? '并排' : '按住对比' }}
      </button>
    </div>

    <!-- 滑块模式 -->
    <div v-if="canCompare && mode === 'slider'" class="slider-wrap">
      <img :src="props.afterSrc" alt="处理后" class="layer" />
      <div class="clip" :style="{ width: split + '%' }">
        <img :src="props.beforeSrc" alt="原图" class="layer" />
      </div>
      <span class="tag tag-l">{{ props.beforeLabel ?? '原' }}</span>
      <span class="tag tag-r">{{ props.afterLabel ?? '后' }}</span>
      <input
        v-model.number="split"
        class="split"
        type="range"
        min="0"
        max="100"
        :aria-valuetext="`原图可见 ${split}%`"
        aria-label="对比分割位置"
      />
    </div>

    <!-- 并排模式 -->
    <div v-else-if="canCompare && mode === 'side'" class="side">
      <figure><img :src="props.beforeSrc" alt="原图" /><figcaption>{{ props.beforeLabel ?? '原' }}</figcaption></figure>
      <figure><img :src="props.afterSrc" alt="处理后" /><figcaption>{{ props.afterLabel ?? '后' }}</figcaption></figure>
    </div>

    <!-- 按住看原图 -->
    <div
      v-else-if="canCompare && mode === 'hold'"
      class="hold"
      @pointerdown.prevent="onPointerState(true)"
      @pointerup="onPointerState(false)"
      @pointerleave="onPointerState(false)"
    >
      <img :src="holding ? props.beforeSrc : props.afterSrc" :alt="holding ? '原图' : '处理后'" class="layer" />
      <span class="tag tag-b">{{ holding ? '松开回到处理后' : '按住看原图' }}</span>
    </div>

    <!-- 无对比：单图 -->
    <img v-else :src="props.beforeSrc" alt="预览" class="layer" />
  </div>
</template>

<style scoped>
.ba { display: flex; flex-direction: column; gap: var(--space-2); align-items: center; width: 100%; }
.modes { display: flex; gap: var(--space-1); }
.mode {
  font-size: 12px; padding: 3px 10px; border-radius: 999px; cursor: pointer;
  border: 1px solid var(--border, #e5e7eb); background: transparent; color: var(--text);
}
.mode.active { background: var(--accent); color: var(--accent-fg); border-color: var(--accent); }
.slider-wrap, .hold { position: relative; max-width: 100%; }
.layer { max-width: 100%; max-height: 420px; object-fit: contain; display: block; }
.clip { position: absolute; inset: 0 auto 0 0; overflow: hidden; }
.clip .layer { max-height: none; height: 100%; width: auto; }
.tag {
  position: absolute; top: 8px; font-size: 11px; padding: 1px 8px; border-radius: 999px;
  background: color-mix(in srgb, #000 55%, transparent); color: #fff; pointer-events: none;
}
.tag-l { left: 8px; }
.tag-r { right: 8px; }
.tag-b { left: 50%; transform: translateX(-50%); }
.split {
  position: absolute; left: 0; right: 0; bottom: -18px; width: 100%; accent-color: var(--accent);
}
.side { display: grid; grid-template-columns: 1fr 1fr; gap: var(--space-2); width: 100%; }
.side figure { margin: 0; display: flex; flex-direction: column; gap: 4px; align-items: center; }
.side img { max-width: 100%; max-height: 320px; object-fit: contain; }
.side figcaption { font-size: 11px; color: var(--text-muted); }
.hold { cursor: grab; user-select: none; touch-action: none; }
</style>

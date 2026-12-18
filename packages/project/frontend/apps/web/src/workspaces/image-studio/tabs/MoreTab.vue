<script setup lang="ts">
// 图片工坊 P1 · 更多 tab（DEV-17）：拼图 / 切图 / 取色 / SVG 四合一入口（manifest 各自单列）
import { defineAsyncComponent, ref } from 'vue'

type Sub = 'collage' | 'split' | 'palette' | 'svg'
const SUBS: Array<{ value: Sub; label: string }> = [
  { value: 'collage', label: '拼图长图' },
  { value: 'split', label: '九宫格切图' },
  { value: 'palette', label: '主色提取' },
  { value: 'svg', label: 'SVG 转 PNG' },
]
const sub = ref<Sub>('collage')

const CollageTab = defineAsyncComponent(() => import('./CollageTab.vue'))
const SplitTab = defineAsyncComponent(() => import('./SplitTab.vue'))
const PaletteTab = defineAsyncComponent(() => import('./PaletteTab.vue'))
const SvgTab = defineAsyncComponent(() => import('./SvgTab.vue'))
</script>

<template>
  <div class="more">
    <div class="subs">
      <button
        v-for="s in SUBS"
        :key="s.value"
        class="sub"
        :class="{ active: sub === s.value }"
        type="button"
        @click="sub = s.value"
      >
        {{ s.label }}
      </button>
    </div>
    <CollageTab v-if="sub === 'collage'" />
    <SplitTab v-else-if="sub === 'split'" />
    <PaletteTab v-else-if="sub === 'palette'" />
    <SvgTab v-else />
  </div>
</template>

<style scoped>
.more { display: flex; flex-direction: column; gap: var(--space-3); }
.subs { display: flex; gap: var(--space-1); flex-wrap: wrap; }
.sub {
  border: 1px solid var(--border);
  background: transparent;
  color: var(--text);
  border-radius: var(--radius-sm, 6px);
  padding: 3px 10px;
  cursor: pointer;
  font-size: 12px;
}
.sub.active {
  background: var(--accent);
  color: var(--accent-fg);
  border-color: var(--accent);
}
</style>

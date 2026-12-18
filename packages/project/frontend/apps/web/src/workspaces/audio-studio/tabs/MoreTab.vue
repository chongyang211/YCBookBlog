<script setup lang="ts">
// 音频工坊 P1 · 更多 tab（DEV-17）：标签查看 / 铃声制作（Q1 拍板：更多▾收纳）
import { defineAsyncComponent, ref } from 'vue'

type Sub = 'tag' | 'ringtone'
const SUBS: Array<{ value: Sub; label: string }> = [
  { value: 'tag', label: '音频标签（ID3 查看）' },
  { value: 'ringtone', label: '铃声制作' },
]
const sub = ref<Sub>('tag')

const TagTab = defineAsyncComponent(() => import('./TagTab.vue'))
const RingtoneTab = defineAsyncComponent(() => import('./RingtoneTab.vue'))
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
    <TagTab v-if="sub === 'tag'" />
    <RingtoneTab v-else />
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

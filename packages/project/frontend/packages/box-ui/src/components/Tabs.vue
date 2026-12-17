<script setup lang="ts">
import type { BoxParamOption } from './types'

const props = defineProps<{ modelValue: string; items: BoxParamOption[] }>()
const emit = defineEmits<{ 'update:modelValue': [string] }>()
</script>

<template>
  <div class="tabs" role="tablist">
    <button
      v-for="it in props.items"
      :key="it.value"
      class="tab"
      :class="{ active: it.value === props.modelValue }"
      role="tab"
      :aria-selected="it.value === props.modelValue"
      type="button"
      @click="emit('update:modelValue', it.value)"
    >
      {{ it.label }}
    </button>
  </div>
</template>

<style scoped>
.tabs {
  display: flex;
  gap: var(--space-1);
  border-bottom: 1px solid var(--border);
  overflow-x: auto;
}
.tab {
  border: none;
  background: none;
  padding: 8px 14px;
  font-size: 14px;
  color: var(--text-muted);
  cursor: pointer;
  border-bottom: 2px solid transparent;
  margin-bottom: -1px;
  white-space: nowrap;
  transition:
    color var(--dur-fast) var(--ease),
    border-color var(--dur-fast) var(--ease);
}
.tab:hover {
  color: var(--text);
}
.tab.active {
  color: var(--accent);
  border-bottom-color: var(--accent);
}
</style>

<script setup lang="ts">
import type { BoxParamOption } from './types'

const props = defineProps<{ modelValue: string; items: BoxParamOption[] }>()
const emit = defineEmits<{ 'update:modelValue': [string] }>()
</script>

<template>
  <div class="seg" role="radiogroup">
    <button
      v-for="it in props.items"
      :key="it.value"
      class="opt"
      :class="{ active: it.value === props.modelValue }"
      role="radio"
      :aria-checked="it.value === props.modelValue"
      type="button"
      @click="emit('update:modelValue', it.value)"
    >
      {{ it.label }}
    </button>
  </div>
</template>

<style scoped>
.seg {
  display: inline-flex;
  gap: 2px;
  padding: 2px;
  background: var(--surface-2);
  border-radius: var(--radius);
}
.opt {
  border: none;
  background: transparent;
  padding: 5px 12px;
  font-size: 13px;
  border-radius: var(--radius-sm);
  color: var(--text-muted);
  cursor: pointer;
  transition:
    background var(--dur-fast) var(--ease),
    color var(--dur-fast) var(--ease);
}
.opt.active {
  background: var(--surface);
  color: var(--text);
  box-shadow: 0 1px 2px rgb(0 0 0 / 0.08);
}
</style>

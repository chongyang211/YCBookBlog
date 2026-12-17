<script setup lang="ts">
import Icon from './Icon.vue'
import type { ThemePreference } from './theme-pref'

const props = defineProps<{ modelValue: ThemePreference }>()
const emit = defineEmits<{ 'update:modelValue': [ThemePreference] }>()

const items: Array<{ value: ThemePreference; icon: string; label: string }> = [
  { value: 'auto', icon: 'monitor', label: '跟随系统' },
  { value: 'light', icon: 'sun', label: '浅色' },
  { value: 'dark', icon: 'moon', label: '深色' },
]
</script>

<template>
  <div class="toggle" role="radiogroup" aria-label="主题">
    <button
      v-for="it in items"
      :key="it.value"
      class="opt"
      :class="{ active: props.modelValue === it.value }"
      type="button"
      role="radio"
      :aria-checked="props.modelValue === it.value"
      :aria-label="it.label"
      :title="it.label"
      @click="emit('update:modelValue', it.value)"
    >
      <Icon :name="it.icon" />
    </button>
  </div>
</template>

<style scoped>
.toggle {
  display: inline-flex;
  gap: 2px;
  padding: 2px;
  background: var(--surface-2);
  border-radius: var(--radius);
}
.opt {
  display: inline-flex;
  align-items: center;
  justify-content: center;
  width: 30px;
  height: 26px;
  border: none;
  background: transparent;
  border-radius: var(--radius-sm);
  color: var(--text-muted);
  cursor: pointer;
}
.opt.active {
  background: var(--surface);
  color: var(--accent);
}
</style>

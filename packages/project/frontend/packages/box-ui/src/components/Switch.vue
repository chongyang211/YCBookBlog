<script setup lang="ts">
import { useId } from 'vue'

const props = withDefaults(
  defineProps<{ modelValue?: boolean; label?: string; hint?: string }>(),
  { modelValue: false },
)
const emit = defineEmits<{ 'update:modelValue': [boolean] }>()
const fid = useId()
</script>

<template>
  <div class="field">
    <label class="switch" :for="fid">
      <input
        :id="fid"
        type="checkbox"
        role="switch"
        :checked="props.modelValue"
        :aria-describedby="props.hint ? `${fid}-hint` : undefined"
        @change="emit('update:modelValue', ($event.target as HTMLInputElement).checked)"
      />
      <span class="track" aria-hidden="true"><span class="thumb" /></span>
      <span v-if="props.label" class="label">{{ props.label }}</span>
    </label>
    <span v-if="props.hint" :id="`${fid}-hint`" class="hint">{{ props.hint }}</span>
  </div>
</template>

<style scoped>
.switch {
  display: inline-flex;
  align-items: center;
  gap: var(--space-2);
  cursor: pointer;
}
.switch input {
  position: absolute;
  opacity: 0;
  width: 1px;
  height: 1px;
}
.track {
  width: 34px;
  height: 20px;
  border-radius: 10px;
  background: var(--border);
  transition: background var(--dur-fast) var(--ease);
  position: relative;
  flex-shrink: 0;
}
.switch input:checked + .track {
  background: var(--accent);
}
.switch input:focus-visible + .track {
  outline: 2px solid var(--focus-ring);
  outline-offset: 2px;
}
.thumb {
  position: absolute;
  top: 2px;
  left: 2px;
  width: 16px;
  height: 16px;
  border-radius: 50%;
  background: #fff;
  transition: transform var(--dur-fast) var(--ease);
}
.switch input:checked + .track .thumb {
  transform: translateX(14px);
}
.label {
  font-size: 13px;
  font-weight: 500;
}
.hint {
  font-size: 12px;
  color: var(--text-muted);
}
</style>

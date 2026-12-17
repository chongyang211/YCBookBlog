<script setup lang="ts">
import { useId } from 'vue'

const props = withDefaults(
  defineProps<{
    modelValue?: number
    label?: string
    hint?: string
    min?: number
    max?: number
    step?: number
  }>(),
  { modelValue: 0, min: 0, max: 100, step: 1 },
)
const emit = defineEmits<{ 'update:modelValue': [number] }>()
const fid = useId()
</script>

<template>
  <div class="field">
    <label v-if="props.label" class="label" :for="fid">
      {{ props.label }}
      <output class="value">{{ props.modelValue }}</output>
    </label>
    <input
      :id="fid"
      class="slider"
      type="range"
      :min="props.min"
      :max="props.max"
      :step="props.step"
      :value="props.modelValue"
      :aria-describedby="props.hint ? `${fid}-hint` : undefined"
      @input="emit('update:modelValue', Number(($event.target as HTMLInputElement).value))"
    />
    <span v-if="props.hint" :id="`${fid}-hint`" class="hint">{{ props.hint }}</span>
  </div>
</template>

<style scoped>
.field {
  display: flex;
  flex-direction: column;
  gap: var(--space-1);
}
.label {
  font-size: 13px;
  font-weight: 500;
  display: flex;
  justify-content: space-between;
  align-items: baseline;
}
.value {
  font-family: var(--font-mono);
  font-size: 12px;
  color: var(--text-muted);
}
.slider {
  width: 100%;
  accent-color: var(--accent);
}
.hint {
  font-size: 12px;
  color: var(--text-muted);
}
</style>

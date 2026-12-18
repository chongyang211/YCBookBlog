<script setup lang="ts">
import { useId } from 'vue'
import type { BoxParamOption } from './types'

const props = withDefaults(
  defineProps<{
    modelValue?: string
    label?: string
    hint?: string
    error?: string
    required?: boolean
    options: BoxParamOption[]
    /** 无可见 label 时给内部控件的可访问名（DEV-12 FR-5） */
    ariaLabel?: string
  }>(),
  { modelValue: '' },
)
const emit = defineEmits<{ 'update:modelValue': [string] }>()
const fid = useId()
</script>

<template>
  <label class="field">
    <span v-if="props.label" class="label">
      {{ props.label }}<span v-if="props.required" class="req" aria-hidden="true">*</span>
    </span>
    <select
      class="control"
      :value="props.modelValue"
      :required="props.required"
      :aria-label="props.ariaLabel"
      :aria-invalid="props.error ? 'true' : undefined"
      @change="emit('update:modelValue', ($event.target as HTMLSelectElement).value)"
    >
      <option v-for="o in props.options" :key="o.value" :value="o.value">{{ o.label }}</option>
    </select>
    <span v-if="props.error" :id="`${fid}-err`" class="error">{{ props.error }}</span>
    <span v-else-if="props.hint" :id="`${fid}-hint`" class="hint">{{ props.hint }}</span>
  </label>
</template>

<style scoped src="./field.css"></style>

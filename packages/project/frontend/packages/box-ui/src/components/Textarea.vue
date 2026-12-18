<script setup lang="ts">
import { computed, useId } from 'vue'

const props = withDefaults(
  defineProps<{
    modelValue?: string
    label?: string
    hint?: string
    error?: string
    placeholder?: string
    required?: boolean
    rows?: number
    /** 无可见 label 时给内部控件的可访问名（DEV-12 FR-5） */
    ariaLabel?: string
  }>(),
  { modelValue: '', rows: 6 },
)
const emit = defineEmits<{ 'update:modelValue': [string] }>()
const fid = useId()
const describedBy = computed(() =>
  props.error ? `${fid}-err` : props.hint ? `${fid}-hint` : undefined,
)
</script>

<template>
  <label class="field">
    <span v-if="props.label" class="label">
      {{ props.label }}<span v-if="props.required" class="req" aria-hidden="true">*</span>
    </span>
    <textarea
      class="control"
      :rows="props.rows"
      :value="props.modelValue"
      :placeholder="props.placeholder"
      :required="props.required"
      :aria-label="props.ariaLabel"
      :aria-invalid="props.error ? 'true' : undefined"
      :aria-describedby="describedBy"
      spellcheck="false"
      @input="emit('update:modelValue', ($event.target as HTMLTextAreaElement).value)"
    />
    <span v-if="props.error" :id="`${fid}-err`" class="error">{{ props.error }}</span>
    <span v-else-if="props.hint" :id="`${fid}-hint`" class="hint">{{ props.hint }}</span>
  </label>
</template>

<style scoped src="./field.css"></style>

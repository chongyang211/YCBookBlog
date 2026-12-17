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
    type?: string
  }>(),
  { modelValue: '', type: 'text' },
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
    <input
      class="control"
      :type="props.type"
      :value="props.modelValue"
      :placeholder="props.placeholder"
      :required="props.required"
      :aria-invalid="props.error ? 'true' : undefined"
      :aria-describedby="describedBy"
      spellcheck="false"
      @input="emit('update:modelValue', ($event.target as HTMLInputElement).value)"
    />
    <span v-if="props.error" :id="`${fid}-err`" class="error">{{ props.error }}</span>
    <span v-else-if="props.hint" :id="`${fid}-hint`" class="hint">{{ props.hint }}</span>
  </label>
</template>

<style scoped src="./field.css"></style>

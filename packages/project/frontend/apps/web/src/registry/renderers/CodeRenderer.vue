<script setup lang="ts">
import { computed } from 'vue'
import type { BoxModule, BoxResultSpec } from 'box-bridge'
import { JsonViewer } from 'box-ui'

const props = defineProps<{ module: BoxModule; result: unknown; spec?: BoxResultSpec }>()

const code = computed(() => {
  const r = props.result as { text?: unknown; language?: unknown } | null
  if (r && typeof r.text === 'string') return r.text
  return JSON.stringify(props.result, null, 2)
})
const language = computed(() => {
  if (props.spec?.language) return props.spec.language as string
  const r = props.result as { language?: unknown } | null
  return r && typeof r.language === 'string' ? r.language : ''
})
</script>

<template>
  <JsonViewer :code="code" :language="language" />
</template>

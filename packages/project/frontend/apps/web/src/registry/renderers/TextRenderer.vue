<script setup lang="ts">
import { computed } from 'vue'
import type { BoxModule, BoxResultSpec } from 'box-bridge'
import { RawViewer } from 'box-ui'

const props = defineProps<{ module: BoxModule; result: unknown; spec?: BoxResultSpec }>()

// 与原 ToolView 一致：优先 result.text 字符串，否则整体 JSON
const text = computed(() => {
  const r = props.result as { text?: unknown } | null
  if (r && typeof r.text === 'string') return r.text
  return JSON.stringify(props.result, null, 2)
})
</script>

<template>
  <RawViewer :code="text" />
</template>

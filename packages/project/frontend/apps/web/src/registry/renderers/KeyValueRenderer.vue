<script setup lang="ts">
import { computed } from 'vue'
import type { BoxModule, BoxResultSpec } from 'box-bridge'
import { KeyValueEditor } from 'box-ui'

const props = defineProps<{ module: BoxModule; result: unknown; spec?: BoxResultSpec }>()

// result.entries 或普通对象 → 键值条目
const entries = computed(() => {
  const r = props.result as { entries?: unknown } | null
  if (Array.isArray(r?.entries)) return r.entries as never[]
  const obj = (props.result ?? {}) as Record<string, unknown>
  return Object.entries(obj)
    .filter(([k]) => k !== 'ok' && k !== 'valid')
    .map(([key, value]) => ({
      key,
      value: typeof value === 'string' ? value : JSON.stringify(value),
    }))
})
</script>

<template>
  <KeyValueEditor :entries="entries" :editable="false" />
</template>

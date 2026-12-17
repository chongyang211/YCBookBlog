<script setup lang="ts">
import { computed } from 'vue'
import type { BoxModule, BoxResultSpec } from 'box-bridge'
import { DataTable } from 'box-ui'

const props = defineProps<{ module: BoxModule; result: unknown; spec?: BoxResultSpec }>()

const columns = computed(() => {
  const cols = (props.result as { columns?: unknown } | null)?.columns
  if (!Array.isArray(cols)) return []
  return cols.map((c) => (typeof c === 'string' ? { key: c } : c)) as never[]
})
const rows = computed(() => {
  const r = (props.result as { rows?: unknown } | null)?.rows
  return Array.isArray(r) ? (r as never[]) : []
})
</script>

<template>
  <DataTable :columns="columns" :rows="rows" />
</template>

<script setup lang="ts">
import { computed } from 'vue'
import type { BoxModule, BoxResultSpec } from 'box-bridge'
import { DataTable, JsonTree, JsonViewer, StatusBadge } from 'box-ui'

const props = defineProps<{ module: BoxModule; result: unknown; spec?: BoxResultSpec }>()

const r = computed(() => (props.result ?? {}) as Record<string, unknown>)
const status = computed(() => Number(r.value.status) || 0)
const statusText = computed(() => (typeof r.value.statusText === 'string' ? r.value.statusText : ''))
const timeMs = computed(() => (typeof r.value.timeMs === 'number' ? r.value.timeMs : null))
const size = computed(() => (typeof r.value.size === 'number' ? r.value.size : null))

const statusTone = computed(() => {
  if (status.value >= 500) return 'danger'
  if (status.value >= 400) return 'warning'
  if (status.value >= 300) return 'info'
  if (status.value >= 200) return 'success'
  return 'neutral'
})

const headers = computed(() => {
  const h = r.value.headers
  if (Array.isArray(h)) return (h as Array<[string, string]>).map(([k, v]) => ({ key: k, value: v }))
  if (h && typeof h === 'object') {
    return Object.entries(h as Record<string, string>).map(([key, value]) => ({ key, value }))
  }
  return []
})

const body = computed(() => (typeof r.value.body === 'string' ? r.value.body : ''))
const bodyJson = computed(() => {
  try {
    return JSON.parse(body.value)
  } catch {
    return null
  }
})
</script>

<template>
  <div class="resp">
    <div class="summary">
      <StatusBadge :tone="statusTone">{{ status }} {{ statusText }}</StatusBadge>
      <span v-if="timeMs !== null" class="meta">{{ timeMs }} ms</span>
      <span v-if="size !== null" class="meta">{{ size }} B</span>
    </div>

    <section>
      <h3 class="label">响应头（{{ headers.length }}）</h3>
      <DataTable :columns="[{ key: 'key', label: '头' }, { key: 'value', label: '值' }]" :rows="headers" />
    </section>

    <section v-if="body">
      <h3 class="label">响应体</h3>
      <JsonTree v-if="bodyJson !== null" :value="bodyJson" />
      <JsonViewer v-else :code="body" />
    </section>
  </div>
</template>

<style scoped>
.resp {
  display: flex;
  flex-direction: column;
  gap: var(--space-3);
}
.summary {
  display: flex;
  align-items: center;
  gap: var(--space-3);
}
.meta {
  font-size: 12px;
  color: var(--text-muted);
  font-family: var(--font-mono);
}
.label {
  margin: 0 0 var(--space-1);
  font-size: 12px;
  font-weight: 500;
  color: var(--text-muted);
}
</style>

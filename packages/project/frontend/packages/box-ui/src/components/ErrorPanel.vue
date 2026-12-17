<script setup lang="ts">
import { ref } from 'vue'
import StatusBadge from './StatusBadge.vue'

const props = withDefaults(
  defineProps<{ title?: string; detail?: string; tone?: 'danger' | 'warning' }>(),
  { title: '处理失败', tone: 'danger' },
)
const open = ref(false)
</script>

<template>
  <div class="panel" :class="props.tone" role="alert">
    <div class="head">
      <StatusBadge :tone="props.tone">{{ props.tone === 'danger' ? '错误' : '注意' }}</StatusBadge>
      <strong>{{ props.title }}</strong>
    </div>
    <div v-if="$slots.default" class="actions"><slot /></div>
    <details v-if="props.detail" :open="open" class="detail" @toggle="open = ($event.target as HTMLDetailsElement).open">
      <summary>详细信息</summary>
      <pre class="mono">{{ props.detail }}</pre>
    </details>
  </div>
</template>

<style scoped>
.panel {
  border: 1px solid color-mix(in srgb, var(--danger) 45%, var(--border));
  background: color-mix(in srgb, var(--danger) 6%, var(--surface));
  border-radius: var(--radius);
  padding: var(--space-3) var(--space-4);
  display: flex;
  flex-direction: column;
  gap: var(--space-2);
}
.panel.warning {
  border-color: color-mix(in srgb, var(--warning) 45%, var(--border));
  background: color-mix(in srgb, var(--warning) 8%, var(--surface));
}
.head {
  display: flex;
  align-items: center;
  gap: var(--space-2);
}
.actions {
  display: flex;
  gap: var(--space-2);
}
.detail summary {
  cursor: pointer;
  font-size: 13px;
  color: var(--text-muted);
}
.mono {
  margin: var(--space-2) 0 0;
  font-family: var(--font-mono);
  font-size: 12px;
  white-space: pre-wrap;
  word-break: break-all;
}
</style>

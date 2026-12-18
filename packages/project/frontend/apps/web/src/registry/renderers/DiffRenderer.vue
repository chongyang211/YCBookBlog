<script setup lang="ts">
import { computed } from 'vue'
import type { BoxModule, BoxResultSpec } from 'box-bridge'
import { DiffViewer } from 'box-ui'

const props = defineProps<{ module: BoxModule; result: unknown; spec?: BoxResultSpec }>()

const changes = computed(() => {
  const r = props.result as { changes?: unknown } | null
  return Array.isArray(r?.changes) ? (r!.changes as never[]) : []
})
const counts = computed(
  () => (props.result as { counts?: Record<string, number> } | null)?.counts,
)
</script>

<template>
  <div class="wrap">
    <p v-if="counts" class="counts">
      <span class="add">新增 {{ counts.added ?? 0 }}</span>
      <span class="del">删除 {{ counts.removed ?? 0 }}</span>
      <span class="chg">变更 {{ counts.changed ?? 0 }}</span>
    </p>
    <DiffViewer :changes="changes" />
  </div>
</template>

<style scoped>
.counts {
  display: flex;
  gap: var(--space-3);
  margin: 0 0 var(--space-2);
  font-size: 12px;
  color: var(--text-muted);
}
.add {
  color: var(--success-text);
}
.del {
  color: var(--danger-text);
}
.chg {
  color: var(--warning-text);
}
</style>

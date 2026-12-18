<script lang="ts">
export interface DiffChange {
  path: string
  kind: 'added' | 'removed' | 'changed'
  from?: unknown
  to?: unknown
}

export default { name: 'DiffViewer' }
</script>

<script setup lang="ts">
import StatusBadge from './StatusBadge.vue'

const props = defineProps<{ changes: DiffChange[] }>()

function fmt(v: unknown): string {
  if (v === undefined) return ''
  const s = typeof v === 'string' ? v : JSON.stringify(v)
  return s.length > 120 ? `${s.slice(0, 120)}…` : s
}

const KIND_LABEL: Record<DiffChange['kind'], string> = {
  added: '新增',
  removed: '删除',
  changed: '变更',
}
const KIND_TONE: Record<DiffChange['kind'], 'success' | 'danger' | 'warning'> = {
  added: 'success',
  removed: 'danger',
  changed: 'warning',
}
</script>

<template>
  <div class="diff">
    <div v-for="(c, i) in props.changes" :key="`${c.path}-${i}`" class="change">
      <StatusBadge :tone="KIND_TONE[c.kind]">{{ KIND_LABEL[c.kind] }}</StatusBadge>
      <code class="path">{{ c.path }}</code>
      <span v-if="c.kind !== 'added'" class="val from">{{ fmt(c.from) }}</span>
      <span v-if="c.kind === 'changed'" class="arrow" aria-hidden="true">→</span>
      <span v-if="c.kind !== 'removed'" class="val to">{{ fmt(c.to) }}</span>
    </div>
    <div v-if="!props.changes.length" class="same">两者一致，没有差异。</div>
  </div>
</template>

<style scoped>
.diff {
  display: flex;
  flex-direction: column;
  gap: var(--space-1);
  font-size: 13px;
}
.change {
  display: flex;
  align-items: baseline;
  gap: var(--space-2);
  padding: 4px 8px;
  border-radius: var(--radius-sm);
}
.change:nth-child(2n) {
  background: var(--surface-2);
}
.path {
  font-family: var(--font-mono);
  font-size: 12px;
  color: var(--text);
  word-break: break-all;
}
.val {
  font-family: var(--font-mono);
  font-size: 12px;
  word-break: break-all;
}
.from {
  color: var(--danger-text);
  text-decoration: line-through;
}
.to {
  color: var(--success-text);
}
.arrow {
  color: var(--text-muted);
}
.same {
  color: var(--text-muted);
  padding: var(--space-2);
}
</style>

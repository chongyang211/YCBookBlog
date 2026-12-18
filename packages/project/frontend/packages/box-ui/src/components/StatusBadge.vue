<script setup lang="ts">
const props = withDefaults(
  defineProps<{ tone?: 'neutral' | 'info' | 'success' | 'warning' | 'danger' }>(),
  { tone: 'neutral' },
)
</script>

<template>
  <span class="badge" :class="props.tone"><slot /></span>
</template>

<style scoped>
.badge {
  display: inline-flex;
  align-items: center;
  padding: 1px 8px;
  border-radius: 999px;
  font-size: 11px;
  font-weight: 500;
  line-height: 18px;
  white-space: nowrap;
}
.neutral {
  background: var(--surface-2);
  color: var(--text-muted);
}
.info {
  background: var(--accent-soft);
  color: var(--accent);
}
.success {
  background: color-mix(in srgb, var(--success) 14%, transparent);
  color: var(--success-text);
}
.warning {
  background: color-mix(in srgb, var(--warning) 16%, transparent);
  color: var(--warning-text);
}
.danger {
  background: color-mix(in srgb, var(--danger) 14%, transparent);
  color: var(--danger-text);
}
</style>

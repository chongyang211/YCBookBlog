<script setup lang="ts">
import StatusBadge from './StatusBadge.vue'

const props = withDefaults(
  defineProps<{ message: string; detail?: string; tone?: 'warning' | 'danger' }>(),
  { tone: 'warning' },
)
</script>

<template>
  <div class="banner" :class="props.tone" role="note">
    <StatusBadge :tone="props.tone">{{ props.tone === 'danger' ? '不可用' : '受限' }}</StatusBadge>
    <span class="msg">{{ props.message }}</span>
    <span v-if="props.detail" class="detail">{{ props.detail }}</span>
  </div>
</template>

<style scoped>
.banner {
  display: flex;
  align-items: center;
  gap: var(--space-2);
  flex-wrap: wrap;
  padding: var(--space-2) var(--space-3);
  border-radius: var(--radius);
  border: 1px solid color-mix(in srgb, var(--warning) 40%, var(--border));
  background: color-mix(in srgb, var(--warning) 8%, var(--surface));
  font-size: 13px;
}
.banner.danger {
  border-color: color-mix(in srgb, var(--danger) 40%, var(--border));
  background: color-mix(in srgb, var(--danger) 6%, var(--surface));
}
.msg {
  font-weight: 500;
}
.detail {
  color: var(--text-muted);
}
</style>

<script setup lang="ts">
const props = defineProps<{ title: string; hint?: string }>()
</script>

<template>
  <div class="empty">
    <p class="title">{{ props.title }}</p>
    <p v-if="props.hint" class="hint">{{ props.hint }}</p>
    <div v-if="$slots.default" class="actions"><slot /></div>
    <slot name="extra" />
  </div>
</template>

<style scoped>
.empty {
  display: flex;
  flex-direction: column;
  align-items: center;
  gap: var(--space-2);
  padding: var(--space-6) var(--space-4);
  text-align: center;
}
.title {
  margin: 0;
  font-size: 15px;
  font-weight: 500;
}
.hint {
  margin: 0;
  font-size: 13px;
  color: var(--text-muted);
  max-width: 480px;
}
.actions {
  display: flex;
  gap: var(--space-2);
  margin-top: var(--space-2);
}
</style>

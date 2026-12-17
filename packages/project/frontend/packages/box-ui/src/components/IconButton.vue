<script setup lang="ts">
const props = withDefaults(defineProps<{ label: string; variant?: 'ghost' | 'secondary' }>(), {
  variant: 'ghost',
})
</script>

<template>
  <button class="ibtn" :class="props.variant" type="button" :aria-label="props.label" :title="props.label">
    <slot />
  </button>
</template>

<style scoped>
.ibtn {
  display: inline-flex;
  align-items: center;
  justify-content: center;
  width: 32px;
  height: 32px;
  border: none;
  border-radius: var(--radius-sm);
  background: transparent;
  color: var(--text-muted);
  cursor: pointer;
  transition:
    background var(--dur-fast) var(--ease),
    color var(--dur-fast) var(--ease);
}
.ibtn:hover {
  background: var(--surface-2);
  color: var(--text);
}
</style>

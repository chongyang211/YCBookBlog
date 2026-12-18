<script setup lang="ts">
const props = withDefaults(
  defineProps<{
    variant?: 'primary' | 'secondary' | 'ghost' | 'danger'
    size?: 'sm' | 'md'
    loading?: boolean
    disabled?: boolean
    type?: 'button' | 'submit'
  }>(),
  { variant: 'primary', size: 'md', type: 'button' },
)
</script>

<template>
  <button
    class="btn"
    :class="[props.variant, props.size]"
    :type="props.type"
    :disabled="props.disabled || props.loading"
    :aria-busy="props.loading ? 'true' : undefined"
  >
    <span v-if="props.loading" class="spinner" aria-hidden="true" />
    <slot />
  </button>
</template>

<style scoped>
.btn {
  display: inline-flex;
  align-items: center;
  gap: var(--space-2);
  border: 1px solid transparent;
  border-radius: var(--radius);
  font-weight: 500;
  cursor: pointer;
  transition:
    background var(--dur-fast) var(--ease),
    border-color var(--dur-fast) var(--ease),
    opacity var(--dur-fast) var(--ease);
}
.btn.md {
  padding: 7px 16px;
  font-size: 14px;
}
.btn.sm {
  padding: 4px 10px;
  font-size: 13px;
}
.btn.primary {
  background: var(--accent);
  color: var(--accent-fg);
}
.btn.primary:hover:not(:disabled) {
  filter: brightness(1.08);
}
.btn.secondary {
  background: var(--surface);
  color: var(--text);
  border-color: var(--border);
}
.btn.secondary:hover:not(:disabled) {
  background: var(--surface-2);
}
.btn.ghost {
  background: transparent;
  color: var(--text-muted);
}
.btn.ghost:hover:not(:disabled) {
  color: var(--text);
  background: var(--surface-2);
}
.btn.danger {
  background: var(--danger);
  color: #fff;
}
.btn:disabled {
  opacity: 0.55;
  cursor: not-allowed;
}
.spinner {
  width: 12px;
  height: 12px;
  border: 2px solid currentColor;
  border-top-color: transparent;
  border-radius: 50%;
  animation: spin 0.8s linear infinite;
}
@keyframes spin {
  to {
    transform: rotate(360deg);
  }
}
</style>

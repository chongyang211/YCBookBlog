<script setup lang="ts">
const props = withDefaults(
  defineProps<{ shape?: 'rect' | 'text'; lines?: number }>(),
  { shape: 'rect', lines: 3 },
)
</script>

<template>
  <div class="sk" :class="props.shape">
    <template v-if="props.shape === 'text'">
      <div v-for="i in props.lines" :key="i" class="line" />
    </template>
    <div v-else class="rect" />
  </div>
</template>

<style scoped>
.sk {
  display: flex;
  flex-direction: column;
  gap: var(--space-2);
}
.line,
.rect {
  background: var(--surface-2);
  border-radius: var(--radius-sm);
  animation: pulse 1.4s ease-in-out infinite;
}
.line {
  height: 14px;
}
.line:nth-child(2n) {
  width: 86%;
}
.rect {
  height: 120px;
}
@keyframes pulse {
  50% {
    opacity: 0.55;
  }
}
</style>

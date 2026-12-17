<script setup lang="ts">
const props = defineProps<{ code: string }>()
</script>

<template>
  <div class="raw">
    <pre class="mono">{{ props.code }}</pre>
  </div>
</template>

<style scoped>
.raw {
  background: var(--surface);
  border: 1px solid var(--border);
  border-radius: var(--radius);
  padding: var(--space-3);
  overflow: auto;
  max-height: 480px;
}
.mono {
  margin: 0;
  font-family: var(--font-mono);
  font-size: 12.5px;
  line-height: 1.55;
  white-space: pre-wrap;
  word-break: break-all;
}
</style>

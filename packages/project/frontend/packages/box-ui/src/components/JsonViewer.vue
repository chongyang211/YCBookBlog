<script setup lang="ts">
import { computed } from 'vue'
import { highlight } from './highlight'

const props = withDefaults(defineProps<{ code: string; language?: string }>(), {
  language: '',
})

const html = computed(() => highlight(props.code, props.language))
</script>

<template>
  <div class="viewer">
    <!-- eslint-disable-next-line vue/no-v-html -->
    <pre class="mono" v-html="html" />
  </div>
</template>

<style scoped>
.viewer {
  background: var(--code-bg);
  color: var(--code-fg);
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
  white-space: pre;
}
.viewer :deep(.tk-str) {
  color: #a5d6ff;
}
.viewer :deep(.tk-num) {
  color: #f0b6a0;
}
.viewer :deep(.tk-kw) {
  color: #ff9ab8;
}
</style>

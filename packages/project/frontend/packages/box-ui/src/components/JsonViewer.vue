<script setup lang="ts">
import { computed } from 'vue'
import { highlight } from './highlight'
import { HIGHLIGHT_LIMIT } from './thresholds'

const props = withDefaults(
  defineProps<{
    code: string
    language?: string
    /** 区域可访问名（<pre role=region>） */
    label?: string
  }>(),
  { language: '', label: '结果' },
)

const oversized = computed(() => props.code.length > HIGHLIGHT_LIMIT)
const html = computed(() => (oversized.value ? '' : highlight(props.code, props.language)))
</script>

<template>
  <div class="viewer">
    <p v-if="oversized" class="degraded" role="note">文本过大（超过 512KB），已关闭语法高亮。</p>
    <!-- eslint-disable-next-line vue/no-v-html -->
    <pre v-if="!oversized" class="mono" role="region" :aria-label="props.label" v-html="html" />
    <pre v-else class="mono" role="region" :aria-label="props.label">{{ props.code }}</pre>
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
.degraded {
  margin: 0 0 var(--space-2);
  font-size: 12px;
  color: var(--warning-text);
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

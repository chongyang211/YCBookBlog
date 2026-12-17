<script setup lang="ts">
import { useId } from 'vue'

const props = defineProps<{ content: string }>()
const fid = useId()
</script>

<template>
  <span class="tip" tabindex="0" :aria-describedby="fid">
    <slot />
    <span :id="fid" role="tooltip" class="bubble">{{ props.content }}</span>
  </span>
</template>

<style scoped>
.tip {
  position: relative;
  display: inline-flex;
}
.bubble {
  position: absolute;
  bottom: calc(100% + 6px);
  left: 50%;
  transform: translateX(-50%);
  background: var(--surface);
  border: 1px solid var(--border);
  color: var(--text);
  font-size: 12px;
  line-height: 1.4;
  padding: 4px 10px;
  border-radius: var(--radius-sm);
  white-space: nowrap;
  max-width: 280px;
  opacity: 0;
  visibility: hidden;
  transition: opacity var(--dur-fast) var(--ease);
  pointer-events: none;
  z-index: 500;
}
.tip:hover .bubble,
.tip:focus-visible .bubble {
  opacity: 1;
  visibility: visible;
}
</style>

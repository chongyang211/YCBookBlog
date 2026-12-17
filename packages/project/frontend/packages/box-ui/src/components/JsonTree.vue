<script setup lang="ts">
import { computed } from 'vue'
import { buildTree } from './json-tree'
import JsonTreeLevel from './JsonTreeLevel.vue'

const props = defineProps<{ value: unknown }>()
const nodes = computed(() => buildTree(props.value))
</script>

<template>
  <div class="tree">
    <JsonTreeLevel :nodes="nodes" :depth="0" />
  </div>
</template>

<style scoped>
.tree {
  font-family: var(--font-mono);
  font-size: 12.5px;
  line-height: 1.6;
  background: var(--surface);
  border: 1px solid var(--border);
  border-radius: var(--radius);
  padding: var(--space-2) var(--space-3);
  overflow: auto;
  max-height: 480px;
}
</style>

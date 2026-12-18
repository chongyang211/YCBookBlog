<script setup lang="ts">
import { reactive } from 'vue'
import Icon from './Icon.vue'
import { useToast } from './toast'
import type { TreeNode } from './json-tree'

const props = withDefaults(
  defineProps<{ nodes: TreeNode[]; depth?: number; defaultOpenDepth?: number }>(),
  { depth: 0, defaultOpenDepth: 1 },
)

const expanded = reactive(new Set<string>())
for (const n of props.nodes) {
  if (n.children && props.depth < props.defaultOpenDepth) expanded.add(n.path)
}

const { push } = useToast()

async function copyPath(path: string): Promise<void> {
  try {
    await navigator.clipboard.writeText(path)
    push(`已复制 ${path}`)
  } catch {
    push('复制失败', 'danger')
  }
}

function toggle(node: TreeNode): void {
  if (expanded.has(node.path)) expanded.delete(node.path)
  else expanded.add(node.path)
}

function fmt(v: unknown): string {
  if (typeof v === 'string') return `"${v}"`
  return String(v)
}
</script>

<template>
  <template v-for="node in props.nodes" :key="`${props.depth}-${node.path}`">
    <div class="row">
      <button
        v-if="node.children"
        class="caret"
        type="button"
        :aria-expanded="expanded.has(node.path)"
        :aria-label="expanded.has(node.path) ? '折叠' : '展开'"
        @click="toggle(node)"
      >
        <Icon :name="expanded.has(node.path) ? 'chevron-down' : 'chevron-right'" :size="12" />
      </button>
      <span v-else class="caret pad" aria-hidden="true" />
      <span v-if="node.key !== '$'" class="key">{{ node.key }}<span class="colon">:</span></span>
      <span class="type" :class="node.type">{{ node.type }}</span>
      <span v-if="!node.children" class="scalar" :class="node.type">{{ fmt(node.value) }}</span>
      <button
        v-else
        class="copy-path"
        type="button"
        :title="`复制路径 ${node.path}`"
        :aria-label="`复制路径 ${node.path}`"
        @click.stop="copyPath(node.path)"
      >
        <Icon name="copy" :size="12" />
      </button>
    </div>
    <template v-if="node.children && expanded.has(node.path)">
      <div class="level">
        <JsonTreeLevel :nodes="node.children" :depth="props.depth + 1" />
        <div v-if="node.truncated" class="more">还有 {{ node.truncated }} 项未展开</div>
      </div>
    </template>
  </template>
</template>

<script lang="ts">
// 递归自引用
export default { name: 'JsonTreeLevel' }
</script>

<style scoped>
.row {
  display: flex;
  align-items: baseline;
  gap: var(--space-1);
  min-width: max-content;
}
.level {
  padding-left: 16px;
}
.caret {
  display: inline-flex;
  align-items: center;
  border: none;
  background: none;
  color: var(--text-muted);
  cursor: pointer;
  padding: 0 2px;
  flex-shrink: 0;
}
.caret.pad {
  width: 16px;
}
.key {
  color: var(--text);
}
.colon {
  color: var(--text-muted);
  margin-right: 4px;
}
.type {
  font-size: 10px;
  border-radius: 4px;
  padding: 0 4px;
  background: var(--surface-2);
  color: var(--text-muted);
}
.type.object,
.type.array {
  color: var(--accent);
  background: var(--accent-soft);
}
.scalar {
  color: var(--text-muted);
  word-break: break-all;
}
.scalar.string {
  color: var(--success-text);
}
.scalar.number {
  color: var(--warning-text);
}
.scalar.boolean,
.scalar.null {
  color: var(--accent);
}
.copy-path {
  display: inline-flex;
  border: none;
  background: none;
  color: var(--text-muted);
  cursor: pointer;
  opacity: 0;
  padding: 0 2px;
  transition: opacity var(--dur-fast) var(--ease);
}
.row:hover .copy-path,
.copy-path:focus-visible {
  opacity: 1;
}
.more {
  color: var(--text-muted);
  font-size: 11px;
}
</style>

<script setup lang="ts">
// QueuePanel —— 批量队列视图（DEV-23）
// 数据来自 ctx.files 的逐项状态（批量引擎已维护 status/message）；retry 事件预留（retryable 门控）
import { computed } from 'vue'
import type { MediaFileStatus } from '../../core/context'

export interface QueueItem {
  name: string
  status: MediaFileStatus
  message?: string
}

const props = defineProps<{
  items: QueueItem[]
  /** 批量处理进度文案 */
  progress?: string
  /** 是否展示逐项重试按钮（默认 false；接线留 DEV-24） */
  retryable?: boolean
}>()

const emit = defineEmits<{ retry: [index: number] }>()

const STATUS_LABEL: Record<MediaFileStatus, string> = {
  pending: '待处理',
  running: '处理中',
  done: '完成',
  failed: '失败',
  cancelled: '已取消',
}

const visible = computed(() => props.items.length > 1 || props.items.some((i) => i.status !== 'pending'))

const summary = computed(() => {
  const done = props.items.filter((i) => i.status === 'done').length
  const failed = props.items.filter((i) => i.status === 'failed').length
  const parts: string[] = []
  if (done) parts.push(`完成 ${done}`)
  if (failed) parts.push(`失败 ${failed}`)
  return parts.join(' · ')
})
</script>

<template>
  <section v-if="visible" class="queue" aria-label="处理队列">
    <header class="head">
      <h3 class="title">队列（{{ props.items.length }}）</h3>
      <span v-if="summary" class="summary" aria-live="polite">{{ summary }}</span>
      <span v-else-if="props.progress" class="summary">{{ props.progress }}</span>
    </header>
    <ul class="list">
      <li v-for="(it, i) in props.items" :key="`${it.name}-${i}`" class="row" :class="it.status">
        <span class="name" :title="it.name">{{ it.name }}</span>
        <span class="status" :data-status="it.status">{{ STATUS_LABEL[it.status] }}</span>
        <span v-if="it.message" class="msg" :title="it.message">{{ it.message }}</span>
        <button
          v-if="props.retryable && (it.status === 'failed' || it.status === 'cancelled')"
          class="retry"
          type="button"
          @click="emit('retry', i)"
        >
          重试
        </button>
      </li>
    </ul>
  </section>
</template>

<style scoped>
.queue { display: flex; flex-direction: column; gap: var(--space-2); }
.head { display: flex; align-items: baseline; gap: var(--space-2); }
.title { font-size: 13px; font-weight: 600; margin: 0; }
.summary { font-size: 12px; color: var(--text-muted); }
.list { list-style: none; margin: 0; padding: 0; display: flex; flex-direction: column; gap: 2px; }
.row {
  display: flex; align-items: center; gap: var(--space-2);
  font-size: 12px; padding: 3px 8px; border-radius: var(--radius-sm, 6px); background: var(--surface-2);
}
.name { flex: 1; min-width: 0; overflow: hidden; text-overflow: ellipsis; white-space: nowrap; }
.status { flex: none; font-size: 11px; padding: 0 8px; border-radius: 999px; }
.status[data-status='pending'] { color: var(--text-muted); }
.status[data-status='running'] { color: var(--accent); }
.status[data-status='done'] { color: var(--success-text, #16a34a); }
.status[data-status='failed'] { color: var(--danger-text, #dc2626); }
.status[data-status='cancelled'] { color: var(--text-muted); }
.msg { color: var(--danger-text, #dc2626); overflow: hidden; text-overflow: ellipsis; white-space: nowrap; max-width: 40%; }
.retry { flex: none; font-size: 11px; padding: 2px 10px; cursor: pointer; }
</style>

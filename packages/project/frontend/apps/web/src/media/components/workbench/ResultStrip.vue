<script setup lang="ts">
// ResultStrip —— 结果对比带（DEV-23）
// 最新结果的 原→后 指标：体积与节省百分比；两者齐备才渲染（工具自带 note 文案一并列出）
import { computed } from 'vue'
import { fmtBytes } from '../../core/format'
import type { MediaContext } from '../../core/context'

const props = defineProps<{ context: MediaContext }>()

const current = computed(() => props.context.current.value)
const latest = computed(() => props.context.results.value[0] ?? null)

const beforeBytes = computed(() => current.value?.size ?? 0)
const afterBytes = computed(() => latest.value?.blob.size ?? 0)

const saving = computed(() => {
  if (!beforeBytes.value || !afterBytes.value || beforeBytes.value === afterBytes.value) return null
  const pct = Math.round(((beforeBytes.value - afterBytes.value) / beforeBytes.value) * 1000) / 10
  return pct
})

const visible = computed(() => Boolean(current.value && latest.value))
</script>

<template>
  <div v-if="visible" class="strip" role="status">
    <span class="cell">
      <span class="k">{{ latest?.name }}</span>
    </span>
    <span class="cell metrics">
      <span class="m">原 {{ fmtBytes(beforeBytes) }}</span>
      <span class="arrow" aria-hidden="true">→</span>
      <span class="m">后 {{ fmtBytes(afterBytes) }}</span>
      <span v-if="saving !== null" class="delta" :class="{ up: saving < 0 }">
        {{ saving > 0 ? `省 ${saving}%` : `增 ${Math.abs(saving)}%` }}
      </span>
    </span>
    <span v-if="latest?.note" class="cell note">{{ latest.note }}</span>
  </div>
</template>

<style scoped>
.strip {
  display: flex; align-items: center; flex-wrap: wrap; gap: var(--space-2);
  font-size: 12px; padding: 6px 10px; border-radius: var(--radius-sm, 8px);
  background: var(--surface-2);
}
.cell { display: flex; align-items: center; gap: 6px; min-width: 0; }
.k { font-weight: 600; overflow: hidden; text-overflow: ellipsis; white-space: nowrap; }
.metrics { color: var(--text-muted); }
.arrow { color: var(--text-muted); }
.delta { font-weight: 600; color: var(--success-text, #16a34a); }
.delta.up { color: var(--danger-text, #dc2626); }
.note { color: var(--text-muted); overflow: hidden; text-overflow: ellipsis; white-space: nowrap; }
</style>

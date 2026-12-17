<script lang="ts">
export interface TableColumn {
  key: string
  label?: string
  align?: 'left' | 'right'
}

export default { name: 'DataTable' }
</script>

<script setup lang="ts">
import { useToast } from './toast'

const props = defineProps<{ columns: TableColumn[]; rows: Array<Record<string, unknown>> }>()
const { push } = useToast()

async function copyCell(row: number, col: string, v: unknown): Promise<void> {
  try {
    await navigator.clipboard.writeText(String(v ?? ''))
    push(`已复制 ${props.columns.find((c) => c.key === col)?.label ?? col}（第 ${row + 1} 行）`)
  } catch {
    push('复制失败', 'danger')
  }
}
</script>

<template>
  <div class="table-wrap">
    <table class="table">
      <thead>
        <tr>
          <th v-for="c in props.columns" :key="c.key" :class="c.align === 'right' ? 'right' : ''">
            {{ c.label ?? c.key }}
          </th>
        </tr>
      </thead>
      <tbody>
        <tr v-for="(r, i) in props.rows" :key="i">
          <td
            v-for="c in props.columns"
            :key="c.key"
            :class="c.align === 'right' ? 'right' : ''"
            :title="String(r[c.key] ?? '')"
            tabindex="0"
            @click="copyCell(i, c.key, r[c.key])"
            @keydown.enter="copyCell(i, c.key, r[c.key])"
          >
            {{ r[c.key] ?? '' }}
          </td>
        </tr>
      </tbody>
    </table>
    <p class="tip">点击单元格复制（结果 &lt; 500 行时可用）</p>
  </div>
</template>

<style scoped>
.table-wrap {
  overflow: auto;
  max-height: 480px;
}
.table {
  width: 100%;
  border-collapse: collapse;
  font-size: 13px;
}
th,
td {
  text-align: left;
  padding: 6px 10px;
  border-bottom: 1px solid var(--border);
}
th.right,
td.right {
  text-align: right;
}
th {
  color: var(--text-muted);
  font-weight: 500;
  font-size: 12px;
  position: sticky;
  top: 0;
  background: var(--surface);
}
td {
  font-family: var(--font-mono);
  font-size: 12.5px;
  cursor: copy;
  max-width: 420px;
  overflow: hidden;
  text-overflow: ellipsis;
  white-space: nowrap;
}
td:hover {
  background: var(--accent-soft);
}
.tip {
  margin: var(--space-2) 0 0;
  font-size: 11px;
  color: var(--text-muted);
}
</style>

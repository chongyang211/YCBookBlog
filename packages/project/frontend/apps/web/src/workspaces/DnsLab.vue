<script setup lang="ts">
// DNS 解析工作台（DEV-10 F3）：DoH 多解析器对比表
// 合规口径：仅限自有或已获授权的目标，不做批量扫描
import { reactive, ref, shallowRef } from 'vue'
import { Button, EmptyState, ErrorPanel, Input, StatusBadge } from 'box-ui'
import { hostInvoke } from '../host/registry'
import { DNS_TYPE_IDS } from 'box-bridge'

const props = defineProps<{
  module: import('box-bridge').BoxModule
  platform?: string
  runnable?: boolean
}>()

const DNS_TYPES = Object.keys(DNS_TYPE_IDS)

const form = reactive({ name: '', type: 'A', resolvers: '' })
const busy = ref(false)
const err = ref('')
const errHint = ref('')
const results = shallowRef<Array<Record<string, unknown>> | null>(null)

async function run(): Promise<void> {
  err.value = ''
  errHint.value = ''
  results.value = null
  if (!form.name.trim()) {
    err.value = '请输入域名'
    return
  }
  busy.value = true
  try {
    results.value = (await hostInvoke(props.module.id, {
      name: form.name.trim(),
      type: form.type,
      ...(form.resolvers.trim() ? { resolvers: form.resolvers } : {}),
    })) as Array<Record<string, unknown>>
  } catch (e: unknown) {
    err.value = e instanceof Error ? e.message : String(e)
    const h = (e as { hint?: string }).hint
    if (h) errHint.value = h
  } finally {
    busy.value = false
  }
}

function rcodeTone(r: Record<string, unknown>): 'success' | 'warning' | 'danger' {
  if (r.ok !== true) return 'danger'
  if (r.nxdomain) return 'warning'
  return 'success'
}

function answersText(r: Record<string, unknown>): string {
  const answers = (r.answers as Array<{ data?: string; ttl?: number }> | undefined) ?? []
  if (!answers.length) return r.ok ? '无记录' : String(r.error ?? '')
  return answers.map((a) => `${a.data ?? ''}${a.ttl != null ? `（TTL ${a.ttl}s）` : ''}`).join('\n')
}
</script>

<template>
  <div class="lab">
    <p class="compliance muted">⚖️ 仅限自有或已获授权的目标；不做批量解析。DoH 默认三家并发对比，单个失败不影响其余。</p>

    <label class="field">域名
      <Input v-model="form.name" placeholder="example.com" @keyup.enter="run" />
    </label>
    <div class="opts">
      <label class="opt">记录类型
        <select v-model="form.type" class="mini-select">
          <option v-for="t in DNS_TYPES" :key="t" :value="t">{{ t }}</option>
        </select>
      </label>
    </div>
    <label class="field">自定义 DoH 端点（每行一个，留空用默认三家）
      <textarea v-model="form.resolvers" rows="3" class="ta mono" placeholder="https://dns.my/resolve" />
    </label>

    <ErrorPanel v-if="err" :title="err" />
    <p v-if="errHint" class="hint">{{ errHint }}</p>
    <Button variant="primary" :disabled="busy || !runnable" @click="run">
      {{ busy ? '解析中…' : '解析' }}
    </Button>

    <EmptyState v-if="!results && !busy && !err" title="输入域名后解析。" hint="结果区展示各解析器的记录、TTL 与耗时对比。" />

    <table v-if="results" class="tbl">
      <thead>
        <tr>
          <th>解析器</th>
          <th>结果</th>
          <th>记录</th>
          <th>耗时</th>
        </tr>
      </thead>
      <tbody>
        <tr v-for="(r, i) in results" :key="i">
          <td class="mono">{{ r.resolver || '—' }}</td>
          <td>
            <StatusBadge :tone="rcodeTone(r)">
              {{ r.ok ? `${r.rcode ?? ''}${r.nxdomain ? '（域名不存在）' : ''}` : '失败' }}
            </StatusBadge>
          </td>
          <td class="mono records">{{ answersText(r) }}</td>
          <td class="mono">{{ r.elapsed_ms }}ms</td>
        </tr>
      </tbody>
    </table>
    <pre v-if="results" class="result mono">{{ JSON.stringify(results, null, 2) }}</pre>
  </div>
</template>

<style scoped>
.lab {
  display: flex;
  flex-direction: column;
  gap: var(--space-3);
}
.compliance {
  font-size: 12px;
  padding: var(--space-2) var(--space-3);
  border: 1px solid var(--border);
  border-radius: var(--radius-sm);
  background: var(--bg-surface);
  margin: 0;
}
.field {
  display: flex;
  flex-direction: column;
  gap: var(--space-1);
  font-size: 12px;
  color: var(--text-muted);
}
.opts {
  display: flex;
  gap: var(--space-4);
  align-items: center;
}
.opt {
  display: flex;
  align-items: center;
  gap: var(--space-2);
  font-size: 12px;
  color: var(--text-muted);
}
.mini-select {
  font-size: 12px;
  padding: 4px 6px;
  border: 1px solid var(--border);
  border-radius: var(--radius-sm);
  background: var(--bg-surface);
  color: var(--text);
}
.ta {
  width: 100%;
  padding: var(--space-2);
  border: 1px solid var(--border);
  border-radius: var(--radius-sm);
  background: var(--bg-surface);
  color: var(--text);
  font-size: 12px;
  resize: vertical;
}
.mono {
  font-family: var(--font-mono, monospace);
}
.result {
  margin: 0;
  padding: var(--space-3);
  border: 1px solid var(--border);
  border-radius: var(--radius-sm);
  background: var(--bg-surface);
  font-size: 12px;
  white-space: pre-wrap;
  word-break: break-all;
  max-height: 320px;
  overflow: auto;
}
.tbl {
  width: 100%;
  border-collapse: collapse;
  font-size: 12px;
}
.tbl th,
.tbl td {
  padding: var(--space-2);
  border: 1px solid var(--border);
  text-align: left;
  vertical-align: top;
}
.records {
  white-space: pre-wrap;
  word-break: break-all;
  max-width: 420px;
}
.hint {
  font-size: 12px;
  color: var(--text-muted);
  margin: 0;
}
</style>

<script setup lang="ts">
// 域名体检工作台（DEV-10 F3）：DNS 概览 + RDAP + 可达性三卡片并行（Web 版）
// 安全头 / TLS / 端口卡片由桌面端提供（spec §8-7 占位）
import { ref, shallowRef } from 'vue'
import { Button, EmptyState, ErrorPanel, Input, StatusBadge } from 'box-ui'
import { hostInvoke } from '../host/registry'

const props = defineProps<{
  module: import('box-bridge').BoxModule
  platform?: string
  runnable?: boolean
}>()

interface CheckupCard {
  ok: boolean
  label: string
  data?: unknown
  error?: string
  elapsed_ms: number
}
interface CheckupResult {
  ok: boolean
  domain: string
  cards: { dns: CheckupCard; rdap: CheckupCard; http: CheckupCard }
  overview: { ok_count: number; total: number; notes: string[] }
}

const CARD_LABELS = { dns: 'DNS 概览', rdap: 'RDAP 注册信息', http: 'HTTP 可达性' } as const

const domain = ref('')
const busy = ref(false)
const err = ref('')
const errHint = ref('')
const result = shallowRef<CheckupResult | null>(null)

async function run(): Promise<void> {
  err.value = ''
  errHint.value = ''
  result.value = null
  if (!domain.value.trim()) {
    err.value = '请输入域名'
    return
  }
  busy.value = true
  try {
    result.value = (await hostInvoke(props.module.id, { domain: domain.value.trim() })) as CheckupResult
  } catch (e: unknown) {
    err.value = e instanceof Error ? e.message : String(e)
    const h = (e as { hint?: string }).hint
    if (h) errHint.value = h
  } finally {
    busy.value = false
  }
}
</script>

<template>
  <div class="lab">
    <p class="compliance muted">⚖️ 仅限自有或已获授权的目标；不做批量检测。三卡片并行执行，单卡片失败不影响其余。</p>

    <label class="field">域名
      <Input v-model="domain" placeholder="example.com" @keyup.enter="run" />
    </label>
    <ErrorPanel v-if="err" :title="err" />
    <p v-if="errHint" class="hint">{{ errHint }}</p>
    <Button variant="primary" :disabled="busy || !runnable" @click="run">
      {{ busy ? '体检中…' : '开始体检' }}
    </Button>

    <EmptyState
      v-if="!result && !busy && !err"
      title="输入域名开始体检。"
      hint="DNS 概览 / RDAP 注册信息 / HTTP 可达性 三卡片并行出结果。"
    />

    <template v-if="result">
      <div class="overview">
        <StatusBadge :tone="result.overview.ok_count === result.overview.total ? 'success' : 'warning'">
          {{ result.overview.ok_count }}/{{ result.overview.total }} 卡片完成
        </StatusBadge>
        <span class="mono muted">{{ result.domain }}</span>
      </div>
      <ul class="notes">
        <li v-for="(n, i) in result.overview.notes" :key="i">{{ n }}</li>
      </ul>

      <div class="cards">
        <section v-for="(card, key) in result.cards" :key="key" class="card">
          <header>
            <StatusBadge :tone="card.ok ? 'success' : 'danger'">{{ card.ok ? '完成' : '失败' }}</StatusBadge>
            <h3>{{ CARD_LABELS[key as keyof typeof CARD_LABELS] }}</h3>
            <span class="muted mono">{{ card.elapsed_ms }}ms</span>
          </header>
          <ErrorPanel v-if="!card.ok" :title="card.error ?? '未知错误'" />
          <pre v-else class="result mono">{{ JSON.stringify(card.data, null, 2) }}</pre>
        </section>
      </div>
    </template>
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
.mono {
  font-family: var(--font-mono, monospace);
}
.muted {
  color: var(--text-muted);
  font-size: 12px;
}
.overview {
  display: flex;
  align-items: center;
  gap: var(--space-3);
}
.notes {
  margin: 0;
  padding-left: var(--space-4);
  color: var(--text-muted);
  font-size: 12px;
}
.cards {
  display: grid;
  grid-template-columns: repeat(auto-fit, minmax(280px, 1fr));
  gap: var(--space-3);
}
.card {
  display: flex;
  flex-direction: column;
  gap: var(--space-2);
  padding: var(--space-3);
  border: 1px solid var(--border);
  border-radius: var(--radius-sm);
  background: var(--bg-surface);
}
.card header {
  display: flex;
  align-items: center;
  gap: var(--space-2);
}
.card h3 {
  margin: 0;
  font-size: 13px;
  flex: 1;
}
.result {
  margin: 0;
  padding: var(--space-2);
  border: 1px solid var(--border);
  border-radius: var(--radius-sm);
  background: var(--bg);
  font-size: 11px;
  white-space: pre-wrap;
  word-break: break-all;
  max-height: 320px;
  overflow: auto;
}
.hint {
  font-size: 12px;
  color: var(--text-muted);
  margin: 0;
}
</style>

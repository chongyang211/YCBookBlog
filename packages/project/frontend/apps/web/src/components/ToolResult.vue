<script setup lang="ts">
import { computed } from 'vue'
import type { BoxModule } from 'box-bridge'
import { ErrorPanel, IconButton, Icon, StatusBadge, useToast } from 'box-ui'
import { normalizeResultType } from 'box-bridge'
import { resolveRenderer } from '../registry/renderers'

const props = defineProps<{ module: BoxModule; result: unknown }>()

const { push } = useToast()

// 业务失败态：{valid:false}/{ok:false} + error → ErrorPanel，不进渲染器
const failure = computed(() => {
  const r = props.result as { valid?: boolean; ok?: boolean; error?: unknown } | null
  const isBad =
    r && (r.valid === false || r.ok === false) && typeof r.error === 'string' && r.error
  return isBad ? (r.error as string) : ''
})

const renderer = computed(() =>
  resolveRenderer(normalizeResultType(props.module.result?.type ?? 'string')),
)

const copyText = computed(() => {
  const r = props.result as Record<string, unknown> | null
  if (!r) return ''
  if (typeof r.text === 'string') return r.text
  if (typeof r.output === 'string') return r.output
  return JSON.stringify(r, null, 2)
})

const showCopy = computed(() => props.module.result?.copyable !== false && !!copyText.value)
const showDownload = computed(
  () => props.module.result?.download === true && !!copyText.value,
)

const downloadExt = computed(() => {
  const lang = props.module.result?.language
  if (lang === 'json') return '.json'
  if (lang === 'xml') return '.xml'
  if (lang === 'yaml') return '.yaml'
  return '.txt'
})

async function copy(): Promise<void> {
  try {
    await navigator.clipboard.writeText(copyText.value)
    push('已复制')
  } catch {
    push('复制失败', 'danger')
  }
}

function download(): void {
  const blob = new Blob([copyText.value], { type: 'text/plain;charset=utf-8' })
  const a = document.createElement('a')
  a.href = URL.createObjectURL(blob)
  a.download = props.module.id + downloadExt.value
  a.click()
  URL.revokeObjectURL(a.href)
}
</script>

<template>
  <section v-if="result !== null && result !== undefined" class="result">
    <div v-if="failure">
      <ErrorPanel title="校验未通过" :detail="failure" />
    </div>
    <template v-else>
      <header class="head">
        <StatusBadge tone="success">结果</StatusBadge>
        <div class="spacer" />
        <IconButton v-if="showCopy" label="复制结果" @click="copy">
          <Icon name="copy" />
        </IconButton>
        <IconButton v-if="showDownload" label="下载结果" @click="download">
          <Icon name="download" />
        </IconButton>
      </header>
      <component :is="renderer" :module="module" :result="result" :spec="module.result" />
    </template>
  </section>
</template>

<style scoped>
.result {
  display: flex;
  flex-direction: column;
  gap: var(--space-2);
  min-width: 0;
}
.head {
  display: flex;
  align-items: center;
  gap: var(--space-2);
}
.spacer {
  flex: 1;
}
</style>

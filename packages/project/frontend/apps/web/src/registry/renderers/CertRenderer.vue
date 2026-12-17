<script setup lang="ts">
import { computed } from 'vue'
import type { BoxModule, BoxResultSpec } from 'box-bridge'
import { StatusBadge } from 'box-ui'

const props = defineProps<{ module: BoxModule; result: unknown; spec?: BoxResultSpec }>()

interface CertLike {
  subject?: string
  issuer?: string
  validFrom?: string
  validTo?: string
  serialNumber?: string
  fingerprint?: string
  signatureAlgorithm?: string
  publicKey?: string
  san?: string[]
  protocol?: string
}

const cert = computed(() => (props.result ?? {}) as CertLike)

const validity = computed(() => {
  const to = cert.value.validTo ? new Date(cert.value.validTo) : null
  if (!to || Number.isNaN(to.getTime())) return null
  const days = Math.ceil((to.getTime() - Date.now()) / 86400000)
  if (days < 0) return { text: `已过期 ${-days} 天`, tone: 'danger' as const }
  if (days <= 30) return { text: `${days} 天内过期`, tone: 'warning' as const }
  return { text: `剩余 ${days} 天`, tone: 'success' as const }
})

const rows = computed(() => {
  const c = cert.value
  return [
    ['主题', c.subject],
    ['颁发者', c.issuer],
    ['生效时间', c.validFrom],
    ['到期时间', c.validTo],
    ['序列号', c.serialNumber],
    ['指纹', c.fingerprint],
    ['签名算法', c.signatureAlgorithm],
    ['公钥', c.publicKey],
    ['协议版本', c.protocol],
  ].filter(([, v]) => v !== undefined && v !== '') as Array<[string, string]>
})
</script>

<template>
  <div class="cert">
    <p v-if="validity" class="validity">
      <StatusBadge :tone="validity.tone">{{ validity.text }}</StatusBadge>
    </p>
    <dl class="fields">
      <template v-for="[k, v] in rows" :key="k">
        <dt>{{ k }}</dt>
        <dd class="mono">{{ v }}</dd>
      </template>
    </dl>
    <div v-if="cert.san?.length" class="san">
      <p class="label">SAN（{{ cert.san.length }}）</p>
      <ul>
        <li v-for="s in cert.san" :key="s" class="mono">{{ s }}</li>
      </ul>
    </div>
  </div>
</template>

<style scoped>
.cert {
  display: flex;
  flex-direction: column;
  gap: var(--space-3);
  font-size: 13px;
}
.validity {
  margin: 0;
}
.fields {
  display: grid;
  grid-template-columns: max-content 1fr;
  gap: var(--space-1) var(--space-3);
  margin: 0;
}
.fields dt {
  color: var(--text-muted);
}
.fields dd {
  margin: 0;
  word-break: break-all;
}
.mono {
  font-family: var(--font-mono);
  font-size: 12.5px;
}
.san .label {
  margin: 0 0 var(--space-1);
  color: var(--text-muted);
  font-size: 12px;
}
.san ul {
  margin: 0;
  padding-left: var(--space-4);
}
</style>

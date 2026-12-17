<script setup lang="ts">
import { computed } from 'vue'
import type { BoxModule, BoxResultSpec } from 'box-bridge'
import { QrCanvas } from 'box-ui'

const props = defineProps<{ module: BoxModule; result: unknown; spec?: BoxResultSpec }>()

const r = computed(() => (props.result ?? {}) as Record<string, unknown>)
const modules = computed(() => (typeof r.value.modules === 'string' ? r.value.modules : ''))
const size = computed(() => Number(r.value.size) || 0)
const version = computed(() => r.value.version)
const ecc = computed(() => r.value.ecc)
</script>

<template>
  <div class="wrap">
    <QrCanvas v-if="modules && size" :modules="modules" :size="size" />
    <p v-if="size" class="meta">
      版本 {{ version }} · {{ size }}×{{ size }} · 纠错 {{ ecc }}
    </p>
    <p class="meta muted">请用手机扫码验证内容。</p>
  </div>
</template>

<style scoped>
.wrap {
  display: flex;
  flex-direction: column;
  gap: var(--space-2);
  align-items: flex-start;
}
.meta {
  margin: 0;
  font-size: 12px;
  color: var(--text-muted);
}
</style>

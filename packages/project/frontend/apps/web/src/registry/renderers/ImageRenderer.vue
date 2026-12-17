<script setup lang="ts">
import { computed } from 'vue'
import type { BoxModule, BoxResultSpec } from 'box-bridge'
import { Icon } from 'box-ui'

const props = defineProps<{ module: BoxModule; result: unknown; spec?: BoxResultSpec }>()

const r = computed(() => (props.result ?? {}) as Record<string, unknown>)
const dataUrl = computed(() => (typeof r.value.dataUrl === 'string' ? r.value.dataUrl : ''))
const url = computed(() => (typeof r.value.url === 'string' ? r.value.url : ''))
const alt = computed(() =>
  typeof r.value.alt === 'string' ? r.value.alt : props.module.title,
)
</script>

<template>
  <div class="wrap">
    <!-- data:/blob: 直接内联展示；http(s) 只给链接按钮，不自动发请求 -->
    <img v-if="dataUrl" :src="dataUrl" :alt="alt" class="img" />
    <a v-else-if="url" class="link" :href="url" target="_blank" rel="noreferrer">
      <Icon name="external" /> 打开图片链接
    </a>
  </div>
</template>

<style scoped>
.wrap {
  display: flex;
  flex-direction: column;
  gap: var(--space-2);
}
.img {
  max-width: 100%;
  max-height: 480px;
  border-radius: var(--radius-sm);
  border: 1px solid var(--border);
}
.link {
  display: inline-flex;
  align-items: center;
  gap: var(--space-1);
  font-size: 13px;
}
</style>

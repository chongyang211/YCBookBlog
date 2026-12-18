<script setup lang="ts">
import { computed } from 'vue'
import type { BoxModule, BoxPlatform } from 'box-bridge'
import { StatusBadge } from 'box-ui'
import { isModuleRunnable } from '../capabilities'
import CapabilityBadges from './CapabilityBadges.vue'
import ModuleIcon from './ModuleIcon.vue'

const props = defineProps<{ module: BoxModule; platform: BoxPlatform; to: string }>()

const runnable = computed(() => isModuleRunnable(props.module, props.platform))
const tags = computed(() => (props.module.tags ?? []).slice(0, 3))
</script>

<template>
  <router-link class="card mod" :class="{ disabled: !runnable }" :to="to">
    <div class="head">
      <ModuleIcon :icon="module.icon" />
      <span class="title">{{ module.title }}</span>
      <StatusBadge v-if="module.badge" tone="info">{{ module.badge }}</StatusBadge>
    </div>
    <p v-if="module.subtitle || module.id" class="sub mono">{{ module.subtitle ?? module.id }}</p>
    <div v-if="tags.length" class="tags">
      <span v-for="t in tags" :key="t" class="tag">{{ t }}</span>
    </div>
    <CapabilityBadges :module="module" :platform="platform" />
    <span v-if="!runnable" class="note">当前端不可用</span>
  </router-link>
</template>

<style scoped>
.card {
  display: flex;
  flex-direction: column;
  gap: var(--space-2);
  padding: var(--space-4);
  background: var(--surface);
  border: 1px solid var(--border);
  border-radius: var(--radius);
  color: var(--text);
  transition:
    border-color var(--dur-fast) var(--ease),
    transform var(--dur-fast) var(--ease),
    opacity var(--dur-fast) var(--ease);
}
.card:hover {
  border-color: var(--accent);
  transform: translateY(-1px);
}
.card.disabled {
  opacity: 0.55;
}
.head {
  display: flex;
  align-items: center;
  gap: var(--space-2);
}
.title {
  font-weight: 600;
  font-size: 14px;
  flex: 1;
}
.sub {
  margin: 0;
  font-size: 12px;
  color: var(--text-muted);
  word-break: break-all;
}
.mono {
  font-family: var(--font-mono);
}
.tags {
  display: flex;
  gap: var(--space-1);
  flex-wrap: wrap;
}
.tag {
  font-size: 11px;
  color: var(--text-muted);
  background: var(--surface-2);
  border-radius: 4px;
  padding: 0 6px;
}
.note {
  font-size: 11px;
  color: var(--danger-text);
}
</style>

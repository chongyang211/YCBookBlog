<script setup lang="ts">
import { computed } from 'vue'
import type { BoxModule, BoxPlatform } from 'box-bridge'
import { StatusBadge } from 'box-ui'
import { computeModuleBadges } from '../capabilities'

const props = defineProps<{ module: BoxModule; platform: BoxPlatform }>()
const badges = computed(() => computeModuleBadges(props.module, props.platform))
</script>

<template>
  <span class="badges">
    <StatusBadge v-for="(b, i) in badges" :key="`${b.text}-${i}`" :tone="b.tone">
      {{ b.text }}
    </StatusBadge>
  </span>
</template>

<style scoped>
.badges {
  display: inline-flex;
  gap: var(--space-1);
  flex-wrap: wrap;
}
</style>

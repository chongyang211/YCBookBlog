<script setup lang="ts">
import { hasIcon, Icon } from 'box-ui'

// manifest 的 icon 字段：命中图标名渲染 SVG，否则当 emoji 文本渲染（旧数据兼容）
const props = defineProps<{ icon?: string; fallback?: string; size?: number }>()
</script>

<template>
  <Icon v-if="hasIcon(props.icon)" :name="props.icon!" :size="props.size ?? 20" />
  <span v-else class="emoji" :style="{ fontSize: `${props.size ?? 20}px` }">
    {{ props.icon ?? props.fallback ?? '🧩' }}
  </span>
</template>

<style scoped>
.emoji {
  line-height: 1;
}
</style>

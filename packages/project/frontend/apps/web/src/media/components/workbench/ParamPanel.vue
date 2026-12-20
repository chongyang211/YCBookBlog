<script setup lang="ts">
// ParamPanel —— 右参数检查器容器（DEV-23）
// 标题 + PresetBar 集成 + 默认插槽（工具参数控件）；可折叠分组/sticky 操作条留 DEV-24
import PresetBar from '../PresetBar.vue'
import type { MediaContext } from '../../core/context'

const props = defineProps<{
  title?: string
  toolId: string
  context: MediaContext
}>()
</script>

<template>
  <aside class="param-panel" aria-label="参数">
    <h3 v-if="props.title" class="title">{{ props.title }}</h3>
    <PresetBar :tool-id="props.toolId" :context="props.context" />
    <div class="controls"><slot /></div>
  </aside>
</template>

<style scoped>
.param-panel { display: flex; flex-direction: column; gap: var(--space-2); min-width: 0; }
.title { font-size: 13px; font-weight: 600; margin: 0; }
.controls { display: flex; flex-direction: column; gap: var(--space-2); }
</style>

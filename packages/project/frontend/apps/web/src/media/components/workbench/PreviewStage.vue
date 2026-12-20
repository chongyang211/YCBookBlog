<script setup lang="ts">
// PreviewStage —— 舞台容器（DEV-23）
// 工具条插槽 + 舞台内容 + 处理进度/取消叠加；不定进度不伪造百分比（文案直显）
const props = defineProps<{
  /** 批量处理进度文案（空串 = 不显示叠加） */
  progress?: string
  /** 进度显示时是否提供取消 */
  canCancel?: boolean
  /** 舞台空态提示 */
  emptyHint?: string
}>()

const emit = defineEmits<{ cancel: [] }>()
</script>

<template>
  <section class="stage" aria-label="预览">
    <div v-if="props.progress" class="overlay">
      <div class="overlay-card" role="status" aria-live="polite">
        <p class="progress-text">{{ props.progress }}</p>
        <button v-if="props.canCancel" class="cancel" type="button" @click="emit('cancel')">取消</button>
      </div>
    </div>
    <div v-if="$slots.toolbar" class="toolbar"><slot name="toolbar" /></div>
    <div class="canvas"><slot /></div>
    <p v-if="!$slots.default && props.emptyHint" class="empty">{{ props.emptyHint }}</p>
  </section>
</template>

<style scoped>
.stage {
  position: relative;
  display: flex;
  flex-direction: column;
  gap: var(--space-2);
  min-height: 240px;
  background: var(--surface-2);
  border-radius: var(--radius-sm, 8px);
  padding: var(--space-3);
}
.toolbar { display: flex; gap: var(--space-2); align-items: center; }
.canvas { display: flex; flex-direction: column; align-items: center; justify-content: center; gap: var(--space-2); flex: 1; min-width: 0; }
.canvas :slotted(*) { max-width: 100%; }
.empty { color: var(--text-muted); font-size: 12px; margin: 0; }
.overlay {
  position: absolute; inset: 0; z-index: 2;
  display: flex; align-items: center; justify-content: center;
  background: color-mix(in srgb, var(--surface-2, #fff) 72%, transparent);
  border-radius: inherit;
}
.overlay-card { display: flex; flex-direction: column; align-items: center; gap: var(--space-2); }
.progress-text { font-size: 13px; margin: 0; }
.cancel { padding: 4px 14px; }
</style>

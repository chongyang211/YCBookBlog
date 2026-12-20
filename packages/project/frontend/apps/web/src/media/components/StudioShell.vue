<script setup lang="ts">
// media/components/StudioShell —— 三族通用工作台壳（DEV-19）
// 左侧分组导航 + 文件槽 + 工具区 + 结果区；把宿主 Studio 创建的统一文件上下文 provide 给工具组件
// 当前工具由路由决定（/t/<id>），导航点击交给宿主 Studio 做 router.replace
import { computed, defineAsyncComponent, provide, shallowRef, watch, type Component } from 'vue'
import { ErrorPanel } from 'box-ui'
import type { MediaContext } from '../core/context'
import { groupTools, resolveTool, type MediaSlot, type MediaTool } from '../core/registry'
import { MEDIA_CONTEXT_KEY } from './context-key'
import FileSlot from './FileSlot.vue'
import PresetBar from './PresetBar.vue'
import ResultList from './ResultList.vue'

const props = defineProps<{
  tools: MediaTool[]
  context: MediaContext
  /** 路由模块 id（可能是工坊入口卡 id，内部回落默认工具） */
  moduleId: string
  defaultToolId: string
  accept: string
  /** 批量类工具的处理进度文案 */
  progress?: string
  /** 工作台级提示（能力降级等） */
  notice?: string
  zipName?: string
  /** 导航区上方的环境说明 */
  caption?: string
  /** 允许粘贴剪贴板图片进文件槽（DEV-20；图片工坊启用） */
  paste?: boolean
  /** 槽位展示名覆盖（DEV-21；如 beautify → 画质与美化 / 音质与效果 / 画面与美化） */
  slotLabels?: Partial<Record<MediaSlot, string>>
}>()

const emit = defineEmits<{ navigate: [id: string] }>()

const tool = computed(() => resolveTool(props.tools, props.moduleId, props.defaultToolId))
const groups = computed(() => groupTools(props.tools, props.slotLabels))

provide(MEDIA_CONTEXT_KEY, props.context)

/* ---- 懒加载工具组件（按 id 缓存，避免重复创建异步包装） ---- */
const lazyCache = new Map<string, Component>()
const lazyComponent = shallowRef<Component | null>(null)
watch(
  tool,
  (t) => {
    if (!t.load) {
      lazyComponent.value = null
      return
    }
    let c = lazyCache.get(t.id)
    if (!c) {
      c = defineAsyncComponent(t.load)
      lazyCache.set(t.id, c)
    }
    lazyComponent.value = c
  },
  { immediate: true },
)
</script>

<template>
  <div class="shell">
    <nav class="nav" aria-label="工具">
      <p v-if="props.caption" class="caption">{{ props.caption }}</p>
      <section v-for="g in groups" :key="g.slot" class="group">
        <h3 class="group-title">{{ g.label }}</h3>
        <button
          v-for="t in g.tools"
          :key="t.id"
          class="item"
          :class="{ active: t.id === tool.id }"
          type="button"
          :title="t.subtitle"
          :aria-current="t.id === tool.id ? 'true' : undefined"
          @click="emit('navigate', t.id)"
        >
          <span class="icon" aria-hidden="true">{{ t.icon }}</span>
          <span class="label">{{ t.title }}</span>
        </button>
      </section>
    </nav>

    <div class="main">
      <FileSlot :accept="props.accept" :progress="props.progress" :context="props.context" :paste="props.paste">
        <template #examples><slot name="examples" /></template>
      </FileSlot>

      <ErrorPanel v-if="props.notice" tone="warning" title="能力提示" :detail="props.notice" />

      <section class="tool" aria-label="tool">
        <header class="tool-head">
          <h2>{{ tool.icon }} {{ tool.title }}</h2>
          <p class="muted">{{ tool.subtitle }}</p>
        </header>
        <PresetBar :tool-id="tool.id" :context="props.context" />
        <component :is="lazyComponent" v-if="lazyComponent" />
        <!-- DEV-23：内联工具的舞台/参数分栏（与 MediaWorkbench 共享槽位契约；.preview/.params 样式留在各 Studio） -->
        <div v-else-if="$slots.stage || $slots.params" class="tool-body">
          <section class="stage-area"><slot name="stage" /></section>
          <aside class="params-area"><slot name="params" /></aside>
        </div>
        <slot v-else />
      </section>

      <ResultList :context="props.context" :zip-name="props.zipName" />
    </div>
  </div>
</template>

<style scoped>
.shell { display: grid; grid-template-columns: 190px 1fr; gap: var(--space-4); align-items: start; }
.nav { display: flex; flex-direction: column; gap: var(--space-3); position: sticky; top: var(--space-3); }
.caption { color: var(--text-muted); font-size: 11px; margin: 0; }
.group { display: flex; flex-direction: column; gap: 2px; }
.group-title { font-size: 11px; font-weight: 500; color: var(--text-muted); margin: 0 0 2px; letter-spacing: 0.02em; }
.item {
  display: flex;
  align-items: center;
  gap: 6px;
  border: 1px solid transparent;
  background: transparent;
  color: var(--text);
  border-radius: var(--radius-sm, 6px);
  padding: 5px 8px;
  cursor: pointer;
  font-size: 13px;
  text-align: left;
}
.item:hover { background: var(--surface-2); }
.item.active { background: var(--accent); color: var(--accent-fg); border-color: var(--accent); }
.icon { font-size: 13px; }
.main { display: flex; flex-direction: column; gap: var(--space-3); min-width: 0; }
.tool { display: flex; flex-direction: column; gap: var(--space-3); }
.tool-head h2 { margin: 0; font-size: 15px; }
.muted { color: var(--text-muted); font-size: 12px; margin: 0; }
/* 舞台/参数两栏（DEV-23；内联工具槽位内容自带 .preview/.params 样式） */
.tool-body { display: grid; grid-template-columns: minmax(0, 1fr) 320px; gap: var(--space-3); align-items: start; }
.stage-area, .params-area { min-width: 0; }
@media (max-width: 960px) {
  .tool-body { grid-template-columns: 1fr; }
}

/* 窄屏规则必须放在基础规则之后：同选择器按书写顺序取胜，写在前面会被后面的基础规则覆盖 */
@media (max-width: 960px) {
  .shell { grid-template-columns: 1fr; }
  /* 单列时导航不再吸附，避免盖住下方工具区；并改为紧凑换行，免得手机上要滑过整列工具才到文件槽（DEV-20 审计） */
  .nav { position: static; flex-direction: row; flex-wrap: wrap; gap: var(--space-1) var(--space-2); }
  .caption { width: 100%; }
  .group { display: contents; }
  .group-title { width: 100%; margin: var(--space-1) 0 2px; }
}
</style>

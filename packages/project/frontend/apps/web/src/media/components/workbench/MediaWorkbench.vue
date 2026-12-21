<script setup lang="ts">
// MediaWorkbench —— 媒体工作台新壳（DEV-23，plan/05 §4.6）
// 三栏：WorkbenchNav / 舞台+队列+对比带+结果列表 / ParamPanel；与 StudioShell 共享 #stage/#params/#examples 槽位契约
// 布局降级：≤1199px 导航收窄 + 参数落舞台下方；<768px 单列（断点与 WorkbenchNav 一致，spec §3.3 登记）
import { computed, defineAsyncComponent, provide, shallowRef, watch, type Component } from 'vue'
import { ErrorPanel } from 'box-ui'
import type { MediaContext } from '../../core/context'
import { groupTools, resolveTool, type MediaSlot, type MediaTool } from '../../core/registry'
import { setWorkbench } from '../../core/workbench-flag'
import { MEDIA_CONTEXT_KEY } from '../context-key'
import FileSlot from '../FileSlot.vue'
import ResultList from '../ResultList.vue'
import ParamPanel from './ParamPanel.vue'
import PreviewStage from './PreviewStage.vue'
import QueuePanel, { type QueueItem } from './QueuePanel.vue'
import ResultStrip from './ResultStrip.vue'
import WorkbenchNav from './WorkbenchNav.vue'

const props = defineProps<{
  tools: MediaTool[]
  context: MediaContext
  moduleId: string
  defaultToolId: string
  accept: string
  progress?: string
  notice?: string
  zipName?: string
  caption?: string
  paste?: boolean
  slotLabels?: Partial<Record<MediaSlot, string>>
  /** 队列是否开放逐项重试（DEV-24 接线，默认关闭） */
  queueRetryable?: boolean
}>()

const emit = defineEmits<{ navigate: [id: string]; cancel: []; queueRetry: [index: number] }>()

const tool = computed(() => resolveTool(props.tools, props.moduleId, props.defaultToolId))
const groups = computed(() => groupTools(props.tools, props.slotLabels))

provide(MEDIA_CONTEXT_KEY, props.context)

/* ---- 懒加载工具组件（与 StudioShell 同策略：按 id 缓存） ---- */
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

/* ---- 队列视图数据：ctx.files → QueueItem ---- */
const queueItems = computed<QueueItem[]>(() =>
  props.context.files.value.map((f) => ({ name: f.file.name, status: f.status, message: f.message })),
)
</script>

<template>
  <div class="wb" aria-label="媒体工作台">
    <header class="topbar">
      <span v-if="props.caption" class="caption">{{ props.caption }}</span>
      <span class="tool-name">{{ tool.icon }} {{ tool.title }}</span>
      <button class="switch" type="button" title="返回旧版工作台界面" @click="setWorkbench(false)">旧版界面</button>
    </header>

    <ErrorPanel v-if="props.notice" tone="warning" title="能力提示" :detail="props.notice" />

    <WorkbenchNav class="nav-col" :groups="groups" :active-id="tool.id" @navigate="emit('navigate', $event)" />

    <div class="main-col">
      <FileSlot :accept="props.accept" :progress="props.progress" :context="props.context" :paste="props.paste">
        <template #examples><slot name="examples" /></template>
      </FileSlot>

      <!-- 舞台：懒加载工具以旧单栏卡片嵌在主栏（DEV-24 迁移），内联工具走 PreviewStage -->
      <div v-if="lazyComponent" class="tool-card">
        <header class="tool-head">
          <h2>{{ tool.icon }} {{ tool.title }}</h2>
          <p class="muted">{{ tool.subtitle }}</p>
        </header>
        <component :is="lazyComponent" />
      </div>
      <PreviewStage
        v-else-if="$slots.stage || $slots.params"
        :progress="props.progress"
        can-cancel
        @cancel="emit('cancel')"
      >
        <slot name="stage" />
      </PreviewStage>
      <slot v-else />

      <ResultStrip :context="props.context" />
      <QueuePanel
        :items="queueItems"
        :progress="props.progress"
        :retryable="props.queueRetryable"
        @retry="emit('queueRetry', $event)"
      />
      <ResultList :context="props.context" :zip-name="props.zipName" />
    </div>

    <ParamPanel
      v-if="$slots.params && !lazyComponent"
      class="params-col"
      :tool-id="tool.id"
      :context="props.context"
      title="参数"
    >
      <slot name="params" />
    </ParamPanel>
  </div>
</template>

<style scoped>
.wb {
  display: grid;
  grid-template-columns: 220px minmax(0, 1fr) 320px;
  grid-template-areas: 'nav main params';
  gap: var(--space-3);
  align-items: start;
}
.nav-col { grid-area: nav; position: sticky; top: var(--space-3); }
.main-col { grid-area: main; display: flex; flex-direction: column; gap: var(--space-3); min-width: 0; }
.params-col { grid-area: params; position: sticky; top: var(--space-3); }

.topbar {
  grid-column: 1 / -1;
  display: flex; align-items: center; gap: var(--space-3);
  padding-bottom: var(--space-2); border-bottom: 1px solid var(--border, #e5e7eb);
}
.caption { color: var(--text-muted); font-size: 11px; margin-right: auto; }
.tool-name { font-size: 14px; font-weight: 600; margin-right: auto; }
.caption + .tool-name { margin-right: 0; }
.switch { font-size: 12px; padding: 3px 10px; cursor: pointer; flex: none; }

.tool-card { display: flex; flex-direction: column; gap: var(--space-3); }
.tool-head h2 { margin: 0; font-size: 15px; }
.muted { color: var(--text-muted); font-size: 12px; margin: 0; }

/* 960–1199：导航收窄为图标列、参数落舞台下方（折叠抽屉态，默认展开） */
@media (max-width: 1199px) and (min-width: 768px) {
  .wb { grid-template-columns: 56px minmax(0, 1fr); grid-template-areas: 'nav main' 'nav params'; }
  .nav-col { position: static; }
}
/* <768：单列，导航横排（WorkbenchNav 内部同断点响应） */
@media (max-width: 767px) {
  .wb { grid-template-columns: 1fr; grid-template-areas: 'nav' 'main' 'params'; }
  .topbar { flex-wrap: wrap; }
  .nav-col { position: static; }
}
</style>

<script setup lang="ts">
import { computed, ref, watch } from 'vue'
import { useRoute } from 'vue-router'
import type { BoxModule } from 'box-bridge'
import { moduleLayout } from 'box-bridge'
import { CapabilityBanner, ResizableSplit, StatusBadge } from 'box-ui'
import { store } from '../store'
import { getBox } from '../box/loader'
import { platform } from '../platform'
import { isModuleRunnable } from '../capabilities'
import { hostInvoke } from '../host/registry'
import { resolveWorkspace } from '../registry/workspaces'
import ToolForm from '../components/ToolForm.vue'
import ToolResult from '../components/ToolResult.vue'
import CapabilityBadges from '../components/CapabilityBadges.vue'
import ModuleIcon from '../components/ModuleIcon.vue'

const route = useRoute()

const mod = computed<BoxModule | null>(
  () => store.manifest?.modules.find((m) => m.id === route.params.moduleId) ?? null,
)

const layout = computed(() => (mod.value ? moduleLayout(mod.value) : { kind: 'form' as const }))
const runnable = computed(() => (mod.value ? isModuleRunnable(mod.value, platform) : false))
const workspace = computed(() => {
  if (layout.value.kind !== 'workspace') return null
  // 已注册才走工作台；未注册回退表单卡片
  return resolveWorkspace(layout.value.id)
})

const busy = ref(false)
const err = ref('')
const result = ref<unknown>(null)
const splitRatio = ref(0.5)

// 路由复用同一 ToolView 组件实例，切换工具时清空上一次的结果与错误
watch(
  () => route.params.moduleId,
  () => {
    busy.value = false
    err.value = ''
    result.value = null
  },
)

async function run(request: Record<string, unknown>): Promise<void> {
  if (!mod.value || busy.value) return
  err.value = ''
  result.value = null
  busy.value = true
  try {
    // 调用分派（spec DEV-10 §8-4）：host 模块走宿主能力桥（异步），core 模块走 wasm（同步）
    result.value =
      mod.value.impl === 'host'
        ? await hostInvoke(mod.value.id, request)
        : (await getBox()).invoke(mod.value.id, request)
  } catch (e: unknown) {
    err.value = e instanceof Error ? e.message : String(e)
    const hint = (e as { hint?: string }).hint
    if (hint) err.value += `（${hint}）`
  } finally {
    busy.value = false
  }
}
</script>

<template>
  <div v-if="store.error" class="state">核心加载失败：{{ store.error }}</div>
  <div v-else-if="!store.ready" class="state">核心加载中…</div>
  <div v-else-if="!mod" class="state">
    工具不存在或已下线。<router-link to="/">回首页</router-link>
  </div>

  <section v-else class="tool">
    <header class="tool-head">
      <div class="title-row">
        <ModuleIcon :icon="mod.icon" />
        <h1>{{ mod.title }}</h1>
        <StatusBadge v-if="mod.badge" tone="info">{{ mod.badge }}</StatusBadge>
        <CapabilityBadges :module="mod" :platform="platform" />
      </div>
      <p class="muted mono">{{ mod.subtitle ?? mod.id }}</p>
    </header>

    <CapabilityBanner
      v-if="!runnable"
      tone="danger"
      message="该工具在当前端不可用"
      :detail="
        mod.platforms?.length
          ? '支持的平台：' + mod.platforms.join(' / ')
          : '所需能力在当前端尚未提供，请使用桌面端。'
      "
    />

    <component
      :is="workspace"
      v-if="workspace"
      :module="mod"
      :platform="platform"
      :runnable="runnable"
    />

    <template v-else-if="layout.kind === 'split'">
      <ResizableSplit v-model:ratio="splitRatio" direction="h">
        <template #first>
          <ToolForm :module="mod" :busy="busy" :disabled="!runnable" :error="err" @run="run" />
        </template>
        <template #second>
          <ToolResult :module="mod" :result="result" />
        </template>
      </ResizableSplit>
    </template>

    <template v-else>
      <!-- form / 未注册 workspace 回退：单栏表单卡片 -->
      <ToolForm :module="mod" :busy="busy" :disabled="!runnable" :error="err" @run="run" />
      <div class="result-area">
        <p v-if="result === null && !err" class="placeholder muted">运行后在结果区查看输出。</p>
        <ToolResult :module="mod" :result="result" />
      </div>
    </template>
  </section>
</template>

<style scoped>
.tool {
  display: flex;
  flex-direction: column;
  gap: var(--space-4);
}
.tool-head .title-row {
  display: flex;
  align-items: center;
  gap: var(--space-2);
  flex-wrap: wrap;
}
.tool-head h1 {
  margin: 0;
  font-size: 18px;
}
.muted {
  color: var(--text-muted);
  font-size: 12px;
  margin: 0;
}
.mono {
  font-family: var(--font-mono);
}
.result-area {
  display: flex;
  flex-direction: column;
  gap: var(--space-2);
}
.placeholder {
  font-size: 13px;
  margin: 0;
}
</style>

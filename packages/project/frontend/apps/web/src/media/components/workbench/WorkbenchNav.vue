<script setup lang="ts">
// WorkbenchNav —— 新壳槽位分组导航（DEV-23）
// 分组可折叠（默认全展开）、当前组高亮、最近使用置顶（localStorage tb.media.recent，上限 5）
import { computed, ref, watch } from 'vue'
import type { MediaToolGroup } from '../../core/registry'

const props = defineProps<{
  groups: MediaToolGroup[]
  activeId: string
}>()

const emit = defineEmits<{ navigate: [id: string] }>()

const RECENT_KEY = 'tb.media.recent'
const RECENT_MAX = 5

function readRecent(): string[] {
  try {
    const raw = JSON.parse(localStorage.getItem(RECENT_KEY) ?? '[]')
    return Array.isArray(raw) ? raw.filter((x): x is string => typeof x === 'string').slice(0, RECENT_MAX) : []
  } catch {
    return []
  }
}

const recent = ref<string[]>(readRecent())
// 最近使用的展示名（id → title 反查）
const recentItems = computed(() =>
  recent.value
    .map((id) => {
      for (const g of props.groups) {
        const t = g.tools.find((x) => x.id === id)
        if (t) return { id, icon: t.icon, title: t.title }
      }
      return null
    })
    .filter((x): x is { id: string; icon: string; title: string } => x !== null),
)

watch(
  () => props.activeId,
  (id) => {
    if (!id || id.endsWith('.studio')) return
    const next = [id, ...recent.value.filter((x) => x !== id)].slice(0, RECENT_MAX)
    if (next.join('|') !== recent.value.join('|')) {
      recent.value = next
      try {
        localStorage.setItem(RECENT_KEY, JSON.stringify(next))
      } catch {
        /* 忽略 */
      }
    }
  },
  { immediate: true },
)

const collapsed = ref<Set<string>>(new Set())
function toggleGroup(slot: string): void {
  const next = new Set(collapsed.value)
  if (next.has(slot)) next.delete(slot)
  else next.add(slot)
  collapsed.value = next
}
</script>

<template>
  <nav class="wb-nav" aria-label="工具">
    <div v-if="recentItems.length" class="recent">
      <p class="wb-caption">最近使用</p>
      <button
        v-for="r in recentItems"
        :key="r.id"
        class="item"
        :class="{ active: r.id === props.activeId }"
        type="button"
        @click="emit('navigate', r.id)"
      >
        <span class="icon" aria-hidden="true">{{ r.icon }}</span>
        <span class="label">{{ r.title }}</span>
      </button>
    </div>

    <section v-for="g in props.groups" :key="g.slot" class="group">
      <button class="group-title" type="button" :aria-expanded="!collapsed.has(g.slot)" @click="toggleGroup(g.slot)">
        <span>{{ g.label }}</span>
        <span class="chev" aria-hidden="true">{{ collapsed.has(g.slot) ? '▸' : '▾' }}</span>
      </button>
      <template v-if="!collapsed.has(g.slot)">
        <button
          v-for="t in g.tools"
          :key="t.id"
          class="item"
          :class="{ active: t.id === props.activeId }"
          type="button"
          :title="t.subtitle"
          :aria-current="t.id === props.activeId ? 'true' : undefined"
          @click="emit('navigate', t.id)"
        >
          <span class="icon" aria-hidden="true">{{ t.icon }}</span>
          <span class="label">{{ t.title }}</span>
        </button>
      </template>
    </section>
  </nav>
</template>

<style scoped>
.wb-nav { display: flex; flex-direction: column; gap: var(--space-3); min-width: 0; }
.wb-caption { color: var(--text-muted); font-size: 11px; margin: 0 0 2px; }
.recent { display: flex; flex-direction: column; gap: 2px; padding-bottom: var(--space-2); border-bottom: 1px solid var(--border, #e5e7eb); }
.group { display: flex; flex-direction: column; gap: 2px; }
.group-title {
  display: flex; align-items: center; justify-content: space-between;
  font-size: 11px; font-weight: 500; color: var(--text-muted);
  letter-spacing: 0.02em; background: transparent; border: none; cursor: pointer;
  padding: 2px 8px 2px 0; text-align: left;
}
.chev { font-size: 9px; }
.item {
  display: flex; align-items: center; gap: 6px;
  border: 1px solid transparent; background: transparent; color: var(--text);
  border-radius: var(--radius-sm, 6px); padding: 5px 8px; cursor: pointer;
  font-size: 13px; text-align: left; min-height: 30px;
}
.item:hover { background: var(--surface-2); }
.item.active { background: var(--accent); color: var(--accent-fg); border-color: var(--accent); }
.icon { font-size: 13px; flex: none; }

/* 断点与 MediaWorkbench 一致（spec §3.3）：<768px 导航横排 chips */
@media (max-width: 767px) {
  .wb-nav { flex-direction: row; flex-wrap: wrap; gap: var(--space-1) var(--space-2); }
  .recent { flex-direction: row; flex-wrap: wrap; border-bottom: none; padding-bottom: 0; }
  .recent .wb-caption { width: 100%; }
  .group { display: contents; }
  .group-title { width: 100%; }
}
</style>

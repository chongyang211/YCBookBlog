<script setup lang="ts">
import { computed, onBeforeUnmount, onMounted, ref, watch } from 'vue'
import type { PaletteItem } from './palette'

const props = defineProps<{ modelValue: boolean; items: PaletteItem[] }>()
const emit = defineEmits<{ 'update:modelValue': [boolean]; select: [PaletteItem] }>()

const query = ref('')
const active = ref(0)

const filtered = computed(() => {
  const q = query.value.trim().toLowerCase()
  if (!q) return props.items
  return props.items.filter(
    (it) =>
      it.title.toLowerCase().includes(q) ||
      (it.keywords ?? []).some((k) => k.toLowerCase().includes(q)),
  )
})

const groups = computed(() => {
  const map = new Map<string, PaletteItem[]>()
  for (const it of filtered.value) {
    const list = map.get(it.group) ?? []
    list.push(it)
    map.set(it.group, list)
  }
  return [...map.entries()]
})

watch([query, () => props.modelValue], () => (active.value = 0))
watch(filtered, (list) => {
  if (active.value >= list.length) active.value = 0
})

function choose(it: PaletteItem): void {
  emit('select', it)
  emit('update:modelValue', false)
}

function onKey(e: KeyboardEvent): void {
  if (!props.modelValue) return
  const list = filtered.value
  if (e.key === 'Escape') {
    emit('update:modelValue', false)
    e.preventDefault()
  } else if (e.key === 'ArrowDown') {
    active.value = Math.min(list.length - 1, active.value + 1)
    e.preventDefault()
  } else if (e.key === 'ArrowUp') {
    active.value = Math.max(0, active.value - 1)
    e.preventDefault()
  } else if (e.key === 'Enter') {
    const it = list[active.value]
    if (it) choose(it)
    e.preventDefault()
  }
}

onMounted(() => window.addEventListener('keydown', onKey))
onBeforeUnmount(() => window.removeEventListener('keydown', onKey))

watch(
  () => props.modelValue,
  (open) => {
    if (open) query.value = ''
  },
)
</script>

<template>
  <Teleport to="body">
    <div v-if="props.modelValue" class="overlay" @click.self="emit('update:modelValue', false)">
      <div class="palette" role="dialog" aria-modal="true" aria-label="命令面板">
        <input
          v-model="query"
          class="search"
          type="text"
          placeholder="搜索工具、分类或命令…"
          aria-label="搜索"
          spellcheck="false"
          autofocus
        />
        <div class="list">
          <template v-if="filtered.length">
            <template v-for="[g, list] in groups" :key="g">
              <div class="group">{{ g }}</div>
              <button
                v-for="it in list"
                :key="it.id"
                class="item"
                :class="{ active: filtered[active]?.id === it.id }"
                type="button"
                @mouseenter="active = filtered.findIndex((x) => x.id === it.id)"
                @click="choose(it)"
              >
                <span class="title">{{ it.title }}</span>
                <span v-if="it.hint" class="hint">{{ it.hint }}</span>
              </button>
            </template>
          </template>
          <div v-else class="none">没有匹配的结果</div>
        </div>
      </div>
    </div>
  </Teleport>
</template>

<style scoped>
.overlay {
  position: fixed;
  inset: 0;
  background: rgb(0 0 0 / 0.4);
  display: flex;
  align-items: flex-start;
  justify-content: center;
  padding: 12vh var(--space-4) var(--space-4);
  z-index: 950;
}
.palette {
  width: min(560px, 94vw);
  background: var(--surface);
  border: 1px solid var(--border);
  border-radius: var(--radius-lg);
  overflow: hidden;
  box-shadow: 0 12px 40px rgb(0 0 0 / 0.18);
}
.search {
  width: 100%;
  border: none;
  outline: none;
  padding: var(--space-3) var(--space-4);
  font-size: 15px;
  background: transparent;
  color: var(--text);
  border-bottom: 1px solid var(--border);
}
.list {
  max-height: 46vh;
  overflow: auto;
  padding: var(--space-2);
}
.group {
  font-size: 11px;
  text-transform: uppercase;
  letter-spacing: 0.05em;
  color: var(--text-muted);
  padding: var(--space-2) var(--space-2) var(--space-1);
}
.item {
  display: flex;
  align-items: baseline;
  justify-content: space-between;
  gap: var(--space-3);
  width: 100%;
  border: none;
  background: none;
  text-align: left;
  padding: 8px var(--space-2);
  border-radius: var(--radius-sm);
  cursor: pointer;
  color: var(--text);
  font-size: 14px;
}
.item.active {
  background: var(--accent-soft);
}
.hint {
  font-size: 12px;
  color: var(--text-muted);
  font-family: var(--font-mono);
}
.none {
  padding: var(--space-4);
  text-align: center;
  color: var(--text-muted);
  font-size: 13px;
}
</style>

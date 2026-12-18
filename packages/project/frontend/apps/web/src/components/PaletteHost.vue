<script setup lang="ts">
import { computed } from 'vue'
import { useRouter } from 'vue-router'
import { CommandPalette, Icon, ThemeToggle, type PaletteItem, type ThemePreference } from 'box-ui'
import { store } from '../store'
import { buildModuleCommands, buildStaticCommands, type ModuleTitleMap } from '../commands'
import { preference, setPreference } from '../theme'
import { useHotkeys } from '../composables/useHotkeys'
import { paletteOpen } from '../palette'

const router = useRouter()

const open = paletteOpen

const items = computed<PaletteItem[]>(() => {
  const titles: ModuleTitleMap = {}
  for (const c of store.manifest?.categories ?? []) titles[c.id] = c.title
  const themeCommands = buildStaticCommands()
  // 主题命令接真实动作
  for (const cmd of themeCommands) {
    if (cmd.id === 'theme:auto') cmd.action = () => setPreference('auto')
    else if (cmd.id === 'theme:light') cmd.action = () => setPreference('light')
    else if (cmd.id === 'theme:dark') cmd.action = () => setPreference('dark')
  }
  return [...buildModuleCommands(store.manifest, titles), ...themeCommands]
})

function onSelect(item: PaletteItem): void {
  if (item.to) router.push(item.to)
  else item.action?.()
}

const { modKey, slash } = useHotkeys()
modKey((e) => {
  e.preventDefault()
  open.value = !open.value
})
slash((e) => {
  e.preventDefault()
  open.value = true
})
</script>

<template>
  <button class="search" type="button" @click="open = true">
    <Icon name="search" />
    <span>搜索工具</span>
    <kbd>⌘K</kbd>
  </button>
  <ThemeToggle :model-value="preference" @update:model-value="setPreference" />
  <CommandPalette v-model="open" :items="items" @select="onSelect" />
</template>

<style scoped>
.search {
  display: inline-flex;
  align-items: center;
  gap: var(--space-2);
  border: 1px solid var(--border);
  background: var(--surface);
  color: var(--text-muted);
  border-radius: var(--radius);
  padding: 6px 12px;
  font-size: 13px;
  cursor: pointer;
  min-width: 180px;
}
.search:hover {
  border-color: var(--accent);
  color: var(--text);
}
kbd {
  margin-left: auto;
  font-family: var(--font-mono);
  font-size: 11px;
  border: 1px solid var(--border);
  border-radius: 4px;
  padding: 0 4px;
  background: var(--surface-2);
}
</style>

<script setup lang="ts">
import { computed, ref, watch } from 'vue'
import { useRoute } from 'vue-router'
import { Icon, Modal } from 'box-ui'
import { store } from '../store'
import { moduleStatus } from 'box-bridge'
import ModuleIcon from './ModuleIcon.vue'
import PaletteHost from './PaletteHost.vue'
import HelpHost from './HelpHost.vue'
import { openPalette } from '../palette'

const route = useRoute()
const drawerOpen = ref(false)
watch(
  () => route.fullPath,
  () => (drawerOpen.value = false),
)

const cats = computed(() =>
  (store.manifest?.categories ?? []).filter((c) => moduleStatus(c) !== 'hidden'),
)

const crumb = computed(() => {
  const parts: Array<{ text: string; to?: string }> = [{ text: '首页', to: '/' }]
  if (route.name === 'category') {
    const cat = store.manifest?.categories.find((c) => c.id === route.params.categoryId)
    if (cat) parts.push({ text: cat.title })
  } else if (route.name === 'tool') {
    const mod = store.manifest?.modules.find((m) => m.id === route.params.moduleId)
    if (mod) {
      const cat = store.manifest?.categories.find((c) => c.id === mod.category)
      if (cat) parts.push({ text: cat.title, to: `/c/${cat.id}` })
      parts.push({ text: mod.title })
    }
  }
  return parts
})
</script>

<template>
  <div class="shell">
    <!-- 左侧窄栏 ≥1200px -->
    <aside class="sidebar">
      <router-link class="logo" to="/"><ModuleIcon icon="🧰" :size="22" /><span>百宝箱</span></router-link>
      <nav class="nav" aria-label="分类">
        <router-link class="nav-item" to="/"><Icon name="home" />首页</router-link>
        <router-link v-for="c in cats" :key="c.id" class="nav-item" :to="`/c/${c.id}`">
          <ModuleIcon :icon="c.icon" :size="16" /><span>{{ c.title }}</span>
        </router-link>
        <router-link class="nav-item settings-link" to="/settings"><Icon name="settings" />设置</router-link>
      </nav>
    </aside>

    <div class="main">
      <!-- 顶栏 -->
      <header class="topbar">
        <button class="burger" type="button" aria-label="打开导航" @click="drawerOpen = true">
          <Icon name="menu" :size="18" />
        </button>
        <nav class="crumb" aria-label="面包屑">
          <template v-for="(p, i) in crumb" :key="i">
            <router-link v-if="p.to && i < crumb.length - 1" :to="p.to">{{ p.text }}</router-link>
            <span v-else>{{ p.text }}</span>
          </template>
        </nav>
        <PaletteHost />
        <HelpHost />
      </header>

      <main class="content">
        <router-view />
        <footer class="foot">百宝箱 · C++ 核心 + wasm · 数据只存在本机</footer>
      </main>
    </div>

    <!-- 窄屏抽屉 -->
    <Modal v-model="drawerOpen" title="分类导航">
      <nav class="drawer-nav" aria-label="导航抽屉">
        <router-link class="nav-item" to="/"><Icon name="home" />首页</router-link>
        <router-link v-for="c in cats" :key="c.id" class="nav-item" :to="`/c/${c.id}`">
          <ModuleIcon :icon="c.icon" :size="16" /><span>{{ c.title }}</span>
        </router-link>
        <router-link class="nav-item" to="/settings"><Icon name="settings" />设置</router-link>
      </nav>
    </Modal>

    <!-- 移动端底部 Tab -->
    <nav class="bottom-tabs" aria-label="底部导航">
      <router-link to="/" aria-label="首页"><Icon name="home" /></router-link>
      <button type="button" aria-label="打开分类" @click="drawerOpen = true">
        <Icon name="grid" />
      </button>
      <button type="button" aria-label="搜索工具" @click="openPalette">
        <Icon name="search" />
      </button>
      <router-link to="/settings" aria-label="设置"><Icon name="settings" /></router-link>
    </nav>
  </div>
</template>

<style scoped>
.shell {
  display: flex;
  min-height: 100vh;
}
.sidebar {
  width: 220px;
  flex-shrink: 0;
  border-right: 1px solid var(--border);
  padding: var(--space-4);
  display: flex;
  flex-direction: column;
  gap: var(--space-4);
  position: sticky;
  top: 0;
  height: 100vh;
  overflow: auto;
}
.logo {
  display: flex;
  align-items: center;
  gap: var(--space-2);
  font-weight: 600;
  font-size: 16px;
  color: var(--text);
}
.nav {
  display: flex;
  flex-direction: column;
  gap: 2px;
}
.nav-item {
  display: flex;
  align-items: center;
  gap: var(--space-2);
  padding: 6px 10px;
  border-radius: var(--radius-sm);
  color: var(--text-muted);
  font-size: 14px;
}
.nav-item:hover {
  background: var(--surface-2);
  color: var(--text);
}
.nav-item.router-link-active {
  background: var(--accent-soft);
  color: var(--accent);
}
.main {
  flex: 1;
  min-width: 0;
  display: flex;
  flex-direction: column;
}
.topbar {
  display: flex;
  align-items: center;
  gap: var(--space-3);
  padding: var(--space-3) var(--space-4);
  border-bottom: 1px solid var(--border);
  position: sticky;
  top: 0;
  background: var(--bg);
  z-index: 50;
}
.topbar :deep(.toggle) {
  margin-left: auto;
}
.burger {
  display: none;
  border: none;
  background: none;
  color: var(--text-muted);
  cursor: pointer;
  padding: 4px;
}
.crumb {
  display: flex;
  gap: var(--space-2);
  font-size: 13px;
  color: var(--text-muted);
  align-items: center;
  white-space: nowrap;
  overflow: hidden;
}
.content {
  flex: 1;
  width: 100%;
  max-width: 1040px;
  margin: 0 auto;
  padding: var(--space-5) var(--space-4) var(--space-6);
}
.foot {
  margin-top: var(--space-6);
  text-align: center;
  font-size: 12px;
  color: var(--text-muted);
}
.drawer-nav {
  display: flex;
  flex-direction: column;
  gap: 2px;
}
.bottom-tabs {
  display: none;
}

@media (max-width: 1199px) {
  .sidebar {
    display: none;
  }
  .burger {
    display: inline-flex;
  }
}
@media (max-width: 767px) {
  .topbar .search {
    display: none;
  }
  .bottom-tabs {
    display: flex;
    position: fixed;
    bottom: 0;
    left: 0;
    right: 0;
    background: var(--surface);
    border-top: 1px solid var(--border);
    z-index: 100;
    padding: var(--space-2);
  }
  .bottom-tabs a,
  .bottom-tabs button {
    flex: 1;
    display: flex;
    align-items: center;
    justify-content: center;
    border: none;
    background: none;
    color: var(--text-muted);
    padding: var(--space-2);
    cursor: pointer;
  }
  .content {
    padding-bottom: 80px;
  }
}
</style>

<script setup lang="ts">
import { computed } from 'vue'
import { moduleStatus } from 'box-bridge'
import { ErrorPanel, Skeleton } from 'box-ui'
import { store } from '../store'
import ModuleIcon from '../components/ModuleIcon.vue'

const cats = computed(() =>
  (store.manifest?.categories ?? []).filter((c) => moduleStatus(c) !== 'hidden'),
)
// 卡片口径不含 ui.hidden（能力已收敛进工作台的模块）
const visibleModules = computed(() => (store.manifest?.modules ?? []).filter((m) => !m.ui?.hidden))
const liveCount = computed(() => visibleModules.value.length)
</script>

<template>
  <header class="hero">
    <h1><ModuleIcon icon="🧰" :size="26" /> 百宝箱</h1>
    <p v-if="store.ready" class="muted">{{ cats.length }} 个分类 · {{ liveCount }} 个模块在线</p>
  </header>

  <div v-if="store.error" class="state">
    <ErrorPanel title="核心加载失败" :detail="store.error">
      <p class="hint">
        提示：wasm 产物由 <code>scripts/build-wasm.sh</code> 生成，请先运行该脚本再启动。
      </p>
    </ErrorPanel>
  </div>

  <div v-else-if="!store.ready" class="state">
    <Skeleton shape="rect" />
    <Skeleton shape="text" :lines="2" />
  </div>

  <section v-else class="grid" aria-label="全部分类">
    <router-link
      v-for="c in cats"
      :key="c.id"
      class="card"
      :to="`/c/${c.id}`"
    >
      <div class="head">
        <ModuleIcon :icon="c.icon" :size="22" />
        <span class="title">{{ c.title }}</span>
        <span v-if="moduleStatus(c) === 'coming'" class="badge">即将上线</span>
      </div>
      <p class="sub">{{ c.subtitle }}</p>
      <p class="count">
        {{ visibleModules.filter((m) => m.category === c.id).length }} 个模块
      </p>
    </router-link>
  </section>
</template>

<style scoped>
.hero h1 {
  display: flex;
  align-items: center;
  gap: var(--space-2);
  margin: 0 0 var(--space-1);
  font-size: 22px;
}
.muted {
  color: var(--text-muted);
  font-size: 13px;
  margin: 0;
}
.state {
  margin-top: var(--space-4);
  display: flex;
  flex-direction: column;
  gap: var(--space-3);
}
.hint {
  font-size: 12px;
  color: var(--text-muted);
}
.hint code {
  font-family: var(--font-mono);
}
.grid {
  margin-top: var(--space-4);
  display: grid;
  grid-template-columns: repeat(auto-fill, minmax(240px, 1fr));
  gap: var(--space-3);
}
.card {
  display: flex;
  flex-direction: column;
  gap: var(--space-2);
  padding: var(--space-4);
  background: var(--surface);
  border: 1px solid var(--border);
  border-radius: var(--radius);
  color: var(--text);
  transition:
    border-color var(--dur-fast) var(--ease),
    transform var(--dur-fast) var(--ease);
}
.card:hover {
  border-color: var(--accent);
  transform: translateY(-1px);
}
.head {
  display: flex;
  align-items: center;
  gap: var(--space-2);
}
.title {
  font-weight: 600;
  flex: 1;
}
.badge {
  font-size: 11px;
  color: var(--warning-text);
  background: color-mix(in srgb, var(--warning) 14%, transparent);
  border-radius: 999px;
  padding: 1px 8px;
}
.sub {
  margin: 0;
  font-size: 12.5px;
  color: var(--text-muted);
}
.count {
  margin: 0;
  font-size: 12px;
  color: var(--text-muted);
  font-family: var(--font-mono);
}
</style>

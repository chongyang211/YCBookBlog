<script setup lang="ts">
import { computed } from 'vue'
import { useRoute } from 'vue-router'
import { moduleStatus } from 'box-bridge'
import { EmptyState } from 'box-ui'
import { store } from '../store'
import { platform } from '../platform'
import ModuleCard from '../components/ModuleCard.vue'
import ModuleIcon from '../components/ModuleIcon.vue'

const route = useRoute()

const cat = computed(
  () => store.manifest?.categories.find((c) => c.id === route.params.categoryId) ?? null,
)
const mods = computed(() =>
  cat.value
    ? (store.manifest?.modules ?? []).filter(
        (m) => m.category === cat.value!.id && !m.ui?.hidden,
      )
    : [],
)

// 按 ui.group 分组（无 group 归「全部」；只有一组时不显示组头）
const groups = computed(() => {
  const map = new Map<string, typeof mods.value>()
  for (const m of mods.value) {
    const g = m.ui?.group ?? '全部'
    const list = map.get(g) ?? []
    list.push(m)
    map.set(g, list)
  }
  return [...map.entries()]
})
</script>

<template>
  <div v-if="store.error" class="state">核心加载失败：{{ store.error }}</div>
  <div v-else-if="!store.ready" class="state">核心加载中…</div>

  <div v-else-if="!cat" class="state">
    分类不存在或已下线。<router-link to="/">回首页</router-link>
  </div>

  <template v-else>
    <header class="cat-head">
      <h1><ModuleIcon :icon="cat.icon" :size="24" /> {{ cat.title }}</h1>
      <p class="muted">{{ cat.subtitle }}</p>
    </header>

    <!-- 网络 / 接口分类合规提示（DEV-10 FR-9 / DEV-11，常驻） -->
    <p v-if="cat.id === 'network' || cat.id === 'api'" class="compliance muted">
      ⚖️ 网络与接口工具仅限自有或已获授权的目标使用；不做批量 / 全网扫描。浏览器跨域限制下部分细节请使用桌面端。
    </p>

    <!-- coming：预告页 -->
    <EmptyState v-if="moduleStatus(cat) === 'coming'" title="敬请期待" hint="这个分类正在路上，首批计划收录：">
      <template #extra>
        <ul class="plan">
          <li v-for="(p, i) in cat.plan ?? []" :key="i">{{ p }}</li>
        </ul>
      </template>
    </EmptyState>

    <!-- hidden：直链说明 -->
    <EmptyState
      v-else-if="moduleStatus(cat) === 'hidden'"
      title="实验室"
      hint="该分类默认隐藏，正式版的设置页可开启。"
    />

    <!-- live：模块卡片列表 -->
    <template v-else-if="mods.length">
      <section
        v-for="[g, list] in groups"
        :key="g"
        class="group"
        :aria-label="groups.length > 1 ? g : '工具列表'"
      >
        <h2 v-if="groups.length > 1 && g !== '全部'" class="group-title">{{ g }}</h2>
        <div class="grid">
          <ModuleCard v-for="m in list" :key="m.id" :module="m" :platform="platform" :to="`/t/${m.id}`" />
        </div>
      </section>
    </template>

    <div v-else class="state">这个分类还没有上线模块，敬请期待。</div>
  </template>
</template>

<style scoped>
.cat-head h1 {
  display: flex;
  align-items: center;
  gap: var(--space-2);
  margin: 0 0 var(--space-1);
  font-size: 20px;
}
.muted {
  color: var(--text-muted);
  font-size: 13px;
  margin: 0;
}
.compliance {
  font-size: 12px;
  padding: var(--space-2) var(--space-3);
  border: 1px solid var(--border);
  border-radius: var(--radius-sm);
  background: var(--bg-surface);
}
.group {
  margin-top: var(--space-4);
}
.group-title {
  font-size: 14px;
  color: var(--text-muted);
  margin: 0 0 var(--space-2);
  font-weight: 500;
}
.grid {
  display: grid;
  grid-template-columns: repeat(auto-fill, minmax(240px, 1fr));
  gap: var(--space-3);
}
.plan {
  margin: 0;
  padding-left: var(--space-4);
  color: var(--text-muted);
  font-size: 13px;
  text-align: left;
}
.state {
  margin-top: var(--space-4);
}
</style>

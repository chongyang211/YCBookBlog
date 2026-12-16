<script setup lang="ts">
import { computed } from 'vue'
import { useRoute } from 'vue-router'
import { store } from '../store'

const route = useRoute()

const cat = computed(
  () => store.manifest?.categories.find((c) => c.id === route.params.categoryId) ?? null,
)
const mods = computed(() =>
  cat.value ? (store.manifest?.modules ?? []).filter((m) => m.category === cat.value!.id) : [],
)
</script>

<template>
  <header class="topbar">
    <router-link class="back" to="/">← 首页</router-link>
  </header>

  <div v-if="store.error" class="state error">核心加载失败：{{ store.error }}</div>
  <div v-else-if="!store.ready" class="state">核心加载中…</div>

  <div v-else-if="!cat" class="state">分类不存在或已下线。<router-link to="/">回首页</router-link></div>

  <template v-else>
    <header class="cat-head">
      <h1>{{ cat.icon }} {{ cat.title }}</h1>
      <p class="muted">{{ cat.subtitle }}</p>
    </header>

    <!-- coming：预告页（定位一句话 + 计划模块列表） -->
    <div v-if="cat.status === 'coming'" class="state coming-box">
      <p class="big">🔒 敬请期待</p>
      <p class="muted">这个分类正在路上，首批计划收录：</p>
      <ul class="plan">
        <li v-for="(p, i) in cat.plan ?? []" :key="i">{{ p }}</li>
      </ul>
    </div>

    <!-- hidden：默认隐藏，直链进入给说明（设置开关 M2 提供） -->
    <div v-else-if="cat.status === 'hidden'" class="state coming-box">
      <p class="big">🧪 实验室</p>
      <p class="muted">该分类默认隐藏，正式版的设置页可开启。</p>
    </div>

    <!-- live：模块卡片列表 -->
    <section v-else-if="mods.length" class="grid" aria-label="工具列表">
      <router-link v-for="m in mods" :key="m.id" class="card mod" :to="`/t/${m.id}`">
        <div class="title">🧩 {{ m.title }}</div>
        <div class="sub mono">{{ m.id }}</div>
      </router-link>
    </section>

    <div v-else class="state">这个分类还没有上线模块，敬请期待。</div>
  </template>
</template>

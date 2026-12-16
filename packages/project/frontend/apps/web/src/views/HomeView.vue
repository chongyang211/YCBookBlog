<script setup lang="ts">
import { computed } from 'vue'
import { store } from '../store'

// hidden 分类不在首页出现（设置开关是 M2 的事）
const cats = computed(() => store.manifest?.categories.filter((c) => c.status !== 'hidden') ?? [])
const liveCount = computed(() => store.manifest?.modules.length ?? 0)
</script>

<template>
  <header class="topbar">
    <h1>🧰 百宝箱</h1>
    <span v-if="store.ready" class="muted">{{ liveCount }} 个模块在线</span>
  </header>

  <div v-if="store.error" class="state error">
    <p><strong>核心加载失败</strong></p>
    <p class="mono">{{ store.error }}</p>
    <p class="muted">提示：wasm 产物由 scripts/build-wasm.sh 生成，请先运行该脚本再启动。</p>
  </div>

  <div v-else-if="!store.ready" class="state">核心加载中…</div>

  <section v-else class="grid" aria-label="全部分类">
    <router-link
      v-for="c in cats"
      :key="c.id"
      class="card cat"
      :class="{ coming: c.status === 'coming' }"
      :to="`/c/${c.id}`"
    >
      <div class="icon">{{ c.icon }}</div>
      <div class="title">
        {{ c.title }}<span v-if="c.status === 'coming'" class="lock">🔒</span>
      </div>
      <div class="sub">{{ c.subtitle }}</div>
    </router-link>
  </section>
</template>

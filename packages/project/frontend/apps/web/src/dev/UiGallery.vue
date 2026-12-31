<script setup lang="ts">
// 组件演示页（DEV-only，/dev/ui）：box-ui 核心组件的"活文档"
// 目标：让工作区开发者看到现成组件长什么样，降低重复手搓的概率（spec FR-1）
// 用法：pnpm dev 后访问 #/dev/ui；生产构建不注册此路由
import { ref } from 'vue'
import { Button, Input, Segmented, Select, StatusBadge, Tabs } from 'box-ui'

const tab = ref('a')
const seg = ref('list')
const seg2 = ref('b')
const name = ref('')
const url = ref('https://example.com')
const sort = ref('time')

const tabItems = [
  { value: 'a', label: '参数' },
  { value: 'b', label: '结果' },
  { value: 'c', label: '历史' },
]
const segItems = [
  { value: 'list', label: '列表' },
  { value: 'grid', label: '网格' },
  { value: 'table', label: '表格' },
]
const segItems2 = [
  { value: 'a', label: '前' },
  { value: 'b', label: '后' },
]
const sortItems = [
  { value: 'time', label: '按时间' },
  { value: 'name', label: '按名称' },
  { value: 'size', label: '按大小' },
]

const swatches: Array<[string, string]> = [
  ['--accent', '强调'],
  ['--accent-soft', '强调弱底'],
  ['--surface', '面板'],
  ['--surface-2', '次级面'],
  ['--border', '边框'],
  ['--text', '正文'],
  ['--text-muted', '次要文字'],
  ['--success-text', '成功'],
  ['--warning', '警告'],
  ['--danger', '危险'],
]
</script>

<template>
  <div class="gallery">
    <h1>box-ui 组件演示</h1>
    <p class="muted">DEV-only 页面（生产不打包）。新增组件后在此追加展示条目。</p>

    <section>
      <h2>Tabs（内容标签页，下划线风）</h2>
      <Tabs v-model="tab" :items="tabItems" />
      <p class="muted">当前：{{ tab }}</p>
      <h2>Segmented（模式分段）</h2>
      <Segmented v-model="seg" :items="segItems" />
      <div style="height: 8px" />
      <Segmented v-model="seg2" :items="segItems2" />
      <p class="muted">当前：{{ seg }} / {{ seg2 }}</p>
    </section>

    <section>
      <h2>Button</h2>
      <div class="row">
        <Button variant="primary">主要</Button>
        <Button>次要</Button>
        <Button variant="ghost">幽灵</Button>
        <Button disabled>禁用</Button>
        <Button variant="primary" loading>加载中</Button>
      </div>
    </section>

    <section>
      <h2>Input / Select</h2>
      <div class="col">
        <Input v-model="name" label="名称" placeholder="占位提示" />
        <Input v-model="url" type="number" label="数字输入" />
        <Select v-model="sort" label="排序" :options="sortItems" />
      </div>
    </section>

    <section>
      <h2>StatusBadge</h2>
      <div class="row">
        <StatusBadge>neutral</StatusBadge>
        <StatusBadge tone="info">info</StatusBadge>
        <StatusBadge tone="success">success</StatusBadge>
        <StatusBadge tone="warning">warning</StatusBadge>
        <StatusBadge tone="danger">danger</StatusBadge>
      </div>
    </section>

    <section>
      <h2>tokens 色板</h2>
      <div class="swatches">
        <figure v-for="[v, label] in swatches" :key="v">
          <span class="chip" :style="{ background: `var(${v})` }" />
          <figcaption class="muted">{{ v }}<br />{{ label }}</figcaption>
        </figure>
      </div>
    </section>
  </div>
</template>

<style scoped>
.gallery { display: flex; flex-direction: column; gap: var(--space-5); max-width: 760px; margin: 0 auto; padding: var(--space-5) var(--space-4); }
.gallery h1 { font-size: 20px; margin: 0; }
.gallery h2 { font-size: 14px; margin: var(--space-4) 0 var(--space-2); }
section { border: 1px solid var(--border); border-radius: var(--radius-lg); padding: var(--space-3) var(--space-4); background: var(--surface); }
.row { display: flex; gap: var(--space-2); flex-wrap: wrap; align-items: center; }
.col { display: flex; flex-direction: column; gap: var(--space-2); max-width: 320px; }
.swatches { display: grid; grid-template-columns: repeat(auto-fill, minmax(96px, 1fr)); gap: var(--space-2); }
.swatches figure { margin: 0; display: flex; flex-direction: column; gap: 4px; }
.chip { display: block; height: 40px; border-radius: var(--radius-sm); border: 1px solid var(--border); }
.muted { color: var(--text-muted); font-size: 12px; margin: var(--space-1) 0 0; }
</style>

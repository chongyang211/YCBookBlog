<script setup lang="ts">
import { computed, nextTick, reactive, ref, watch } from 'vue'
import { useRoute } from 'vue-router'
import { store } from '../store'
import { getBox } from '../box/loader'
import type { BoxModule } from 'box-bridge'

const route = useRoute()

const mod = computed<BoxModule | null>(
  () => store.manifest?.modules.find((m) => m.id === route.params.moduleId) ?? null,
)

// 表单状态：按 params schema 初始化默认值，切换模块时重建
const form = reactive<Record<string, string | number | boolean>>({})
watch(
  () => mod.value,
  (m) => {
    for (const k of Object.keys(form)) delete form[k]
    if (!m) return
    for (const p of m.params) {
      if (p.default !== undefined) form[p.name] = p.default
      else if (p.options?.length) form[p.name] = p.options[0]
      else if (p.type === 'string') form[p.name] = ''
      else if (p.type === 'int') form[p.name] = p.min ?? 0
      else form[p.name] = false
    }
  },
  { immediate: true },
)

const busy = ref(false)
const err = ref('')
const result = ref<any>(null)
const copied = ref(false)

function label(p: { name: string; label?: string }): string {
  return p.label ?? p.name
}

async function run(): Promise<void> {
  if (!mod.value || busy.value) return
  err.value = ''
  result.value = null
  copied.value = false

  const req: Record<string, unknown> = {}
  for (const p of mod.value.params) {
    const v = form[p.name]
    if (p.required && (v === '' || v === undefined)) {
      err.value = `请填写「${label(p)}」`
      return
    }
    if (v === '' && !p.required) continue // 空值不传，核心用默认
    req[p.name] = p.type === 'int' || p.type === 'number' ? Number(v) : v
  }

  busy.value = true
  try {
    result.value = (await getBox()).invoke(mod.value.id, req)
  } catch (e: unknown) {
    err.value = e instanceof Error ? e.message : String(e)
  } finally {
    busy.value = false
  }
}

// 通用结果渲染：优先 text（如 json 的格式化输出），否则整体 JSON
const resultText = computed(() => {
  const r = result.value
  if (r === null || r === undefined) return ''
  if (typeof r.text === 'string') return r.text
  return JSON.stringify(r, null, 2)
})
const resultBad = computed(() => result.value?.valid === false)
const badDetail = computed(() =>
  typeof result.value?.error === 'string' ? result.value.error : '',
)

// qrcode 结果：按 manifest 的 result.type 渲染点阵画布，而不是文本
const resultKind = computed(() => mod.value?.result?.type ?? 'string')
const qrCanvas = ref<HTMLCanvasElement | null>(null)

watch([result, resultKind], async ([r, kind]) => {
  if (kind !== 'qrcode' || !r?.modules) return
  await nextTick()
  const canvas = qrCanvas.value
  if (!canvas) return
  const size = Number(r.size) || 21
  const scale = Math.max(4, Math.floor(320 / size))
  canvas.width = size * scale
  canvas.height = size * scale
  const ctx = canvas.getContext('2d')
  if (!ctx) return
  ctx.fillStyle = '#ffffff'
  ctx.fillRect(0, 0, canvas.width, canvas.height)
  ctx.fillStyle = '#000000'
  const mods: string = r.modules
  for (let y = 0; y < size; y++) {
    for (let x = 0; x < size; x++) {
      if (mods[y * size + x] === '1') ctx.fillRect(x * scale, y * scale, scale, scale)
    }
  }
})

async function copyResult(): Promise<void> {
  if (!resultText.value) return
  await navigator.clipboard.writeText(resultText.value)
  copied.value = true
  setTimeout(() => (copied.value = false), 1500)
}
</script>

<template>
  <header class="topbar">
    <router-link class="back" :to="`/c/${mod?.category ?? ''}`">← 返回分类</router-link>
  </header>

  <div v-if="store.error" class="state error">核心加载失败：{{ store.error }}</div>
  <div v-else-if="!store.ready" class="state">核心加载中…</div>
  <div v-else-if="!mod" class="state">工具不存在或已下线。<router-link to="/">回首页</router-link></div>

  <section v-else class="tool">
    <header class="cat-head">
      <h1>🧩 {{ mod.title }}</h1>
      <p class="muted mono">{{ mod.id }}</p>
    </header>

    <!-- schema 驱动表单：核心 manifest 是唯一事实来源，前端零特判 -->
    <form class="panel" @submit.prevent="run">
      <div v-for="p in mod.params" :key="p.name" class="field">
        <label :for="`f-${p.name}`">
          {{ label(p) }}<span v-if="p.required" class="req">*</span>
        </label>
        <textarea
          v-if="p.type === 'string' && p.multiline"
          :id="`f-${p.name}`"
          v-model="form[p.name] as string"
          rows="10"
          spellcheck="false"
        />
        <select
          v-else-if="p.type === 'string' && p.options?.length"
          :id="`f-${p.name}`"
          v-model="form[p.name] as string"
        >
          <option v-for="opt in p.options" :key="opt" :value="opt">{{ opt }}</option>
        </select>
        <input
          v-else-if="p.type === 'string'"
          :id="`f-${p.name}`"
          v-model="form[p.name] as string"
          type="text"
          spellcheck="false"
        />
        <div v-else-if="p.type === 'int' && p.min !== undefined && p.max !== undefined" class="slider">
          <input
            :id="`f-${p.name}`"
            v-model="form[p.name] as number"
            type="range"
            :min="p.min"
            :max="p.max"
            step="1"
          />
          <output class="muted">{{ form[p.name] }}</output>
        </div>
        <input
          v-else-if="p.type === 'int'"
          :id="`f-${p.name}`"
          v-model="form[p.name] as number"
          type="number"
          :min="p.min"
          :max="p.max"
        />
        <input
          v-else-if="p.type === 'number'"
          :id="`f-${p.name}`"
          v-model="form[p.name] as number"
          type="number"
          step="any"
        />
        <label v-else-if="p.type === 'bool'" class="switch">
          <input
            :id="`f-${p.name}`"
            v-model="form[p.name] as boolean"
            type="checkbox"
          />
          {{ form[p.name] ? '开' : '关' }}
        </label>
      </div>

      <p v-if="err" class="state error inline">{{ err }}</p>
      <button type="submit" :disabled="busy">{{ busy ? '运行中…' : '运行' }}</button>
    </form>

    <!-- 结果区 -->
    <div v-if="resultBad" class="panel bad">
      <p><strong>❌ 校验未通过</strong></p>
      <p class="mono">{{ badDetail }}</p>
    </div>
    <div
      v-else-if="resultKind === 'qrcode' && result?.modules"
      class="panel"
    >
      <div class="panel-head">
        <strong>✅ 结果</strong>
        <span class="muted"
          >版本 {{ result.version }} · {{ result.size }}×{{ result.size }} · 纠错
          {{ result.ecc }}</span
        >
      </div>
      <canvas ref="qrCanvas" class="qrcode"></canvas>
      <p class="muted">请用手机扫码验证内容。</p>
    </div>
    <div v-else-if="resultText" class="panel">
      <div class="panel-head">
        <strong>✅ 结果</strong>
        <button v-if="resultText" class="ghost" type="button" @click="copyResult">
          {{ copied ? '已复制' : '复制' }}
        </button>
      </div>
      <pre class="mono">{{ resultText }}</pre>
    </div>
  </section>
</template>

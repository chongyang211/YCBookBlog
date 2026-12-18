<script setup lang="ts">
// 接口调试工作台（DEV-11 F3）：左集合/历史/环境 │ 中请求构建 │ 右响应
// 合规口径：仅限自有或已获授权的目标；浏览器受 CORS 限制，桌面端能力另行提供
import { computed, reactive, ref } from 'vue'
import { Button, EmptyState, ErrorPanel, Input, StatusBadge } from 'box-ui'
import { hostInvoke } from '../host/registry'
import { getBox } from '../box/loader'
import HttpResponseRenderer from '../registry/renderers/HttpResponseRenderer.vue'
import {
  buildHttpPayload,
  curlResultToForm,
  type ApiRequestForm,
  type ParamRow,
} from './api-client/request-build'
import {
  clearHistory,
  deleteCollection,
  deleteRequest,
  exportAll,
  importAll,
  loadCollections,
  loadEnvironments,
  loadHistory,
  saveEnvironments,
  saveRequest,
  type CollectionEntry,
  type EnvironmentEntry,
  type ApiHistoryEntry,
} from './api-client/store'
import { SNIPPET_LANGS, genSnippet, type SnippetLang } from './api-client/snippet'

const props = defineProps<{
  module: import('box-bridge').BoxModule
  platform?: string
  runnable?: boolean
}>()

const METHODS = ['GET', 'POST', 'PUT', 'PATCH', 'DELETE', 'HEAD', 'OPTIONS']
const AUTH_TYPES = [
  { id: 'none', label: '无' },
  { id: 'basic', label: 'Basic' },
  { id: 'bearer', label: 'Bearer' },
  { id: 'api_key', label: 'API Key' },
] as const

const emptyRow = (): ParamRow => ({ key: '', value: '', enabled: true })

const defaultForm = (): ApiRequestForm => ({
  method: 'GET',
  url: 'https://httpbin.org/get',
  query: [emptyRow()],
  headers: [emptyRow()],
  auth: { type: 'none' },
  bodyType: 'none',
  bodyRaw: '',
  bodyRawLang: 'json',
  bodyForm: [emptyRow()],
})

const form = reactive<ApiRequestForm>(defaultForm())
const requestTab = ref<'params' | 'headers' | 'auth' | 'body'>('params')
const sideTab = ref<'collections' | 'history' | 'envs'>('history')

const busy = ref(false)
const err = ref('')
const errHint = ref('')
const warnings = ref<string[]>([])
// http-response 渲染口径（HttpResponseRenderer 同款形状）
interface DisplayResponse {
  status: number
  statusText: string
  timeMs: number
  size: number
  headers: Array<[string, string]>
  body: string
}
const response = ref<DisplayResponse | null>(null)
const respUrl = ref('')

// ---- 左栏：历史 / 集合 / 环境 ----

const history = ref<ApiHistoryEntry[]>(loadHistory())
const collections = ref<CollectionEntry[]>(loadCollections())
const envs = ref<EnvironmentEntry[]>(loadEnvironments())
const activeEnvId = ref('')
const envText = ref('') // 当前环境 vars，每行 key=value

const activeEnv = computed(() => envs.value.find((e) => e.id === activeEnvId.value) ?? null)
const activeVars = computed<Record<string, string>>(() => activeEnv.value?.vars ?? {})

syncEnvText()

function syncEnvText(): void {
  // 切换环境时把 vars 展开成可编辑文本（key=value 每行一条）
  const cur = activeEnvId.value
  const env = envs.value.find((e) => e.id === cur)
  envText.value = env
    ? Object.entries(env.vars)
        .map(([k, v]) => `${k}=${v}`)
        .join('\n')
    : ''
}

function selectEnv(id: string): void {
  activeEnvId.value = id
  syncEnvText()
}

function applyEnvText(): void {
  const env = envs.value.find((e) => e.id === activeEnvId.value)
  if (!env) return
  const vars: Record<string, string> = {}
  for (const line of envText.value.split('\n')) {
    const t = line.trim()
    if (!t) continue
    const eq = t.indexOf('=')
    if (eq > 0) vars[t.slice(0, eq).trim()] = t.slice(eq + 1)
  }
  env.vars = vars
  envs.value = saveEnvironments(envs.value)
}

function addEnv(): void {
  const env: EnvironmentEntry = { id: `e${Date.now()}`, name: `环境 ${envs.value.length + 1}`, vars: {} }
  envs.value = saveEnvironments([...envs.value, env])
  selectEnv(env.id)
}

function useHistoryItem(h: ApiHistoryEntry): void {
  form.method = h.method
  form.url = h.url
  if (form.method === 'GET' || form.method === 'HEAD') form.bodyType = 'none'
}

function loadIntoForm(entry: { form: ApiRequestForm }): void {
  Object.assign(form, JSON.parse(JSON.stringify(entry.form)))
  response.value = null
  warnings.value = []
}

function removeRequest(col: CollectionEntry, requestId: string): void {
  collections.value = deleteRequest(col.id, requestId)
}

function removeCollection(col: CollectionEntry): void {
  collections.value = deleteCollection(col.id)
}

// ---- 保存请求到集合 ----

const saveColId = ref('') // 空串=新建集合
const saveName = ref('')

function saveCurrent(): void {
  err.value = ''
  const name = saveName.value.trim() || `${form.method} ${form.url}`
  try {
    const cid = saveColId.value || `c${Date.now()}`
    collections.value = saveRequest(cid, {
      id: `r${Date.now()}`,
      name,
      form: JSON.parse(JSON.stringify(form)) as ApiRequestForm,
    })
    saveColId.value = cid
  } catch (e: unknown) {
    err.value = e instanceof Error ? e.message : String(e)
  }
}

// ---- 发送 ----

async function send(): Promise<void> {
  err.value = ''
  errHint.value = ''
  warnings.value = []
  response.value = null
  if (!form.url.trim()) {
    err.value = '请输入请求 URL'
    return
  }
  busy.value = true
  try {
    const res = (await hostInvoke(props.module.id, {
      ...(JSON.parse(JSON.stringify(form)) as ApiRequestForm),
      vars: activeVars.value,
    })) as Record<string, unknown>
    if (Array.isArray(res.warnings)) warnings.value = res.warnings.map(String)
    // 组装 http-response 渲染口径（HttpResponseRenderer 同款形状）
    const body = typeof res.body_text === 'string' ? res.body_text : ''
    response.value = {
      status: Number(res.status) || 0,
      statusText: String(res.status_text ?? ''),
      timeMs: Number(res.elapsed_ms) || 0,
      size: new TextEncoder().encode(body).length,
      headers: Object.entries((res.headers as Record<string, string>) ?? {}),
      body,
    }
    respUrl.value = String(res.url_final ?? form.url)
    history.value = loadHistory()
  } catch (e: unknown) {
    err.value = e instanceof Error ? e.message : String(e)
    const h = (e as { hint?: string }).hint
    if (h) errHint.value = h
  } finally {
    busy.value = false
  }
}

const bodyDisabled = computed(() => form.method === 'GET' || form.method === 'HEAD')

function setBodyType(t: ApiRequestForm['bodyType']): void {
  if (bodyDisabled.value) return
  form.bodyType = t
}

// ---- curl 导入 ----

const curlText = ref('')
const showCurl = ref(false)
const curlErr = ref('')

async function importCurl(): Promise<void> {
  curlErr.value = ''
  if (!curlText.value.trim()) {
    curlErr.value = '请粘贴 curl 命令'
    return
  }
  try {
    const box = await getBox()
    const res = (await Promise.resolve(
      box.invoke('devtools.curl', { op: 'parse', text: curlText.value }),
    )) as { ok?: boolean; request?: Record<string, unknown>; error?: string }
    if (!res.ok || !res.request) throw new Error(res.error ?? 'curl 解析失败')
    Object.assign(form, curlResultToForm(res.request))
    response.value = null
    warnings.value = []
  } catch (e: unknown) {
    curlErr.value = e instanceof Error ? e.message : String(e)
  }
}

// ---- 代码片段 ----

const snippetLang = ref<SnippetLang>('curl')
const snippetText = ref('')
const snippetErr = ref('')

async function genCode(): Promise<void> {
  snippetErr.value = ''
  snippetText.value = ''
  try {
    const { payload } = buildHttpPayload(JSON.parse(JSON.stringify(form)) as ApiRequestForm, activeVars.value)
    snippetText.value = await genSnippet(payload, snippetLang.value)
  } catch (e: unknown) {
    snippetErr.value = e instanceof Error ? e.message : String(e)
  }
}

// ---- 导出 / 导入 ----

const fileInput = ref<HTMLInputElement | null>(null)

function downloadExport(): void {
  const data = JSON.stringify(exportAll(), null, 2)
  const blob = new Blob([data], { type: 'application/json' })
  const a = document.createElement('a')
  a.href = URL.createObjectURL(blob)
  a.download = 'api-client-export.json'
  a.click()
  URL.revokeObjectURL(a.href)
}

async function onImportFile(ev: Event): Promise<void> {
  const file = (ev.target as HTMLInputElement).files?.[0]
  if (!file) return
  err.value = ''
  try {
    const data = JSON.parse(await file.text()) as Parameters<typeof importAll>[0]
    importAll(data)
    collections.value = loadCollections()
    envs.value = loadEnvironments()
  } catch (e: unknown) {
    err.value = e instanceof Error ? e.message : String(e)
  } finally {
    if (fileInput.value) fileInput.value.value = ''
  }
}

function fmtTime(ts: number): string {
  const d = new Date(ts)
  const p = (n: number): string => String(n).padStart(2, '0')
  return `${p(d.getMonth() + 1)}-${p(d.getDate())} ${p(d.getHours())}:${p(d.getMinutes())}`
}
</script>

<template>
  <div class="lab api-lab">
    <p class="compliance muted">
      ⚖️ 仅限自有或已获授权的目标使用。浏览器请求受 CORS 限制：跨域目标可能读不到响应细节（错误提示会给出原因），完整能力由桌面端提供。
    </p>

    <div class="layout">
      <!-- 左栏：历史 / 集合 / 环境 -->
      <aside class="side">
        <div class="side-tabs">
          <button :class="{ on: sideTab === 'history' }" @click="sideTab = 'history'">历史</button>
          <button :class="{ on: sideTab === 'collections' }" @click="sideTab = 'collections'">集合</button>
          <button :class="{ on: sideTab === 'envs' }" @click="sideTab = 'envs'">环境</button>
        </div>

        <div v-if="sideTab === 'history'" class="side-body">
          <button v-if="history.length" class="mini-btn" @click="history = clearHistory()">清空</button>
          <ul class="list">
            <li v-for="h in history" :key="h.ts">
              <button class="item" :title="h.url" @click="useHistoryItem(h)">
                <span class="mono method">{{ h.method }}</span>
                <span class="url">{{ h.url }}</span>
                <span class="muted">{{ fmtTime(h.ts) }}</span>
              </button>
            </li>
          </ul>
          <EmptyState v-if="!history.length" title="暂无历史。" hint="发送请求后记录在这里（不含请求头与请求体）。" />
        </div>

        <div v-else-if="sideTab === 'collections'" class="side-body">
          <ul class="list">
            <li v-for="c in collections" :key="c.id" class="col">
              <div class="col-head">
                <span class="col-name">{{ c.name }}</span>
                <span class="mini-ops">
                  <button class="mini-btn" @click="removeCollection(c)">删集合</button>
                </span>
              </div>
              <ul>
                <li v-for="r in c.requests" :key="r.id" class="req-item">
                  <button class="item" @click="loadIntoForm(r)">
                    <span class="mono method">{{ r.form.method }}</span>
                    <span class="url">{{ r.name }}</span>
                  </button>
                  <button class="mini-btn" @click="removeRequest(c, r.id)">×</button>
                </li>
              </ul>
            </li>
          </ul>
          <EmptyState v-if="!collections.length" title="暂无集合。" hint="在下方「保存请求」把常用请求存进集合。" />
          <div class="save-box">
            <select v-model="saveColId" class="mini-select" aria-label="保存目标集合">
              <option value="">保存到新集合</option>
              <option v-for="c in collections" :key="c.id" :value="c.id">{{ c.name }}</option>
            </select>
            <Input v-model="saveName" placeholder="请求名（默认 方法 URL）" />
            <Button variant="secondary" @click="saveCurrent">保存请求</Button>
            <div class="io-ops">
              <button class="mini-btn" @click="downloadExport">导出</button>
              <button class="mini-btn" @click="fileInput?.click()">导入</button>
              <input ref="fileInput" type="file" accept="application/json,.json" hidden @change="onImportFile" />
            </div>
          </div>
        </div>

        <div v-else class="side-body">
          <div class="env-ops">
            <select :value="activeEnvId" class="mini-select" aria-label="当前环境" @change="selectEnv(($event.target as HTMLSelectElement).value)">
              <option value="">不使用环境</option>
              <option v-for="e in envs" :key="e.id" :value="e.id">{{ e.name }}</option>
            </select>
            <button class="mini-btn" @click="addEnv">新建环境</button>
          </div>
          <template v-if="activeEnv">
            <label class="field">变量（每行 key=value）
              <textarea v-model="envText" rows="8" class="ta mono" placeholder="host=httpbin.org&#10;token=xxx" />
            </label>
            <Button variant="secondary" @click="applyEnvText">应用变量</Button>
            <p class="hint">URL / 请求头值 / Auth / 请求体里的 <code class="mono" v-pre>{{变量名}}</code> 会被替换。</p>
          </template>
          <EmptyState v-else title="未选择环境。" hint="新建环境后可定义 host、token 等变量，供请求插值。" />
        </div>
      </aside>

      <!-- 中栏：请求构建 -->
      <section class="main">
        <div class="req-line">
          <select v-model="form.method" class="mini-select method-select" aria-label="请求方法">
            <option v-for="m in METHODS" :key="m" :value="m">{{ m }}</option>
          </select>
          <Input v-model="form.url" class="url-input" placeholder="https://httpbin.org/get" @keyup.enter="send" />
          <Button variant="primary" :disabled="busy || runnable === false" @click="send">
            {{ busy ? '发送中…' : '发送' }}
          </Button>
        </div>

        <div class="req-tabs">
          <button :class="{ on: requestTab === 'params' }" @click="requestTab = 'params'">Query（{{ form.query.length }}）</button>
          <button :class="{ on: requestTab === 'headers' }" @click="requestTab = 'headers'">Headers（{{ form.headers.length }}）</button>
          <button :class="{ on: requestTab === 'auth' }" @click="requestTab = 'auth'">Auth</button>
          <button :class="{ on: requestTab === 'body' }" @click="requestTab = 'body'">Body</button>
        </div>

        <div v-if="requestTab === 'params'" class="kv-table">
          <div v-for="(r, i) in form.query" :key="i" class="kv-row">
            <input v-model="r.enabled" type="checkbox" />
            <input v-model="r.key" class="cell" placeholder="参数名" />
            <input v-model="r.value" class="cell" placeholder="值" />
            <button class="mini-btn" @click="form.query.splice(i, 1)">×</button>
          </div>
          <button class="mini-btn" @click="form.query.push({ key: '', value: '', enabled: true })">+ 添加参数</button>
        </div>

        <div v-else-if="requestTab === 'headers'" class="kv-table">
          <div v-for="(r, i) in form.headers" :key="i" class="kv-row">
            <input v-model="r.enabled" type="checkbox" />
            <input v-model="r.key" class="cell" placeholder="头名" />
            <input v-model="r.value" class="cell" placeholder="值（支持 {{变量}} 插值）" />
            <button class="mini-btn" @click="form.headers.splice(i, 1)">×</button>
          </div>
          <button class="mini-btn" @click="form.headers.push({ key: '', value: '', enabled: true })">+ 添加请求头</button>
        </div>

        <div v-else-if="requestTab === 'auth'" class="auth-box">
          <select v-model="form.auth.type" class="mini-select" aria-label="认证方式">
            <option v-for="t in AUTH_TYPES" :key="t.id" :value="t.id">{{ t.label }}</option>
          </select>
          <template v-if="form.auth.type === 'basic'">
            <Input v-model="form.auth.user" placeholder="用户名" />
            <Input v-model="form.auth.pass" placeholder="密码" />
          </template>
          <Input v-if="form.auth.type === 'bearer'" v-model="form.auth.token" placeholder="Token" />
          <template v-if="form.auth.type === 'api_key'">
            <Input v-model="form.auth.name" placeholder="参数名（默认 X-API-Key）" />
            <Input v-model="form.auth.key" placeholder="值" />
            <select v-model="form.auth.in" class="mini-select" aria-label="API Key 位置">
              <option value="header">放在 Header</option>
              <option value="query">放在 Query</option>
            </select>
          </template>
          <p class="hint">Auth 生成的凭据只进入本次请求，不会写入历史。</p>
        </div>

        <div v-else class="body-box">
          <p v-if="bodyDisabled" class="hint">GET / HEAD 请求不携带请求体。</p>
          <template v-else>
            <div class="body-types">
              <button :class="{ on: form.bodyType === 'none' }" class="mini-btn" @click="setBodyType('none')">无</button>
              <button :class="{ on: form.bodyType === 'raw' }" class="mini-btn" @click="setBodyType('raw')">raw</button>
              <button :class="{ on: form.bodyType === 'urlencoded' }" class="mini-btn" @click="setBodyType('urlencoded')">form</button>
            </div>
            <template v-if="form.bodyType === 'raw'">
              <select v-model="form.bodyRawLang" class="mini-select" aria-label="请求体格式">
                <option value="json">JSON</option>
                <option value="text">Text</option>
                <option value="xml">XML</option>
                <option value="html">HTML</option>
              </select>
              <textarea v-model="form.bodyRaw" rows="6" class="ta mono" aria-label="请求体内容" placeholder='{"key": "value"}' />
            </template>
            <template v-else-if="form.bodyType === 'urlencoded'">
              <div v-for="(r, i) in form.bodyForm" :key="i" class="kv-row">
                <input v-model="r.enabled" type="checkbox" />
                <input v-model="r.key" class="cell" placeholder="字段名" />
                <input v-model="r.value" class="cell" placeholder="值" />
                <button class="mini-btn" @click="form.bodyForm.splice(i, 1)">×</button>
              </div>
              <button class="mini-btn" @click="form.bodyForm.push({ key: '', value: '', enabled: true })">+ 添加字段</button>
            </template>
          </template>
        </div>

        <!-- curl 导入 / 片段生成 -->
        <div class="aux-ops">
          <button class="mini-btn" @click="showCurl = !showCurl">curl 导入</button>
          <span class="muted sep">|</span>
          <select v-model="snippetLang" class="mini-select" aria-label="片段语言">
            <option v-for="l in SNIPPET_LANGS" :key="l.id" :value="l.id">{{ l.label }}</option>
          </select>
          <button class="mini-btn" @click="genCode">生成片段</button>
        </div>
        <div v-if="showCurl" class="aux-panel">
          <textarea v-model="curlText" rows="3" class="ta mono" aria-label="curl 命令" placeholder="curl -X POST https://x.y/p -H 'Content-Type: application/json' -d '{&quot;a&quot;:1}'" />
          <Button variant="secondary" @click="importCurl">解析并回填</Button>
          <ErrorPanel v-if="curlErr" :title="curlErr" />
        </div>
        <pre v-if="snippetText" class="result mono">{{ snippetText }}</pre>
        <ErrorPanel v-if="snippetErr" :title="snippetErr" />
      </section>

      <!-- 右栏：响应 -->
      <section class="resp-area">
        <ErrorPanel v-if="err" :title="err" />
        <p v-if="errHint" class="hint">{{ errHint }}</p>
        <p v-if="warnings.length" class="hint warn">{{ warnings.join('；') }}</p>
        <EmptyState v-if="!response && !busy && !err" title="发送请求查看响应。" hint="右侧展示状态、响应头与响应体；历史记录在左栏。" />
        <p v-if="response" class="hint">最终 URL：<span class="mono">{{ respUrl }}</span></p>
        <HttpResponseRenderer v-if="response && response.status > 0" :module="module" :result="response" />
        <p v-else-if="response" class="hint">状态 <StatusBadge tone="neutral">{{ response.status }}</StatusBadge>（CORS 限制下浏览器可能拿不到状态码，可换用桌面端）</p>
      </section>
    </div>
  </div>
</template>

<style scoped>
.api-lab {
  display: flex;
  flex-direction: column;
  gap: var(--space-3);
}
.compliance {
  font-size: 12px;
  padding: var(--space-2) var(--space-3);
  border: 1px solid var(--border);
  border-radius: var(--radius-sm);
  background: var(--bg-surface);
  margin: 0;
}
.muted {
  color: var(--text-muted);
}
.mono {
  font-family: var(--font-mono, monospace);
}
.layout {
  display: grid;
  grid-template-columns: 260px minmax(0, 1.2fr) minmax(0, 1fr);
  gap: var(--space-3);
  align-items: start;
}
@media (max-width: 960px) {
  .layout {
    grid-template-columns: 1fr;
  }
}

/* 左栏 */
.side {
  border: 1px solid var(--border);
  border-radius: var(--radius-sm);
  background: var(--bg-surface);
  display: flex;
  flex-direction: column;
  min-height: 320px;
}
.side-tabs {
  display: flex;
  border-bottom: 1px solid var(--border);
}
.side-tabs button {
  flex: 1;
  padding: var(--space-2);
  font-size: 12px;
  border: none;
  background: none;
  color: var(--text-muted);
  cursor: pointer;
  border-bottom: 2px solid transparent;
}
.side-tabs button.on {
  color: var(--text);
  border-bottom-color: var(--primary, var(--text));
  font-weight: 500;
}
.side-body {
  padding: var(--space-2);
  display: flex;
  flex-direction: column;
  gap: var(--space-2);
  max-height: 480px;
  overflow: auto;
}
.list {
  list-style: none;
  margin: 0;
  padding: 0;
  display: flex;
  flex-direction: column;
  gap: 2px;
}
.list ul {
  list-style: none;
  margin: 0;
  padding: 0 var(--space-2);
}
.item {
  display: flex;
  align-items: center;
  gap: var(--space-1);
  width: 100%;
  padding: 4px 6px;
  font-size: 12px;
  border: none;
  background: none;
  color: var(--text);
  cursor: pointer;
  text-align: left;
  border-radius: var(--radius-sm);
}
.item:hover {
  background: var(--bg-hover, rgba(0, 0, 0, 0.05));
}
.method {
  font-size: 11px;
  color: var(--text-muted);
  flex-shrink: 0;
  width: 44px;
}
.url {
  flex: 1;
  overflow: hidden;
  text-overflow: ellipsis;
  white-space: nowrap;
}
.req-item {
  display: flex;
  align-items: center;
  gap: var(--space-1);
}
.req-item .item {
  flex: 1;
  min-width: 0;
}
.col-head {
  display: flex;
  align-items: center;
  justify-content: space-between;
  padding: var(--space-1) var(--space-2);
  font-size: 12px;
  font-weight: 500;
}
.mini-btn {
  font-size: 11px;
  padding: 2px 8px;
  border: 1px solid var(--border);
  border-radius: var(--radius-sm);
  background: var(--bg-surface);
  color: var(--text);
  cursor: pointer;
  flex-shrink: 0;
}
.mini-btn.on {
  border-color: var(--primary, var(--text));
  font-weight: 500;
}
.mini-btn:hover {
  background: var(--bg-hover, rgba(0, 0, 0, 0.05));
}
.mini-select {
  font-size: 12px;
  padding: 4px 6px;
  border: 1px solid var(--border);
  border-radius: var(--radius-sm);
  background: var(--bg-surface);
  color: var(--text);
}
.save-box {
  border-top: 1px solid var(--border);
  padding-top: var(--space-2);
  display: flex;
  flex-direction: column;
  gap: var(--space-2);
}
.io-ops {
  display: flex;
  gap: var(--space-2);
}
.env-ops {
  display: flex;
  gap: var(--space-2);
  align-items: center;
}
.env-ops .mini-select {
  flex: 1;
}

/* 中栏 */
.main {
  display: flex;
  flex-direction: column;
  gap: var(--space-3);
  min-width: 0;
}
.req-line {
  display: flex;
  gap: var(--space-2);
  align-items: center;
}
.method-select {
  width: 100px;
}
.url-input {
  flex: 1;
}
.req-tabs {
  display: flex;
  gap: var(--space-1);
  border-bottom: 1px solid var(--border);
}
.req-tabs button {
  padding: var(--space-2) var(--space-3);
  font-size: 12px;
  border: none;
  background: none;
  color: var(--text-muted);
  cursor: pointer;
  border-bottom: 2px solid transparent;
}
.req-tabs button.on {
  color: var(--text);
  border-bottom-color: var(--primary, var(--text));
  font-weight: 500;
}
.kv-table {
  display: flex;
  flex-direction: column;
  gap: var(--space-1);
}
.kv-row {
  display: flex;
  gap: var(--space-2);
  align-items: center;
}
.kv-row .cell {
  flex: 1;
  font-size: 12px;
  padding: 4px 8px;
  border: 1px solid var(--border);
  border-radius: var(--radius-sm);
  background: var(--bg-surface);
  color: var(--text);
  min-width: 0;
}
.auth-box {
  display: flex;
  flex-direction: column;
  gap: var(--space-2);
  max-width: 360px;
}
.body-types {
  display: flex;
  gap: var(--space-2);
}
.aux-ops {
  display: flex;
  gap: var(--space-2);
  align-items: center;
}
.sep {
  font-size: 12px;
}
.aux-panel {
  display: flex;
  flex-direction: column;
  gap: var(--space-2);
}
.ta {
  width: 100%;
  padding: var(--space-2);
  border: 1px solid var(--border);
  border-radius: var(--radius-sm);
  background: var(--bg-surface);
  color: var(--text);
  font-size: 12px;
  resize: vertical;
}
.field {
  display: flex;
  flex-direction: column;
  gap: var(--space-1);
  font-size: 12px;
  color: var(--text-muted);
}
.result {
  margin: 0;
  padding: var(--space-3);
  border: 1px solid var(--border);
  border-radius: var(--radius-sm);
  background: var(--bg-surface);
  font-size: 12px;
  white-space: pre-wrap;
  word-break: break-all;
  max-height: 280px;
  overflow: auto;
}

/* 右栏 */
.resp-area {
  border: 1px solid var(--border);
  border-radius: var(--radius-sm);
  padding: var(--space-3);
  display: flex;
  flex-direction: column;
  gap: var(--space-3);
  min-height: 320px;
  min-width: 0;
}
.hint {
  font-size: 12px;
  color: var(--text-muted);
  margin: 0;
  word-break: break-all;
}
.warn {
  color: var(--warning, #b8860b);
}
</style>

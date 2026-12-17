<script setup lang="ts">
// json-lab —— JSON 实验室工作台（DEV-7）：左输入 / 右多 tab 结果，操作切换不重复粘贴
import { computed, defineAsyncComponent, reactive, ref, shallowRef } from 'vue'
import {
  Button,
  DataTable,
  DiffViewer,
  EmptyState,
  ErrorPanel,
  Input,
  JsonTree,
  JsonViewer,
  Skeleton,
  StatusBadge,
  Switch,
} from 'box-ui'
import { getBox } from '../box/loader'
import { pushHistory, clearHistory, loadHistory, removeHistory, type HistoryEntry } from './json-lab/history'
import { EXAMPLES } from './json-lab/examples'
import {
  DEFAULT_OPTIONS,
  OPS,
  buildRequest,
  needsWorker,
  opDef,
  type LabOp,
  type LabOptions,
  type ResultTab,
} from './json-lab/ops'
import { validateSchema, type SchemaError } from './json-lab/ajv'

const CodeEditorAsync = defineAsyncComponent({
  loader: () => import('box-ui/CodeEditor'),
  loadingComponent: Skeleton,
})

const props = defineProps<{
  module: import('box-bridge').BoxModule
  platform?: string
  runnable?: boolean
}>()

const op = ref<LabOp>('pretty')
const input = ref('')
const second = ref('')
const opts = reactive<LabOptions>({ ...DEFAULT_OPTIONS })
const busy = ref(false)
const err = ref('')
const result = shallowRef<unknown>(null)
const resultTab = ref<ResultTab>('text')
const schemaErrors = ref<SchemaError[]>([])
const schemaValid = ref(false)

/* 示例与历史 */
const history = ref<HistoryEntry[]>(loadHistory())
function applyExample(name: string): void {
  const ex = EXAMPLES.find((e) => e.name === name)
  if (ex) input.value = ex.text
}
function applyHistory(ts: number): void {
  const entry = history.value.find((e) => e.ts === ts)
  if (entry) {
    input.value = entry.text
    op.value = entry.op as LabOp
  }
}

/* 操作切换：结果与错误清空，输入保持 */
function switchOp(next: LabOp): void {
  op.value = next
  err.value = ''
  result.value = null
  schemaErrors.value = []
  const def = opDef(next)
  resultTab.value = def.resultTabs[0]
}

/* worker 通道（懒创建，单例复用；10s 超时） */
interface TableColumn {
  key: string
  label?: string
  align?: 'left' | 'right'
}

let worker: Worker | null = null
let invokeSeq = 0

function runInWorker(moduleId: string, request: Record<string, unknown>): Promise<unknown> {
  const w = worker ?? new Worker(new URL('./json-lab/box.worker.ts', import.meta.url), { type: 'module' })
  worker = w
  return new Promise((resolve, reject) => {
    const id = ++invokeSeq
    const timer = setTimeout(() => {
      cleanup()
      reject(new Error('worker 执行超时（10s），可尝试拆小输入'))
    }, 10000)
    const onMessage = (e: MessageEvent<{ id: number; result?: unknown; error?: string }>) => {
      if (e.data.id !== id) return
      cleanup()
      if (e.data.error) reject(new Error(e.data.error))
      else resolve(e.data.result)
    }
    function cleanup(): void {
      clearTimeout(timer)
      w.removeEventListener('message', onMessage)
    }
    w.addEventListener('message', onMessage)
    w.postMessage({ id, moduleId, request })
  })
}

async function run(): Promise<void> {
  if (busy.value) return
  if (props.runnable === false) return
  const def = opDef(op.value)
  err.value = ''
  result.value = null
  schemaErrors.value = []
  busy.value = true
  try {
    if (def.moduleId === null) {
      // 宿主 Ajv：schema 校验
      const r = await validateSchema(input.value, second.value)
      if (r.ok) {
        schemaValid.value = r.valid
        schemaErrors.value = r.errors
      } else {
        err.value = r.error
      }
    } else {
      const request = buildRequest(op.value, input.value, second.value, opts)
      if (!request) return
      result.value = needsWorker(op.value, input.value)
        ? await runInWorker(def.moduleId, request)
        : await Promise.resolve(getBox().then((b) => b.invoke(def.moduleId as string, request)))
    }
    if (input.value.trim()) history.value = pushHistory(op.value, input.value)
    // 默认切到第一个结果 tab
    if (!resultTab.value || !def.resultTabs.includes(resultTab.value)) {
      resultTab.value = def.resultTabs[0]
    }
  } catch (e: unknown) {
    err.value = e instanceof Error ? e.message : String(e)
  } finally {
    busy.value = false
  }
}

/* 结果渲染辅助 */
const textResult = computed(() => {
  const r = result.value as { text?: unknown } | null
  return typeof r?.text === 'string' ? r.text : null
})
const convertWarnings = computed(() => {
  const r = result.value as { warnings?: unknown } | null
  return Array.isArray(r?.warnings) ? (r!.warnings as string[]) : []
})
const treeValue = computed(() => {
  const t = textResult.value
  if (t === null) return null
  try {
    return JSON.parse(t)
  } catch {
    return null
  }
})
const diffChanges = computed(() => {
  const r = result.value as { changes?: unknown } | null
  return Array.isArray(r?.changes) ? r!.changes : []
})
const pathMatches = computed(() => {
  const r = result.value as { matches?: Array<{ path: string; value: string }> } | null
  return Array.isArray(r?.matches) ? r!.matches : []
})
const statsRows = computed(() => {
  const r = result.value as { stats?: Record<string, number> } | null
  const s = r?.stats
  if (!s || typeof s !== 'object') return []
  const label: Record<string, string> = {
    bytes: '字节数',
    chars: '字符数',
    nodes: '节点总数',
    keys: '键数量',
    max_depth: '最大深度',
    objects: '对象数',
    arrays: '数组数',
    strings: '字符串数',
    numbers: '数字数',
    bools: '布尔数',
    nulls: 'null 数',
  }
  return Object.entries(s)
    .filter(([, v]) => typeof v === 'number')
    .map(([k, v]) => ({ key: label[k] ?? k, value: v }))
})

const statsColumns: TableColumn[] = [  { key: 'key', label: '指标' },
  { key: 'value', label: '数值', align: 'right' },
]
const matchColumns: TableColumn[] = [
  { key: 'path', label: '路径' },
  { key: 'value', label: '值' },
]

/* 文本结果复制/下载 */
async function copyText(): Promise<void> {
  if (textResult.value === null) return
  try {
    await navigator.clipboard.writeText(textResult.value)
  } catch {
    err.value = '复制失败'
  }
}
function downloadText(): void {
  if (textResult.value === null) return
  const ext = op.value === 'convert' ? opts.to : 'json'
  const blob = new Blob([textResult.value], { type: 'text/plain;charset=utf-8' })
  const url = URL.createObjectURL(blob)
  const a = document.createElement('a')
  a.href = url
  a.download = `jsonlab-${op.value}.${ext}`
  a.click()
  URL.revokeObjectURL(url)
}

const def = computed(() => opDef(op.value))
const tabItems = computed(() => def.value.resultTabs.map((t) => ({ value: t, label: TAB_LABEL[t] })))
const TAB_LABEL: Record<ResultTab, string> = {
  text: '文本',
  tree: '树',
  stats: '统计',
  diff: '对比',
  list: '列表',
  errors: '错误',
}
</script>

<template>
  <div class="lab">
    <div class="toolbar">
      <div class="ops">
        <Button v-for="o in OPS" :key="o.id" size="sm" :variant="o.id === op ? 'primary' : 'ghost'" @click="switchOp(o.id)">
          {{ o.label }}
        </Button>
      </div>
      <div class="tools">
        <select class="mini-select" aria-label="示例" @change="applyExample(($event.target as HTMLSelectElement).value); ($event.target as HTMLSelectElement).value = ''">
          <option value="" disabled selected>示例…</option>
          <option v-for="ex in EXAMPLES" :key="ex.name" :value="ex.name">{{ ex.name }}</option>
        </select>
        <select
          class="mini-select"
          aria-label="历史"
          @change="applyHistory(Number(($event.target as HTMLSelectElement).value)); ($event.target as HTMLSelectElement).value = ''"
        >
          <option value="" disabled selected>历史…</option>
          <option v-for="h in history" :key="h.ts" :value="h.ts">{{ new Date(h.ts).toLocaleTimeString() }} · {{ h.op }}</option>
        </select>
        <Button size="sm" variant="ghost" @click="history = clearHistory()">清历史</Button>
        <Button size="sm" variant="ghost" @click="history = removeHistory(history[0]?.ts ?? 0)" :disabled="!history.length">删最新</Button>
        <Button size="md" variant="primary" :disabled="busy" @click="run">运行</Button>
      </div>
    </div>

    <div class="opts">
      <label v-if="op === 'pretty'" class="opt">
        缩进
        <select v-model.number="opts.indent" class="mini-select">
          <option :value="2">2</option>
          <option :value="4">4</option>
        </select>
      </label>
      <label v-if="op === 'pretty' || op === 'minify'" class="opt">
        键排序
        <Switch v-model="opts.sortKeys" />
      </label>
      <label v-if="op === 'path'" class="opt grow">
        路径
        <Input v-model="opts.path" placeholder="$.items[?(@.qty>1)].name" />
      </label>
      <label v-if="op === 'convert'" class="opt">
        源格式
        <select v-model="opts.from" class="mini-select">
          <option value="json">JSON</option>
          <option value="yaml">YAML</option>
          <option value="toml">TOML</option>
          <option value="xml">XML</option>
          <option value="csv">CSV</option>
          <option value="querystring">QueryString</option>
        </select>
      </label>
      <label v-if="op === 'convert'" class="opt">
        目标格式
        <select v-model="opts.to" class="mini-select">
          <option value="json">JSON</option>
          <option value="yaml">YAML</option>
          <option value="toml">TOML</option>
          <option value="xml">XML</option>
          <option value="csv">CSV</option>
          <option value="querystring">QueryString</option>
        </select>
      </label>
      <label v-if="op === 'convert' && (opts.from === 'csv' || opts.to === 'csv')" class="opt">
        分隔符
        <Input v-model="opts.csvDelimiter" class="w-8" />
      </label>
      <label v-if="op === 'convert' && (opts.from === 'csv' || opts.to === 'csv')" class="opt">
        表头行
        <Switch v-model="opts.csvHeader" />
      </label>
      <label v-if="op === 'convert' && (opts.from === 'xml' || opts.to === 'xml')" class="opt">
        根元素
        <Input v-model="opts.xmlRoot" class="w-16" />
      </label>
      <label v-if="op === 'codegen'" class="opt">
        语言
        <select v-model="opts.lang" class="mini-select">
          <option value="ts">TypeScript</option>
          <option value="java">Java</option>
          <option value="csharp">C#</option>
          <option value="go">Go</option>
          <option value="python">Python</option>
        </select>
      </label>
    </div>

    <div class="io">
      <div class="pane">
        <p class="pane-title muted">{{ def.secondInput ? '左侧输入' : '输入' }}</p>
        <CodeEditorAsync
          v-model="input"
          language="json"
          :rows="16"
          :readonly="props.runnable === false"
          aria-label="JSON 输入"
        />
      </div>
      <div v-if="def.secondInput" class="pane">
        <p class="pane-title muted">{{ def.secondInput === 'schema' ? 'Schema' : '右侧输入' }}</p>
        <CodeEditorAsync v-model="second" language="json" :rows="16" aria-label="第二输入" />
      </div>
    </div>

    <p v-if="input.length > 2 * 1024 * 1024" class="muted hint">输入超过 2MB，运行时将转入后台 worker 执行。</p>
    <ErrorPanel v-if="err" :title="err" />
    <p v-if="busy" class="muted">执行中…</p>

    <div v-if="def.moduleId === null && schemaErrors.length !== 0 || (def.moduleId === null && result !== null)" class="result-area">
      <div v-if="def.moduleId === null" class="schema-result">
        <StatusBadge :tone="schemaValid ? 'success' : 'danger'">
          {{ schemaValid ? '校验通过' : `校验失败（${schemaErrors.length} 处）` }}
        </StatusBadge>
        <ul v-if="schemaErrors.length" class="error-list">
          <li v-for="(e, i) in schemaErrors" :key="i">
            <code>{{ e.path }}</code> {{ e.message }}
          </li>
        </ul>
      </div>
    </div>

    <div v-if="def.moduleId !== null && (result !== null || convertWarnings.length)" class="result-area">
      <div v-if="convertWarnings.length" class="warnings">
        <p v-for="(w, i) in convertWarnings" :key="i" class="muted">⚠ {{ w }}</p>
      </div>

      <div v-if="tabItems.length > 1" class="result-tabs">
        <Button
          v-for="t in tabItems"
          :key="t.value"
          size="sm"
          :variant="t.value === resultTab ? 'primary' : 'ghost'"
          @click="resultTab = t.value as ResultTab"
        >
          {{ t.label }}
        </Button>
      </div>

      <div v-if="resultTab === 'text' && textResult !== null" class="text-result">
        <div class="text-actions">
          <Button size="sm" variant="ghost" @click="copyText">复制</Button>
          <Button size="sm" variant="ghost" @click="downloadText">下载</Button>
        </div>
        <JsonViewer :code="textResult" :language="op === 'convert' && opts.to === 'json' ? 'json' : ''" />
      </div>

      <div v-if="resultTab === 'tree' && treeValue !== null">
        <JsonTree :value="treeValue" />
      </div>

      <div v-if="resultTab === 'stats'">
        <DataTable :columns="statsColumns" :rows="statsRows" />
      </div>

      <div v-if="resultTab === 'diff'">
        <DiffViewer :changes="diffChanges" />
      </div>

      <div v-if="resultTab === 'list'">
        <EmptyState v-if="!pathMatches.length" title="无匹配项" />
        <DataTable v-else :columns="matchColumns" :rows="pathMatches" />
      </div>
    </div>

    <EmptyState
      v-if="result === null && !err && !busy && !schemaErrors.length"
      title="运行后在结果区查看输出。"
    />
  </div>
</template>

<style scoped>
.lab {
  display: flex;
  flex-direction: column;
  gap: var(--space-4);
}
.toolbar {
  display: flex;
  align-items: center;
  justify-content: space-between;
  gap: var(--space-2);
  flex-wrap: wrap;
}
.ops {
  display: flex;
  gap: var(--space-1);
  flex-wrap: wrap;
}
.tools {
  display: flex;
  align-items: center;
  gap: var(--space-2);
}
.mini-select {
  font-size: 12px;
  padding: 4px 6px;
  border: 1px solid var(--border);
  border-radius: var(--radius-sm);
  background: var(--bg-surface);
  color: var(--text);
}
.opts {
  display: flex;
  gap: var(--space-4);
  flex-wrap: wrap;
  align-items: center;
}
.opt {
  display: flex;
  align-items: center;
  gap: var(--space-2);
  font-size: 12px;
  color: var(--text-muted);
}
.opt.grow {
  flex: 1;
  min-width: 200px;
}
.opt.grow > *:last-child {
  flex: 1;
}
.io {
  display: grid;
  grid-template-columns: 1fr;
  gap: var(--space-4);
}
.pane-title {
  margin: 0;
  font-size: 12px;
}
.muted {
  color: var(--text-muted);
  font-size: 12px;
}
.hint {
  margin: 0;
}
.result-area {
  display: flex;
  flex-direction: column;
  gap: var(--space-2);
}
.result-tabs {
  display: flex;
  gap: var(--space-1);
}
.text-result {
  display: flex;
  flex-direction: column;
  gap: var(--space-2);
}
.text-actions {
  display: flex;
  gap: var(--space-1);
}
.warnings {
  display: flex;
  flex-direction: column;
  gap: var(--space-1);
}
.warnings p {
  margin: 0;
}
.schema-result {
  display: flex;
  flex-direction: column;
  gap: var(--space-2);
}
.error-list {
  margin: 0;
  padding-left: var(--space-5);
  font-size: 12px;
}
.error-list code {
  color: var(--accent, #6366f1);
  margin-right: var(--space-2);
}
</style>

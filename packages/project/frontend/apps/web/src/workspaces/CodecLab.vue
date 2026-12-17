<script setup lang="ts">
// codec-lab —— 编码流水线工作台（DEV-8 F2/G7）：多步有序 codec 转换，每步可预览
import { computed, defineAsyncComponent, ref, shallowRef } from 'vue'
import { Button, EmptyState, ErrorPanel, Skeleton, StatusBadge } from 'box-ui'
import {
  CODEC_METHODS,
  MAX_STEPS,
  methodHasOption,
  newStep,
  runPipeline,
  type CodecStep,
  type PipelineResult,
} from './codec-lab/pipeline'

const CodeEditorAsync = defineAsyncComponent({
  loader: () => import('box-ui/CodeEditor'),
  loadingComponent: Skeleton,
})

const props = defineProps<{
  module: import('box-bridge').BoxModule
  platform?: string
  runnable?: boolean
}>()

const input = ref('')
const steps = ref<CodecStep[]>([newStep('base64')])
const busy = ref(false)
const err = ref('')
const outcome = shallowRef<PipelineResult | null>(null)

const canAddStep = computed(() => steps.value.length < MAX_STEPS)
const usedWorker = computed(
  () => outcome.value?.outcomes.some((o) => o.usedWorker) ?? false,
)
const finalText = computed(() => outcome.value?.final ?? '')

function addStep(): void {
  if (!canAddStep.value) return
  steps.value.push(newStep())
}
function removeStep(i: number): void {
  if (steps.value.length <= 1) return
  steps.value.splice(i, 1)
  outcome.value = null
}
function moveStep(i: number, dir: -1 | 1): void {
  const j = i + dir
  if (j < 0 || j >= steps.value.length) return
  const [s] = steps.value.splice(i, 1)
  steps.value.splice(j, 0, s)
  outcome.value = null
}

async function run(): Promise<void> {
  if (busy.value) return
  if (props.runnable === false) return
  err.value = ''
  outcome.value = null
  busy.value = true
  try {
    outcome.value = await runPipeline(input.value, steps.value)
  } catch (e: unknown) {
    err.value = e instanceof Error ? e.message : String(e)
  } finally {
    busy.value = false
  }
}

async function copyFinal(): Promise<void> {
  try {
    await navigator.clipboard.writeText(finalText.value)
  } catch {
    /* 剪贴板不可用静默失败 */
  }
}
</script>

<template>
  <div class="lab">
    <div class="toolbar">
      <p class="muted hint-bar">
        步骤按顺序执行，上一步输出作为下一步输入（上限 {{ MAX_STEPS }} 步）。
      </p>
      <div class="tools">
        <Button size="sm" variant="ghost" :disabled="!canAddStep" @click="addStep">
          + 添加步骤
        </Button>
        <Button size="sm" variant="primary" :disabled="busy" @click="run">运行流水线</Button>
      </div>
    </div>

    <p v-if="!canAddStep" class="muted hint">已达 {{ MAX_STEPS }} 步上限，如需更多请合并步骤。</p>

    <div class="io">
      <div class="pane">
        <p class="pane-title muted">输入</p>
        <CodeEditorAsync
          v-model="input"
          language=""
          :rows="8"
          :readonly="props.runnable === false"
          aria-label="流水线输入"
        />
      </div>
    </div>

    <div class="steps">
      <div v-for="(s, i) in steps" :key="s.id" class="step-card">
        <div class="step-head">
          <StatusBadge tone="info">{{ i + 1 }}</StatusBadge>
          <select v-model="s.method" class="mini-select" aria-label="编码方式">
            <option v-for="m in CODEC_METHODS" :key="m" :value="m">{{ m }}</option>
          </select>
          <select v-model="s.op" class="mini-select" aria-label="方向">
            <option value="encode">encode</option>
            <option value="decode">decode</option>
          </select>
          <span v-if="s.method === 'unicode' && s.style === 'list'" class="muted step-note">
            码点列表（单向）
          </span>
          <span v-else-if="s.method === 'ascii'" class="muted step-note">码表（单向）</span>
          <span class="spacer" />
          <Button size="sm" variant="ghost" :disabled="i === 0" @click="moveStep(i, -1)">↑</Button>
          <Button size="sm" variant="ghost" :disabled="i === steps.length - 1" @click="moveStep(i, 1)">↓</Button>
          <Button
            size="sm"
            variant="ghost"
            :disabled="steps.length <= 1"
            aria-label="删除步骤"
            @click="removeStep(i)"
          >
            ✕
          </Button>
        </div>
        <div class="step-opts">
          <label v-if="methodHasOption(s.method, 'urlsafe')" class="opt">
            URL-safe 字母表
            <input v-model="s.urlsafe" type="checkbox" />
          </label>
          <label v-if="methodHasOption(s.method, 'padding')" class="opt">
            保留填充 =
            <input v-model="s.padding" type="checkbox" />
          </label>
          <label v-if="methodHasOption(s.method, 'wrapper')" class="opt">
            Adobe &lt;~ ~&gt; 包裹
            <input v-model="s.wrapper" type="checkbox" />
          </label>
          <label v-if="methodHasOption(s.method, 'style')" class="opt">
            形态
            <select v-model="s.style" class="mini-select">
              <option value="escape">\\uXXXX 转义</option>
              <option value="list">U+XXXX 列表</option>
            </select>
          </label>
          <template v-if="outcome && outcome.outcomes[i]">
            <span
              v-if="outcome.outcomes[i].ok"
              class="muted step-preview"
              :title="outcome.outcomes[i].text"
            >
              → {{ outcome.outcomes[i].text.slice(0, 80)
              }}{{ outcome.outcomes[i].text.length > 80 ? '…' : '' }}
            </span>
            <span v-else class="step-error">{{ outcome.outcomes[i].error }}</span>
          </template>
        </div>
      </div>
    </div>

    <p v-if="input.length > 2 * 1024 * 1024" class="muted hint">
      输入超过 2MB，运行时将转入后台 worker 执行。
    </p>
    <ErrorPanel v-if="err" :title="err" />
    <p v-if="busy" class="muted">执行中…</p>

    <div v-if="outcome" class="result-area">
      <div class="result-head">
        <StatusBadge
          :tone="outcome.stoppedAt === steps.length ? 'success' : 'danger'"
        >
          {{
            outcome.stoppedAt === steps.length
              ? `完成（${steps.length} 步）`
              : `第 ${outcome.stoppedAt + 1} 步失败`
          }}
        </StatusBadge>
        <span v-if="usedWorker" class="muted hint">部分步骤经后台 worker 执行</span>
        <span class="spacer" />
        <Button v-if="finalText" size="sm" variant="ghost" @click="copyFinal">复制结果</Button>
      </div>
      <div v-if="finalText || outcome.stoppedAt === steps.length" class="final">
        <pre class="final-text">{{ finalText }}</pre>
      </div>
    </div>

    <EmptyState
      v-if="outcome === null && !err && !busy"
      title="添加步骤并运行流水线后在此查看输出。"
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
.hint-bar {
  font-size: 12px;
}
.tools {
  display: flex;
  align-items: center;
  gap: var(--space-2);
}
.io {
  display: flex;
  flex-direction: column;
  gap: var(--space-2);
}
.pane {
  display: flex;
  flex-direction: column;
  gap: var(--space-1);
}
.pane-title {
  font-size: 12px;
  margin: 0;
}
.steps {
  display: flex;
  flex-direction: column;
  gap: var(--space-2);
}
.step-card {
  border: 1px solid var(--border);
  border-radius: var(--radius-sm);
  padding: var(--space-2) var(--space-3);
  display: flex;
  flex-direction: column;
  gap: var(--space-2);
  background: var(--bg-surface);
}
.step-head {
  display: flex;
  align-items: center;
  gap: var(--space-2);
  flex-wrap: wrap;
}
.step-head .spacer {
  flex: 1;
}
.step-note {
  font-size: 12px;
}
.step-opts {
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
.step-preview {
  font-size: 12px;
  font-family: var(--font-mono, monospace);
  overflow: hidden;
  text-overflow: ellipsis;
  white-space: nowrap;
  max-width: 50%;
}
.step-error {
  font-size: 12px;
  color: var(--danger, #c0392b);
}
.mini-select {
  font-size: 12px;
  padding: 4px 6px;
  border: 1px solid var(--border);
  border-radius: var(--radius-sm);
  background: var(--bg-surface);
  color: var(--text);
}
.result-area {
  display: flex;
  flex-direction: column;
  gap: var(--space-2);
}
.result-head {
  display: flex;
  align-items: center;
  gap: var(--space-2);
}
.result-head .spacer {
  flex: 1;
}
.final-text {
  margin: 0;
  padding: var(--space-3);
  border: 1px solid var(--border);
  border-radius: var(--radius-sm);
  background: var(--bg-surface);
  font-family: var(--font-mono, monospace);
  font-size: 12px;
  white-space: pre-wrap;
  word-break: break-all;
  max-height: 320px;
  overflow: auto;
}
</style>

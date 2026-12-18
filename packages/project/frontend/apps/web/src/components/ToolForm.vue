<script setup lang="ts">
import { computed, reactive, ref, watch } from 'vue'
import { isParamVisible, normalizeOptions, normalizeParam, type BoxModule } from 'box-bridge'
import { Button, Input, KeyValueEditor, Select, Skeleton, Slider, Switch, Textarea } from 'box-ui'
import { defineAsyncComponent } from 'vue'
import { applyExample, collectRequest, initialValues, paramLabel, type FormValues } from '../formModel'

const CodeEditorAsync = defineAsyncComponent({
  loader: () => import('box-ui/CodeEditor'),
  loadingComponent: Skeleton,
})

const props = defineProps<{
  module: BoxModule
  busy?: boolean
  disabled?: boolean
  error?: string
}>()
const emit = defineEmits<{ run: [request: Record<string, unknown>] }>()

const values = reactive<FormValues>({})

watch(
  () => props.module,
  (m) => {
    for (const k of Object.keys(values)) delete values[k]
    Object.assign(values, initialValues(m))
  },
  { immediate: true },
)

interface Field {
  name: string
  p: (typeof props.module.params)[number]
  control: ReturnType<typeof normalizeParam>
  options: { value: string; label: string }[]
}

const fields = computed<Field[]>(() =>
  props.module.params.map((p) => ({
    name: p.name,
    p,
    control: normalizeParam(p),
    options: normalizeOptions(p.options),
  })),
)

const example = computed(() => props.module.ui?.examples?.[0])

const missingError = ref('')

function fillExample(): void {
  if (!example.value) return
  const next = applyExample(props.module, { ...values }, example.value)
  for (const k of Object.keys(values)) delete values[k]
  Object.assign(values, next)
}

function onSubmit(): void {
  const { request, missing } = collectRequest(props.module, values)
  if (missing.length) {
    missingError.value = `请填写「${missing[0]}」`
    return
  }
  missingError.value = ''
  emit('run', request)
}
</script>

<template>
  <form class="tool-form" novalidate @submit.prevent="onSubmit">
    <div v-for="f in fields" v-show="isParamVisible(f.p, values)" :key="f.name" class="field-row">
      <!-- Code（CodeMirror 懒加载） -->
      <template v-if="f.control === 'code'">
        <label class="label">
          {{ paramLabel(f.p) }}<span v-if="f.p.required" class="req">*</span>
        </label>
        <CodeEditorAsync
          v-model="values[f.name] as string"
          :language="f.p.language ?? 'text'"
          :rows="f.p.rows ?? 12"
          :placeholder="f.p.placeholder"
          :aria-label="paramLabel(f.p)"
        />
        <span v-if="f.p.hint" class="hint">{{ f.p.hint }}</span>
      </template>

      <!-- 多行文本 -->
      <Textarea
        v-else-if="f.control === 'textarea'"
        v-model="values[f.name] as string"
        :label="paramLabel(f.p)"
        :required="f.p.required"
        :hint="f.p.hint"
        :placeholder="f.p.placeholder"
        :rows="f.p.rows ?? 10"
      />

      <!-- 下拉 -->
      <Select
        v-else-if="f.control === 'select'"
        v-model="values[f.name] as string"
        :label="paramLabel(f.p)"
        :required="f.p.required"
        :hint="f.p.hint"
        :options="f.options"
      />

      <!-- 键值对 -->
      <div v-else-if="f.control === 'kv'" class="field-stack">
        <span class="label">{{ paramLabel(f.p) }}</span>
        <KeyValueEditor
          :entries="(values[f.name] as never[])"
          editable
          @update:entries="values[f.name] = $event as never"
        />
        <span v-if="f.p.hint" class="hint">{{ f.p.hint }}</span>
      </div>

      <!-- 多选 -->
      <div v-else-if="f.control === 'multiselect'" class="field-stack">
        <span class="label">{{ paramLabel(f.p) }}</span>
        <div class="checks">
          <label v-for="o in f.options" :key="o.value" class="check">
            <input
              v-model="(values[f.name] as string[])"
              type="checkbox"
              :value="o.value"
            />
            {{ o.label }}
          </label>
        </div>
        <span v-if="f.p.hint" class="hint">{{ f.p.hint }}</span>
      </div>

      <!-- 文件 -->
      <div v-else-if="f.control === 'file'" class="field-stack">
        <span class="label">{{ paramLabel(f.p) }}</span>
        <input
          class="file"
          type="file"
          :accept="f.p.accept"
          :aria-label="paramLabel(f.p)"
          @change="
            (e) => {
              const file = (e.target as HTMLInputElement).files?.[0]
              values[f.name] = file ? file.name : null
            }
          "
        />
        <span v-if="f.p.hint" class="hint">{{ f.p.hint }}</span>
      </div>

      <!-- 开关 -->
      <Switch
        v-else-if="f.control === 'switch'"
        v-model="values[f.name] as boolean"
        :label="paramLabel(f.p)"
        :hint="f.p.hint"
      />

      <!-- 滑条 -->
      <Slider
        v-else-if="f.control === 'slider'"
        v-model="values[f.name] as number"
        :label="paramLabel(f.p)"
        :hint="f.p.hint"
        :min="f.p.min ?? 0"
        :max="f.p.max ?? 100"
      />

      <!-- 数字 -->
      <Input
        v-else-if="f.control === 'int' || f.control === 'number'"
        v-model="values[f.name] as string"
        :label="paramLabel(f.p)"
        :required="f.p.required"
        :hint="f.p.hint"
        :type="f.control === 'int' ? 'number' : 'number'"
        :placeholder="f.p.placeholder"
      />

      <!-- 密钥（掩码） -->
      <Input
        v-else-if="f.control === 'secret'"
        v-model="values[f.name] as string"
        :label="paramLabel(f.p)"
        :required="f.p.required"
        :hint="f.p.hint"
        type="password"
        :placeholder="f.p.placeholder"
      />

      <!-- 单行文本（含未知类型降级） -->
      <Input
        v-else
        v-model="values[f.name] as string"
        :label="paramLabel(f.p)"
        :required="f.p.required"
        :hint="f.p.hint"
        :placeholder="f.p.placeholder"
      />
    </div>

    <p v-if="missingError" class="error" role="alert">{{ missingError }}</p>
    <p v-else-if="error" class="error" role="alert">{{ error }}</p>

    <div class="actions">
      <Button type="submit" :loading="busy" :disabled="disabled">
        {{ busy ? '运行中…' : '运行' }}
      </Button>
      <Button v-if="example" variant="secondary" size="sm" @click="fillExample">
        填入示例：{{ example.label }}
      </Button>
    </div>
  </form>
</template>

<style scoped>
.tool-form {
  display: flex;
  flex-direction: column;
  gap: var(--space-4);
}
.field-row {
  display: flex;
  flex-direction: column;
  gap: var(--space-1);
  min-width: 0;
}
.field-stack {
  display: flex;
  flex-direction: column;
  gap: var(--space-1);
}
.label {
  font-size: 13px;
  font-weight: 500;
}
.req {
  color: var(--danger-text);
  margin-left: 2px;
}
.hint {
  font-size: 12px;
  color: var(--text-muted);
}
.checks {
  display: flex;
  gap: var(--space-3);
  flex-wrap: wrap;
}
.check {
  display: inline-flex;
  align-items: center;
  gap: var(--space-1);
  font-size: 13px;
}
.check input {
  accent-color: var(--accent);
}
.file {
  font-size: 13px;
  color: var(--text-muted);
}
.error {
  margin: 0;
  font-size: 13px;
  color: var(--danger-text);
}
.actions {
  display: flex;
  align-items: center;
  gap: var(--space-2);
}
</style>

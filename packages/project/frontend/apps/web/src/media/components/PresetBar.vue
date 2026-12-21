<script setup lang="ts">
// media/components/PresetBar —— 工具参数预设条（DEV-20）
// 套用内置/自定义预设、把当前参数存为预设、删除自定义预设、单独导入导出 JSON
import { computed, nextTick, ref, shallowRef } from 'vue'
import { Button, Input, Select, useToast } from 'box-ui'
import type { MediaContext } from '../core/context'
import { downloadBlob } from '../core/download'
import { BUILTIN_PRESETS } from '../core/preset-builtin'
import { applyPreset, createPresetStore, presetsFor } from '../core/presets'
import { formatMediaError } from '../core/errors'

const props = defineProps<{ toolId: string; context: MediaContext }>()
const ctx = props.context
const toast = useToast()

// 仓库按需创建（首次使用时读取 localStorage）；用 shallowRef 让「自定义预设」列表在首次使用后出现
const store = shallowRef<ReturnType<typeof createPresetStore> | null>(null)
function useStore(): ReturnType<typeof createPresetStore> {
  if (!store.value) store.value = createPresetStore(BUILTIN_PRESETS)
  return store.value
}

const selected = ref('')
const saving = ref(false)
const name = ref('')
const fileInput = ref<HTMLInputElement | null>(null)

/** 当前工具的参数读写器（未接入预设的工具为 null） */
const bridge = computed(() => (ctx.paramBridge.value?.toolId === props.toolId ? ctx.paramBridge.value : null))
const presets = computed(() => presetsFor(BUILTIN_PRESETS, store.value?.custom.value ?? [], props.toolId))
const options = computed(() => [
  { value: '', label: presets.value.length ? '选择预设…' : '暂无预设' },
  ...presets.value.map((p) => ({ value: p.id, label: p.name })),
])
const customPresets = computed(() => presets.value.filter((p) => !p.builtin))

function onSelect(v: string): void {
  // 先记住再清空，保证同一个预设可以连续再次选择（原生 select 选同一项不会触发 change）
  selected.value = v
  void nextTick(() => (selected.value = ''))
  const preset = presets.value.find((p) => p.id === v)
  if (!preset) return
  if (!applyPreset(bridge.value, preset)) {
    toast.push('该工具暂未接入预设', 'neutral')
    return
  }
  toast.push(`已套用预设「${preset.name}」`, 'success')
}

function save(): void {
  const label = name.value.trim()
  const b = bridge.value
  if (!label) {
    toast.push('请输入预设名称', 'danger')
    return
  }
  if (!b || !useStore().save(props.toolId, label, b.collect())) {
    toast.push('当前工具没有可保存的参数', 'danger')
    return
  }
  toast.push(`已保存预设「${label}」`, 'success')
  name.value = ''
  saving.value = false
}

function remove(id: string): void {
  useStore().remove(id)
  toast.push('已删除预设', 'neutral')
}

function exportFile(): void {
  const s = useStore()
  if (!s.custom.value.length) {
    toast.push('还没有自定义预设可导出', 'neutral')
    return
  }
  downloadBlob(new Blob([s.exportText()], { type: 'application/json' }), 'media-presets.json')
}

async function onImportFile(ev: Event): Promise<void> {
  const input = ev.target as HTMLInputElement
  const file = input.files?.[0]
  input.value = ''
  if (!file) return
  try {
    const n = useStore().importText(await file.text())
    toast.push(`已导入 ${n} 个预设`, 'success')
  } catch (e: unknown) {
    toast.push(formatMediaError(e), 'danger')
  }
}
</script>

<template>
  <div class="preset" aria-label="预设">
    <template v-if="bridge && presets.length">
      <Select :model-value="selected" label="预设" :options="options" @update:model-value="onSelect" />
    </template>
    <p v-else-if="!bridge" class="muted">该工具暂未接入预设</p>
    <p v-else class="muted">该工具还没有预设，可把当前参数存为预设</p>

    <template v-if="bridge">
      <div v-if="saving" class="row">
        <Input v-model="name" placeholder="预设名称" aria-label="预设名称" @keydown.enter="save" />
        <Button variant="primary" @click="save">保存</Button>
        <Button variant="ghost" @click="saving = false">取消</Button>
      </div>
      <div v-else class="row">
        <Button variant="ghost" @click="saving = true">存为预设</Button>
        <Button variant="ghost" @click="exportFile">导出预设</Button>
        <Button variant="ghost" @click="fileInput?.click()">导入预设</Button>
        <input ref="fileInput" type="file" accept="application/json,.json" hidden @change="onImportFile" />
      </div>
    </template>

    <ul v-if="customPresets.length" class="custom" aria-label="自定义预设">
      <li v-for="p in customPresets" :key="p.id">
        <span class="name">{{ p.name }}</span>
        <button class="x" type="button" :title="`删除预设「${p.name}」`" :aria-label="`删除预设「${p.name}」`" @click="remove(p.id)">×</button>
      </li>
    </ul>
  </div>
</template>

<style scoped>
.preset { display: flex; flex-direction: column; gap: var(--space-2); border: 1px dashed var(--border); border-radius: var(--radius-sm, 8px); padding: var(--space-2) var(--space-3); }
.row { display: flex; flex-wrap: wrap; gap: var(--space-2); align-items: center; }
.muted { color: var(--text-muted); font-size: 12px; margin: 0; }
.custom { list-style: none; margin: 0; padding: 0; display: flex; flex-wrap: wrap; gap: var(--space-1); }
.custom li { display: inline-flex; align-items: center; gap: 4px; font-size: 12px; border: 1px solid var(--border); border-radius: 999px; padding: 1px 4px 1px 10px; background: var(--surface-2); }
.x { border: none; background: transparent; color: var(--text-muted); cursor: pointer; font-size: 13px; line-height: 1; }
.x:hover { color: var(--danger-text); }
</style>

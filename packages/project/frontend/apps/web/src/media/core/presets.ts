// media/core/presets —— 工具参数预设（DEV-20）
// 预设 = 「工具 id → 参数对象」。内置预设与自定义预设同构；套用时工具只认领自己声明的字段
// 纯函数为主：读写 localStorage 的部分通过参数注入，便于单测
import { computed, shallowRef } from 'vue'

export const PRESET_KEY = 'tb.media.presets'
export const MAX_CUSTOM_PRESETS = 100

export interface MediaPreset {
  id: string
  /** manifest 模块 id */
  toolId: string
  name: string
  builtin?: boolean
  params: Record<string, unknown>
}

/** 预设单独导入导出的文件结构 */
export interface PresetFile {
  version: 1
  kind: 'baoboxiang.media.presets'
  presets: MediaPreset[]
}

type StorageLike = Pick<Storage, 'getItem' | 'setItem' | 'removeItem'>

function isRecord(v: unknown): v is Record<string, unknown> {
  return typeof v === 'object' && v !== null && !Array.isArray(v)
}

/** 把外部数据规范化为预设列表；结构不对的条目丢弃（损坏数据降级为空） */
export function normalizePresets(input: unknown): MediaPreset[] {
  if (!Array.isArray(input)) return []
  const out: MediaPreset[] = []
  for (const item of input) {
    if (!isRecord(item)) continue
    if (typeof item.id !== 'string' || typeof item.toolId !== 'string' || typeof item.name !== 'string') continue
    if (!isRecord(item.params)) continue
    out.push({ id: item.id, toolId: item.toolId, name: item.name, params: item.params })
  }
  return out
}

export function readCustomPresets(storage: StorageLike = localStorage): MediaPreset[] {
  try {
    const raw = storage.getItem(PRESET_KEY)
    return raw ? normalizePresets(JSON.parse(raw)) : []
  } catch {
    return []
  }
}

export function writeCustomPresets(list: MediaPreset[], storage: StorageLike = localStorage): void {
  try {
    storage.setItem(PRESET_KEY, JSON.stringify(list))
  } catch {
    // 写失败静默（隐私模式/配额）：内存态仍生效，刷新后丢失
  }
}

export function customPresetId(): string {
  return `c-${Date.now().toString(36)}-${Math.random().toString(36).slice(2, 8)}`
}

/** 追加自定义预设；同一工具下同名则覆盖；超过上限时淘汰最早的自定义预设 */
export function savePreset(list: MediaPreset[], toolId: string, name: string, params: Record<string, unknown>, id = customPresetId()): MediaPreset[] {
  const trimmed = name.trim()
  const kept = list.filter((p) => !(p.toolId === toolId && p.name === trimmed))
  return [...kept, { id, toolId, name: trimmed, params }].slice(-MAX_CUSTOM_PRESETS)
}

export function removePreset(list: MediaPreset[], id: string): MediaPreset[] {
  return list.filter((p) => p.id !== id)
}

/** 某工具可用的预设：内置在前，自定义按保存顺序在后 */
export function presetsFor(builtin: MediaPreset[], custom: MediaPreset[], toolId: string): MediaPreset[] {
  return [...builtin.filter((p) => p.toolId === toolId), ...custom.filter((p) => p.toolId === toolId)]
}

/** 套用预设：只把 apply 方认领的字段写入表单；返回实际传入的字段数 */
export function applyPreset(bridge: { apply: (params: Record<string, unknown>) => void } | null, preset: MediaPreset | null): number {
  if (!bridge || !preset) return 0
  bridge.apply(preset.params)
  return Object.keys(preset.params).length
}

export function exportPresets(custom: MediaPreset[]): string {
  const file: PresetFile = { version: 1, kind: 'baoboxiang.media.presets', presets: custom }
  return JSON.stringify(file, null, 2)
}

/** 解析预设导入文件；结构不合法抛中文错误且不落盘 */
export function parsePresetFile(text: string): MediaPreset[] {
  let parsed: unknown
  try {
    parsed = JSON.parse(text)
  } catch {
    throw new Error('不是合法的 JSON 文件')
  }
  if (!isRecord(parsed) || parsed.version !== 1 || parsed.kind !== 'baoboxiang.media.presets') {
    throw new Error('不是百宝箱媒体预设文件（需要 version 1）')
  }
  const list = normalizePresets(parsed.presets)
  if (!list.length) throw new Error('预设文件里没有可用的预设')
  return list
}

/** 导入：同工具同名覆盖，其余追加；内置预设 id 受保护不被覆盖 */
export function mergeImported(current: MediaPreset[], incoming: MediaPreset[]): MediaPreset[] {
  let next = [...current]
  for (const p of incoming) {
    next = savePreset(next, p.toolId, p.name, p.params, p.id)
  }
  return next.slice(-MAX_CUSTOM_PRESETS)
}

/** 响应式预设仓库（每个工坊实例一份） */
export function createPresetStore(builtin: MediaPreset[], storage: StorageLike = localStorage) {
  const custom = shallowRef<MediaPreset[]>(readCustomPresets(storage))
  const persist = (next: MediaPreset[]): void => {
    custom.value = next
    writeCustomPresets(next, storage)
  }
  return {
    custom,
    forTool: (toolId: string) => computed(() => presetsFor(builtin, custom.value, toolId)),
    save: (toolId: string, name: string, params: Record<string, unknown>): boolean => {
      if (!name.trim() || !Object.keys(params).length) return false
      persist(savePreset(custom.value, toolId, name, params))
      return true
    },
    remove: (id: string): void => persist(removePreset(custom.value, id)),
    importText: (text: string): number => {
      const incoming = parsePresetFile(text)
      persist(mergeImported(custom.value, incoming))
      return incoming.length
    },
    exportText: (): string => exportPresets(custom.value),
  }
}

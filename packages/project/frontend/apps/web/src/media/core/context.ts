// media/core/context —— 统一文件上下文（DEV-19）
// 文件槽 + 结果区 + 工具跳转；由 StudioShell 创建并 provide，工具组件 inject 使用
// 纯 TS（不依赖组件），可直接被单测构造
import { shallowRef, type ShallowRef } from 'vue'
import { touchMediaUsage } from './resources'

export type MediaFileStatus = 'pending' | 'running' | 'done' | 'failed' | 'cancelled'

export interface MediaFileItem {
  file: File
  status: MediaFileStatus
  message?: string
  /** 批量类工具挂在该文件上的处理结果（工坊自有结构） */
  result?: unknown
}

export interface MediaResultItem {
  name: string
  blob: Blob
  /** 结果说明（体积/时长/帧数等，由工具自行组织） */
  note?: string
  /** 产出该结果的工具 id */
  toolId?: string
}

/** 当前工具的参数读写器：预设「套用」走 apply、「保存」走 collect（DEV-20） */
export interface MediaParamBridge {
  toolId: string
  collect: () => Record<string, unknown>
  /** 只认领工具自己声明的字段，未知字段忽略 */
  apply: (params: Record<string, unknown>) => void
  /** 登记方标识：卸载时仅清除自己登记的读写器 */
  owner?: symbol
}

export interface MediaContext {
  /** 文件槽（批量类工具逐项处理它；单文件工具读 current） */
  files: ShallowRef<MediaFileItem[]>
  /** 当前文件：单文件工具的输入；加入的首个文件或点击选中的文件 */
  current: ShallowRef<File | null>
  /** 结果区（跨工具累积，上限 50 条） */
  results: ShallowRef<MediaResultItem[]>
  /** 当前工具的参数读写器（预设用；未接入预设的工具为 null） */
  paramBridge: ShallowRef<MediaParamBridge | null>
  /** 类型校验（工坊级） */
  accept: (file: File) => boolean
  rejectMessage: string
  /** 加入文件槽；返回实际接收的数量（不合规文件被忽略） */
  addFiles: (list: FileList | File[]) => number
  removeFile: (index: number) => void
  clearFiles: () => void
  /** 结果进结果区；replace=true 时先清空 */
  emitResults: (items: MediaResultItem[], replace?: boolean) => void
  /** 结果 → 文件槽当前文件（继续处理） */
  useAsInput: (item: MediaResultItem) => boolean
  clearResults: () => void
}

export interface MediaContextOptions {
  accept: (file: File) => boolean
  rejectMessage: string
}

const MAX_RESULTS = 50

export function createMediaContext(opts: MediaContextOptions): MediaContext {
  const files = shallowRef<MediaFileItem[]>([])
  const current = shallowRef<File | null>(null)
  const results = shallowRef<MediaResultItem[]>([])

  return {
    files,
    current,
    results,
    paramBridge: shallowRef<MediaParamBridge | null>(null),
    accept: opts.accept,
    rejectMessage: opts.rejectMessage,
    addFiles(list) {
      const ok = Array.from(list).filter(opts.accept)
      if (!ok.length) return 0
      files.value = [...files.value, ...ok.map((file) => ({ file, status: 'pending' as const }))]
      if (!current.value) current.value = ok[0]
      return ok.length
    },
    removeFile(index) {
      const removed = files.value[index]
      files.value = files.value.filter((_, i) => i !== index)
      if (removed && current.value === removed.file) current.value = files.value[0]?.file ?? null
    },
    clearFiles() {
      files.value = []
      current.value = null
    },
    emitResults(items, replace = false) {
      results.value = [...items, ...(replace ? [] : results.value)].slice(0, MAX_RESULTS)
      touchMediaUsage()
    },
    useAsInput(item) {
      const file = new File([item.blob], item.name, { type: item.blob.type, lastModified: Date.now() })
      if (!opts.accept(file)) return false
      files.value = [...files.value, { file, status: 'pending' }]
      current.value = file
      return true
    },
    clearResults() {
      results.value = []
      touchMediaUsage()
    },
  }
}

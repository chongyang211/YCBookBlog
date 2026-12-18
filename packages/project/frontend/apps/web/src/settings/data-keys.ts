// 本机数据统一登记与导出/导入/清除（DEV-12 T1，spec §4.1）
// 口径：导出 = 9 个 tb.* key 的整包快照（version 1）；导入 = 按 key 整体覆盖（§8-2）；
// 各工作台内部读写不变，本模块只做集中登记与批量操作。
import { setPreference } from '../theme'

export interface DataKeyInfo {
  key: string
  label: string
  kind: 'list' | 'value'
}

/** 全部本地持久化 key（新增工作台存储时必须在此登记，否则不进导出/清除） */
export const DATA_KEYS: DataKeyInfo[] = [
  { key: 'tb.theme', label: '主题偏好', kind: 'value' },
  { key: 'tb.jsonlab.history', label: 'JSON 实验室历史', kind: 'list' },
  { key: 'tb.qrstudio.history', label: '二维码工作室历史', kind: 'list' },
  { key: 'tb.network.history', label: '网络请求历史', kind: 'list' },
  { key: 'tb.api.collections', label: '接口集合', kind: 'list' },
  { key: 'tb.api.environments', label: '接口环境变量', kind: 'list' },
  { key: 'tb.api.history', label: '接口请求历史', kind: 'list' },
  { key: 'tb.audiostudio.history', label: '音频工坊历史', kind: 'list' },
  { key: 'tb.videostudio.history', label: '视频工坊历史', kind: 'list' },
  { key: 'tb.media.presets', label: '媒体工具预设', kind: 'list' },
]

/** 含敏感信息的 key（导出前需警告） */
const SENSITIVE_KEYS = ['tb.api.collections', 'tb.api.environments']

export interface DataExport {
  version: 1
  exported_at: string
  data: Record<string, unknown>
}

function readRaw(key: string): unknown {
  try {
    const raw = localStorage.getItem(key)
    if (raw === null) return null
    try {
      return JSON.parse(raw) as unknown
    } catch {
      return raw // 非 JSON（如主题字符串）原样存
    }
  } catch {
    return null
  }
}

function writeRaw(key: string, value: unknown): void {
  try {
    if (value === null || value === undefined) {
      localStorage.removeItem(key)
    } else {
      localStorage.setItem(key, typeof value === 'string' ? value : JSON.stringify(value))
    }
  } catch {
    // 写失败静默（隐私模式/配额）
  }
}

/** 全量导出：有内容的 key 才进 data 字段 */
export function exportAllData(): DataExport {
  const data: Record<string, unknown> = {}
  for (const { key } of DATA_KEYS) {
    const v = readRaw(key)
    if (v !== null) data[key] = v
  }
  return { version: 1, exported_at: new Date().toISOString(), data }
}

/** 导入：version 1 校验，data 内出现的 key 整体覆盖写入；theme 立即生效。返回写入 key 数 */
export function importAllData(input: unknown): number {
  if (
    !input ||
    typeof input !== 'object' ||
    (input as DataExport).version !== 1 ||
    typeof (input as DataExport).data !== 'object' ||
    (input as DataExport).data === null
  ) {
    throw new Error('导入格式不正确（需要 version 1 的百宝箱数据导出 JSON）')
  }
  const data = (input as DataExport).data
  const known = new Set(DATA_KEYS.map((k) => k.key))
  let n = 0
  for (const [key, value] of Object.entries(data)) {
    if (!known.has(key)) continue
    writeRaw(key, value)
    n++
  }
  const theme = data['tb.theme']
  if (theme === 'auto' || theme === 'light' || theme === 'dark') setPreference(theme)
  return n
}

/** 清除单个 key（theme 清除后回默认 auto） */
export function clearKey(key: string): void {
  try {
    localStorage.removeItem(key)
  } catch {
    // ignore
  }
  if (key === 'tb.theme') setPreference('auto')
}

/** 清除全部登记 key；theme 回默认 auto */
export function clearAllData(): void {
  for (const { key } of DATA_KEYS) clearKey(key)
}

/** 条目计数：list key 返回数组长度（解析失败计 0）；value key 有值计 1 否则 0 */
export function keyCount(key: string): number {
  const info = DATA_KEYS.find((k) => k.key === key)
  const v = readRaw(key)
  if (v === null) return 0
  if (info?.kind === 'list') return Array.isArray(v) ? v.length : 0
  return 1
}

/** 是否存在敏感数据（接口集合/环境变量非空） */
export function hasSensitiveData(): boolean {
  return SENSITIVE_KEYS.some((k) => keyCount(k) > 0)
}

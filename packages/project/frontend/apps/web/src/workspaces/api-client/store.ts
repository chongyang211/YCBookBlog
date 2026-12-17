// api-client 存取层（DEV-11 F2）：集合 / 环境 / 历史，localStorage 三 key
// 脱敏口径（spec §8-7）：历史仅 {ts, method, url, status, elapsed_ms}，不含 headers/body/auth
import type { ApiRequestForm } from './request-build'

/* ---- 集合 ---- */

export interface CollectionEntry {
  id: string
  name: string
  created_at: number
  requests: Array<{ id: string; name: string; form: ApiRequestForm }>
}

const COLLECTION_KEY = 'tb.api.collections'
const COLLECTION_MAX = 200 // 全部集合合计请求上限

function read<T>(key: string, guard: (x: unknown) => boolean): T[] {
  try {
    const raw = localStorage.getItem(key)
    if (!raw) return []
    const arr = JSON.parse(raw) as T[]
    return Array.isArray(arr) ? arr.filter((x) => guard(x)) : []
  } catch {
    return []
  }
}

function write(key: string, list: unknown[]): void {
  try {
    localStorage.setItem(key, JSON.stringify(list))
  } catch {
    // 存满等场景静默失败：存档是增强功能
  }
}

export function loadCollections(): CollectionEntry[] {
  return read<CollectionEntry>(COLLECTION_KEY, (c) => {
    const e = c as CollectionEntry
    return typeof e?.id === 'string' && typeof e?.name === 'string' && Array.isArray(e?.requests)
  })
}

/** 返回保存后的全量集合；超过上限（合计请求数）拒绝并抛错 */
export function saveRequest(collectionId: string, entry: { id: string; name: string; form: ApiRequestForm }): CollectionEntry[] {
  const list = loadCollections()
  let col = list.find((c) => c.id === collectionId)
  if (!col) {
    col = { id: collectionId, name: `集合 ${list.length + 1}`, created_at: Date.now(), requests: [] }
    list.push(col)
  }
  const i = col.requests.findIndex((r) => r.id === entry.id)
  if (i >= 0) col.requests[i] = entry
  else col.requests.push(entry)
  const total = list.reduce((n, c) => n + c.requests.length, 0)
  if (total > COLLECTION_MAX) throw new Error(`集合请求总数超过上限 ${COLLECTION_MAX}，请清理后再存`)
  write(COLLECTION_KEY, list)
  return list
}

export function deleteRequest(collectionId: string, requestId: string): CollectionEntry[] {
  const list = loadCollections()
  const col = list.find((c) => c.id === collectionId)
  if (col) col.requests = col.requests.filter((r) => r.id !== requestId)
  write(COLLECTION_KEY, list)
  return list
}

export function deleteCollection(collectionId: string): CollectionEntry[] {
  const list = loadCollections().filter((c) => c.id !== collectionId)
  write(COLLECTION_KEY, list)
  return list
}

export function renameCollection(collectionId: string, name: string): CollectionEntry[] {
  const list = loadCollections()
  const col = list.find((c) => c.id === collectionId)
  if (col) col.name = name
  write(COLLECTION_KEY, list)
  return list
}

/* ---- 环境 ---- */

export interface EnvironmentEntry {
  id: string
  name: string
  vars: Record<string, string>
}

const ENV_KEY = 'tb.api.environments'

export function loadEnvironments(): EnvironmentEntry[] {
  return read<EnvironmentEntry>(ENV_KEY, (e) => {
    const x = e as EnvironmentEntry
    return typeof x?.id === 'string' && typeof x?.name === 'string' && !!x?.vars && typeof x.vars === 'object'
  })
}

export function saveEnvironments(list: EnvironmentEntry[]): EnvironmentEntry[] {
  write(ENV_KEY, list)
  return list
}

/* ---- 历史 ---- */

export interface ApiHistoryEntry {
  ts: number
  method: string
  url: string
  status: number
  elapsed_ms: number
}

const HISTORY_KEY = 'tb.api.history'
const HISTORY_MAX = 50

export function loadHistory(): ApiHistoryEntry[] {
  return read<ApiHistoryEntry>(HISTORY_KEY, (e) => {
    const x = e as ApiHistoryEntry
    return (
      typeof x?.ts === 'number' &&
      typeof x?.method === 'string' &&
      typeof x?.url === 'string' &&
      typeof x?.status === 'number' &&
      typeof x?.elapsed_ms === 'number'
    )
  })
}

let lastTs = 0

export function pushHistory(method: string, url: string, status: number, elapsed_ms: number): ApiHistoryEntry[] {
  const list = loadHistory()
  // ts 需唯一（removeHistory 按 ts 删）：同毫秒内多次推送时单调递增
  const now = Date.now()
  lastTs = now > lastTs ? now : lastTs + 1
  list.unshift({ ts: lastTs, method: method.toUpperCase(), url, status, elapsed_ms })
  const trimmed = list.slice(0, HISTORY_MAX)
  write(HISTORY_KEY, trimmed)
  return trimmed
}

export function removeHistory(ts: number): ApiHistoryEntry[] {
  const list = loadHistory().filter((e) => e.ts !== ts)
  write(HISTORY_KEY, list)
  return list
}

export function clearHistory(): ApiHistoryEntry[] {
  write(HISTORY_KEY, [])
  return []
}

/* ---- 导出 / 导入（自有格式：集合 + 环境；往返一致） ---- */

export interface ApiExport {
  version: 1
  collections: CollectionEntry[]
  environments: EnvironmentEntry[]
}

export function exportAll(): ApiExport {
  return { version: 1, collections: loadCollections(), environments: loadEnvironments() }
}

export function importAll(data: ApiExport): { collections: CollectionEntry[]; environments: EnvironmentEntry[] } {
  if (!data || data.version !== 1 || !Array.isArray(data.collections) || !Array.isArray(data.environments)) {
    throw new Error('导入格式不正确（需要 version 1 的百宝箱接口调试导出 JSON）')
  }
  // id 冲突时保留本地，追加不冲突项
  const localCols = loadCollections()
  const localIds = new Set(localCols.map((c) => c.id))
  const mergedCols = [...localCols, ...data.collections.filter((c) => !localIds.has(c.id))]
  const localEnvs = loadEnvironments()
  const localEnvIds = new Set(localEnvs.map((e) => e.id))
  const mergedEnvs = [...localEnvs, ...data.environments.filter((e) => !localEnvIds.has(e.id))]
  write(COLLECTION_KEY, mergedCols)
  write(ENV_KEY, mergedEnvs)
  return { collections: mergedCols, environments: mergedEnvs }
}

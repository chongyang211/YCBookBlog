// json-lab 历史存档（localStorage，上限 20 条；spec §8.8：IndexedDB 统一封装留给 DEV-11）

export interface HistoryEntry {
  ts: number
  op: string
  text: string
}

const KEY = 'tb.jsonlab.history'
const MAX = 20

export function loadHistory(): HistoryEntry[] {
  try {
    const raw = localStorage.getItem(KEY)
    if (!raw) return []
    const arr = JSON.parse(raw) as HistoryEntry[]
    return Array.isArray(arr) ? arr.filter((e) => typeof e?.ts === 'number' && typeof e?.text === 'string') : []
  } catch {
    return []
  }
}

export function pushHistory(op: string, text: string): HistoryEntry[] {
  const list = loadHistory().filter((e) => e.text !== text)
  list.unshift({ ts: Date.now(), op, text })
  const trimmed = list.slice(0, MAX)
  save(trimmed)
  return trimmed
}

export function removeHistory(ts: number): HistoryEntry[] {
  const list = loadHistory().filter((e) => e.ts !== ts)
  save(list)
  return list
}

export function clearHistory(): HistoryEntry[] {
  save([])
  return []
}

function save(list: HistoryEntry[]): void {
  try {
    localStorage.setItem(KEY, JSON.stringify(list))
  } catch {
    // 存满等场景静默失败：历史是增强功能，不阻塞主流程
  }
}

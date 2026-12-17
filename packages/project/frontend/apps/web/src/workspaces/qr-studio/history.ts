// qr-studio 历史存档（DEV-9 F1）：localStorage ≤20 条，沿用 json-lab history 模式
// 仅存原文/模板类型/时间，不存图片（spec §8.8）

export interface QrHistoryEntry {
  ts: number
  kind: string // 模板类型或 'text'
  text: string
}

const KEY = 'tb.qrstudio.history'
const MAX = 20

export function loadHistory(): QrHistoryEntry[] {
  try {
    const raw = localStorage.getItem(KEY)
    if (!raw) return []
    const arr = JSON.parse(raw) as QrHistoryEntry[]
    return Array.isArray(arr)
      ? arr.filter((e) => typeof e?.ts === 'number' && typeof e?.text === 'string')
      : []
  } catch {
    return []
  }
}

export function pushHistory(kind: string, text: string): QrHistoryEntry[] {
  const list = loadHistory().filter((e) => e.text !== text)
  list.unshift({ ts: Date.now(), kind, text })
  const trimmed = list.slice(0, MAX)
  save(trimmed)
  return trimmed
}

export function removeHistory(ts: number): QrHistoryEntry[] {
  const list = loadHistory().filter((e) => e.ts !== ts)
  save(list)
  return list
}

export function clearHistory(): QrHistoryEntry[] {
  save([])
  return []
}

function save(list: QrHistoryEntry[]): void {
  try {
    localStorage.setItem(KEY, JSON.stringify(list))
  } catch {
    // 存满等场景静默失败：历史是增强功能，不阻塞主流程
  }
}

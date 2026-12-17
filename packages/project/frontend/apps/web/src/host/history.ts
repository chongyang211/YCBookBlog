// network 请求历史（DEV-10 F3）：localStorage ≤50 条，仿 qr-studio history 模式
// 脱敏口径（spec §8-8）：仅存 method/host/状态/耗时/时间，不存完整 URL、query 与任何请求头

export interface NetworkHistoryEntry {
  ts: number
  method: string
  host: string
  status: number
  elapsed_ms: number
}

const KEY = 'tb.network.history'
const MAX = 50

/** 从 URL 提取 hostname；解析失败截断并剥掉 query，绝不落敏感参数 */
function sanitizeHost(url: string): string {
  try {
    return new URL(url).hostname
  } catch {
    return url.split(/[?#]/)[0].slice(0, 80)
  }
}

export function loadHistory(): NetworkHistoryEntry[] {
  try {
    const raw = localStorage.getItem(KEY)
    if (!raw) return []
    const arr = JSON.parse(raw) as NetworkHistoryEntry[]
    return Array.isArray(arr)
      ? arr.filter(
          (e) =>
            typeof e?.ts === 'number' &&
            typeof e?.method === 'string' &&
            typeof e?.host === 'string' &&
            typeof e?.status === 'number' &&
            typeof e?.elapsed_ms === 'number',
        )
      : []
  } catch {
    return []
  }
}

export function pushHistory(
  method: string,
  url: string,
  status: number,
  elapsed_ms: number,
): NetworkHistoryEntry[] {
  const list = loadHistory()
  list.unshift({ ts: Date.now(), method: method.toUpperCase(), host: sanitizeHost(url), status, elapsed_ms })
  const trimmed = list.slice(0, MAX)
  save(trimmed)
  return trimmed
}

export function clearHistory(): NetworkHistoryEntry[] {
  save([])
  return []
}

function save(list: NetworkHistoryEntry[]): void {
  try {
    localStorage.setItem(KEY, JSON.stringify(list))
  } catch {
    // 存满等场景静默失败：历史是增强功能，不阻塞主流程
  }
}

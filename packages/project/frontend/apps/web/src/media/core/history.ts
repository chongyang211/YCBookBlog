// media/core/history —— 工坊历史存储工厂（DEV-19）
// 音频/视频工坊历史仅存元信息（≤20 条，不持久化媒体内容）；两处原实现仅 KEY 与条目类型不同，收敛为工厂

export interface HistoryItem {
  ts: number
  name: string
  inputBytes: number
  outputBytes: number
}

export interface HistoryStore<T extends HistoryItem> {
  read(): T[]
  push(item: Omit<T, 'ts'>): void
  clear(): void
}

const MAX = 20
const lastTsByKey = new Map<string, number>()

/** 创建一个历史存储：同 key 的 ts 单调递增（同毫秒写入不打乱顺序）；损坏数据与隐私模式静默降级 */
export function createHistoryStore<T extends HistoryItem>(key: string): HistoryStore<T> {
  function read(): T[] {
    try {
      const raw = localStorage.getItem(key)
      if (!raw) return []
      const parsed = JSON.parse(raw) as unknown
      return Array.isArray(parsed) ? (parsed as T[]) : []
    } catch {
      return []
    }
  }
  return {
    read,
    push(item) {
      try {
        const ts = Math.max(Date.now(), (lastTsByKey.get(key) ?? 0) + 1)
        lastTsByKey.set(key, ts)
        const list = [{ ts, ...item } as T, ...read()].slice(0, MAX)
        localStorage.setItem(key, JSON.stringify(list))
      } catch {
        // 隐私模式/配额：静默降级
      }
    },
    clear() {
      try {
        localStorage.removeItem(key)
      } catch {
        // 同上
      }
    },
  }
}

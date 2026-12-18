// JsonTree 共享类型与树构建（纯函数，可单测）
import { TREE_NODE_LIMIT } from './thresholds'

export interface TreeNode {
  key: string
  /** JSONPath 风格路径，如 $.a[0].b */
  path: string
  value: unknown
  type: 'object' | 'array' | 'string' | 'number' | 'boolean' | 'null'
  children?: TreeNode[]
  /** 单层超过 CHILD_LIMIT 时剩余数量；预构建超限时为未构建的条目数 */
  truncated?: number
}

export const CHILD_LIMIT = 200
// 预构建总节点数上限（DEV-12 FR-9）：整树递归构建超过此数即停，防止超大 JSON 预构建卡主线程
export const NODE_LIMIT = TREE_NODE_LIMIT

export function nodeType(v: unknown): TreeNode['type'] {
  if (v === null) return 'null'
  if (Array.isArray(v)) return 'array'
  const t = typeof v
  if (t === 'object') return 'object'
  if (t === 'number') return 'number'
  if (t === 'boolean') return 'boolean'
  return 'string'
}

function keyPath(key: string, type: TreeNode['type']): string {
  if (type === 'array') return `[${key}]`
  return /^[A-Za-z_$][\w$]*$/.test(key) ? `.${key}` : `["${key}"]`
}

interface Budget {
  n: number
}

function makeNode(key: string, parentPath: string, value: unknown, budget: Budget): TreeNode {
  budget.n++
  const type = nodeType(value)
  const path = parentPath === '$' ? `$${keyPath(key, type)}` : `${parentPath}${keyPath(key, type)}`
  const node: TreeNode = { key, path, value, type }
  if (type === 'object' || type === 'array') {
    const entries: Array<[string, unknown]> = Array.isArray(value)
      ? (value as unknown[]).map((x, i) => [String(i), x])
      : Object.entries(value as Record<string, unknown>)
    if (budget.n > NODE_LIMIT) {
      // 预构建超限：本层不再展开，全部计入 truncated
      node.truncated = entries.length
      return node
    }
    node.children = entries.slice(0, CHILD_LIMIT).map(([k, x]) => makeNode(k, path, x, budget))
    node.truncated = Math.max(0, entries.length - CHILD_LIMIT)
  }
  return node
}

/** 根节点列表：对象给键列表；数组/标量给单个根节点 */
export function buildTree(value: unknown): TreeNode[] {
  const budget: Budget = { n: 0 }
  if (value !== null && typeof value === 'object' && !Array.isArray(value)) {
    const entries = Object.entries(value as Record<string, unknown>)
    return entries.slice(0, CHILD_LIMIT).map(([k, x]) => makeNode(k, '$', x, budget))
  }
  const root: TreeNode = { key: '$', path: '$', value, type: nodeType(value) }
  if (root.type === 'object' || root.type === 'array') {
    const entries: Array<[string, unknown]> = Array.isArray(value)
      ? (value as unknown[]).map((x, i) => [String(i), x])
      : []
    budget.n++
    if (budget.n <= NODE_LIMIT) {
      root.children = entries.slice(0, CHILD_LIMIT).map(([k, x]) => makeNode(k, '$', x, budget))
      root.truncated = Math.max(0, entries.length - CHILD_LIMIT)
    } else {
      root.truncated = entries.length
    }
  }
  return [root]
}

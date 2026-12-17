// JsonTree 共享类型与树构建（纯函数，可单测）

export interface TreeNode {
  key: string
  /** JSONPath 风格路径，如 $.a[0].b */
  path: string
  value: unknown
  type: 'object' | 'array' | 'string' | 'number' | 'boolean' | 'null'
  children?: TreeNode[]
  /** 单层超过 CHILD_LIMIT 时剩余数量 */
  truncated?: number
}

export const CHILD_LIMIT = 200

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

function makeNode(key: string, parentPath: string, value: unknown, depth: number): TreeNode {
  const type = nodeType(value)
  const path = parentPath === '$' ? `$${keyPath(key, type)}` : `${parentPath}${keyPath(key, type)}`
  const node: TreeNode = { key, path, value, type }
  if (type === 'object' || type === 'array') {
    const entries: Array<[string, unknown]> = Array.isArray(value)
      ? (value as unknown[]).map((x, i) => [String(i), x])
      : Object.entries(value as Record<string, unknown>)
    node.children = entries.slice(0, CHILD_LIMIT).map(([k, x]) => makeNode(k, path, x, depth + 1))
    node.truncated = Math.max(0, entries.length - CHILD_LIMIT)
  }
  return node
}

/** 根节点列表：对象给键列表；数组/标量给单个根节点 */
export function buildTree(value: unknown): TreeNode[] {
  if (value !== null && typeof value === 'object' && !Array.isArray(value)) {
    const entries = Object.entries(value as Record<string, unknown>)
    return entries.slice(0, CHILD_LIMIT).map(([k, x]) => makeNode(k, '$', x, 0))
  }
  const root: TreeNode = { key: '$', path: '$', value, type: nodeType(value) }
  if (root.type === 'object' || root.type === 'array') {
    const entries: Array<[string, unknown]> = Array.isArray(value)
      ? (value as unknown[]).map((x, i) => [String(i), x])
      : []
    root.children = entries.slice(0, CHILD_LIMIT).map(([k, x]) => makeNode(k, '$', x, 1))
    root.truncated = Math.max(0, entries.length - CHILD_LIMIT)
  }
  return [root]
}

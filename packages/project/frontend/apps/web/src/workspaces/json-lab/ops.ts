// json-lab 操作元数据与请求组装（纯函数，Vitest 直测；DEV-7 spec §3.2）
// 操作 tab → invoke 目标的唯一映射处；schema 走宿主 Ajv（moduleId 为 null）

export type LabOp =
  | 'pretty'
  | 'minify'
  | 'validate'
  | 'escape'
  | 'unescape'
  | 'stats'
  | 'diff'
  | 'path'
  | 'convert'
  | 'schema'
  | 'codegen'

export type ResultTab = 'text' | 'tree' | 'stats' | 'diff' | 'list' | 'errors'

export interface LabOptions {
  indent: number
  sortKeys: boolean
  path: string
  limit: number
  from: string
  to: string
  csvDelimiter: string
  csvHeader: boolean
  xmlRoot: string
  lang: string
}

export const DEFAULT_OPTIONS: LabOptions = {
  indent: 2,
  sortKeys: false,
  path: '$',
  limit: 200,
  from: 'json',
  to: 'yaml',
  csvDelimiter: ',',
  csvHeader: true,
  xmlRoot: 'root',
  lang: 'ts',
}

export interface OpDef {
  id: LabOp
  label: string
  /** null = 宿主侧执行（Ajv），不经核心 */
  moduleId: string | null
  /** 需要第二个输入框 */
  secondInput?: 'right' | 'schema'
  /** 结果区呈现的 tab 顺序 */
  resultTabs: ResultTab[]
}

export const OPS: OpDef[] = [
  { id: 'pretty', label: '格式化', moduleId: 'devtools.json', resultTabs: ['text', 'tree'] },
  { id: 'minify', label: '压缩', moduleId: 'devtools.json', resultTabs: ['text', 'tree'] },
  { id: 'validate', label: '校验', moduleId: 'devtools.json', resultTabs: ['text'] },
  { id: 'escape', label: '转义', moduleId: 'devtools.json', resultTabs: ['text'] },
  { id: 'unescape', label: '反转义', moduleId: 'devtools.json', resultTabs: ['text'] },
  { id: 'stats', label: '统计', moduleId: 'devtools.json', resultTabs: ['stats'] },
  { id: 'diff', label: '对比', moduleId: 'devtools.json.diff', secondInput: 'right', resultTabs: ['diff'] },
  { id: 'path', label: 'JSONPath', moduleId: 'devtools.json.path', resultTabs: ['list'] },
  { id: 'convert', label: '互转', moduleId: 'devtools.json.convert', resultTabs: ['text'] },
  { id: 'schema', label: 'Schema 校验', moduleId: null, secondInput: 'schema', resultTabs: ['errors'] },
  { id: 'codegen', label: '类型生成', moduleId: 'devtools.json.codegen', resultTabs: ['text'] },
]

export function opDef(id: LabOp): OpDef {
  return OPS.find((o) => o.id === id) ?? OPS[0]
}

/** 组装 invoke 请求；schema 返回 null（宿主执行） */
export function buildRequest(
  op: LabOp,
  input: string,
  second: string,
  o: LabOptions,
): Record<string, unknown> | null {
  switch (op) {
    case 'pretty':
      return { text: input, op: 'pretty', indent: o.indent, sort_keys: o.sortKeys }
    case 'minify':
      return { text: input, op: 'minify', sort_keys: o.sortKeys }
    case 'validate':
      return { text: input, op: 'validate' }
    case 'escape':
      return { text: input, op: 'escape' }
    case 'unescape':
      return { text: input, op: 'unescape' }
    case 'stats':
      return { text: input, op: 'stats' }
    case 'diff':
      return { a: input, b: second }
    case 'path':
      return { text: input, path: o.path, limit: o.limit }
    case 'convert':
      return {
        text: input,
        from: o.from,
        to: o.to,
        csv_delimiter: o.csvDelimiter,
        csv_header: o.csvHeader,
        xml_root: o.xmlRoot,
      }
    case 'codegen':
      return { text: input, lang: o.lang }
    case 'schema':
      return null
  }
}

/** plan/01 §10.2：worker 阈值 2MB */
export const WORKER_THRESHOLD_BYTES = 2 * 1024 * 1024

/** 主输入超阈值且该操作经核心执行时转 worker；宿主 schema 不做 worker（spec §8.7） */
export function needsWorker(op: LabOp, input: string): boolean {
  return opDef(op).moduleId !== null && input.length > WORKER_THRESHOLD_BYTES
}

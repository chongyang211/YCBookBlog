// manifest v2 类型与归一化（纯函数，无 Vue / 端依赖）
// v2 只增字段不改旧字段语义；旧核心输出（无 v2 字段）经本文件原样可用

export type BoxCategoryStatus = 'live' | 'coming' | 'hidden'

export interface BoxCategory {
  id: string
  title: string
  icon: string
  subtitle: string
  status: BoxCategoryStatus
  /** coming 分类在预告页展示的计划模块名列表 */
  plan?: string[]
}

export type BoxParamType =
  | 'string'
  | 'int'
  | 'number'
  | 'bool'
  | 'options'
  | 'multiline'
  | 'code'
  | 'select'
  | 'kv'
  | 'file'
  | 'secret'
  | 'multiselect'
  | (string & {})

export interface BoxParamOption {
  value: string
  label: string
}

export interface BoxParam {
  name: string
  type: BoxParamType
  label?: string
  hint?: string
  required?: boolean
  /** 旧写法：type=string + multiline */
  multiline?: boolean
  /** 旧写法为 string[]，v2 允许 {value,label}[] */
  options?: Array<string | BoxParamOption>
  language?: string // type=code
  rows?: number
  placeholder?: string
  accept?: string // type=file
  min?: number
  max?: number
  step?: number
  default?: string | number | boolean | null
  /** 参数显隐：全部键匹配才可见；数组值表示「属于其一」 */
  dependsOn?: Record<string, string | string[]>
}

export interface BoxResultSpec {
  type: string
  copyable?: boolean
  download?: boolean
  language?: string
  /** 结果类型特有字段透传（如 http-response 的选项） */
  [extra: string]: unknown
}

export interface BoxExample {
  label: string
  request: Record<string, unknown>
}

export interface BoxUi {
  layout?: 'form' | 'split' | 'workspace' | (string & {})
  workspace?: string
  /** 分类页/首页不铺卡片（能力已收敛进工作台），直链 /t/<id> 仍可访问；带 workspace 的隐藏模块仍可被命令面板搜到 */
  hidden?: boolean
  group?: string
  examples?: BoxExample[]
}

export type BoxImpl = 'core' | 'host' | 'hybrid'
export type BoxPlatform = 'web' | 'desktop' | 'mobile'

export interface BoxModule {
  id: string
  category: string
  title: string
  params: BoxParam[]
  result: BoxResultSpec
  subtitle?: string
  icon?: string
  tags?: string[]
  badge?: string
  status?: BoxCategoryStatus
  impl?: BoxImpl
  capabilities?: string[]
  platforms?: BoxPlatform[]
  version?: number
  ui?: BoxUi
}

export interface BoxManifest {
  abi: number
  categories: BoxCategory[]
  modules: BoxModule[]
}

// ---- 归一化（旧 schema ↔ v2 兼容的唯一入口） ----

export type ParamControl =
  | 'kv'
  | 'file'
  | 'secret'
  | 'multiselect'
  | 'select'
  | 'code'
  | 'textarea'
  | 'switch'
  | 'slider'
  | 'int'
  | 'number'
  | 'string'

/**
 * 参数控件判定（按 spec §5 顺序）。
 * 未知类型降级为 string（文本输入）。
 */
export function normalizeParam(p: BoxParam): ParamControl {
  switch (p.type) {
    case 'kv':
      return 'kv'
    case 'file':
      return 'file'
    case 'secret':
      return 'secret'
    case 'multiselect':
      return 'multiselect'
    case 'code':
      return 'code'
    case 'select':
      return 'select'
    case 'bool':
      return 'switch'
    case 'number':
      return 'number'
  }
  const hasOptions = Array.isArray(p.options) && p.options.length > 0
  if ((p.type === 'string' || p.type === 'options') && hasOptions) return 'select'
  if (p.type === 'string' && p.multiline) return p.language === 'json' ? 'code' : 'textarea'
  if (p.type === 'int') return p.min !== undefined && p.max !== undefined ? 'slider' : 'int'
  return 'string'
}

export function normalizeOptions(options?: Array<string | BoxParamOption>): BoxParamOption[] {
  return (options ?? []).map((o) =>
    typeof o === 'string' ? { value: o, label: o } : { value: o.value, label: o.label ?? o.value },
  )
}

export function isParamVisible(
  p: Pick<BoxParam, 'dependsOn'>,
  values: Record<string, unknown>,
): boolean {
  const d = p.dependsOn
  if (!d) return true
  return Object.entries(d).every(([k, want]) => {
    const got = values[k]
    const g = got === undefined || got === null ? '' : String(got)
    return Array.isArray(want) ? want.map(String).includes(g) : g === String(want)
  })
}

export function moduleStatus(m: Pick<BoxModule, 'status'>): BoxCategoryStatus {
  return m.status ?? 'live'
}

export type ModuleLayout =
  | { kind: 'form' }
  | { kind: 'split' }
  | { kind: 'workspace'; id: string }

export function moduleLayout(m: Pick<BoxModule, 'ui'>): ModuleLayout {
  if (m.ui?.workspace) return { kind: 'workspace', id: m.ui.workspace }
  if (m.ui?.layout === 'split') return { kind: 'split' }
  return { kind: 'form' } // form 与未知 layout 都回退通用表单卡片
}

export function isPlatformSupported(m: Pick<BoxModule, 'platforms'>, platform: BoxPlatform): boolean {
  return !m.platforms?.length || m.platforms.includes(platform)
}

/** 旧 result.type → v2 渲染器名的别名表（核心侧不动，只在前端映射） */
const RESULT_ALIASES: Record<string, string> = {
  json_diff: 'diff',
  jwt: 'json-tree',
  cron: 'json-tree',
  regex: 'json-tree',
  string: 'text',
  text: 'text',
}

export function normalizeResultType(type?: string): string {
  return type ? (RESULT_ALIASES[type] ?? type) : 'text'
}

export function emptyResultSpec(): BoxResultSpec {
  return { type: 'string' }
}

// ---- 宿主模块合并（DEV-10 §4.2） ----

/**
 * 把宿主模块（impl:'host'）追加进 manifest 模块数组，返回新 manifest。
 * 纯函数：不修改入参；与核心模块同构展示，调用层按 impl 分派。
 */
export function registerHostModules(manifest: BoxManifest, mods: BoxModule[]): BoxManifest {
  return {
    ...manifest,
    modules: [...manifest.modules, ...mods.map((m) => ({ ...m, impl: m.impl ?? 'host' }))],
  }
}

// 表单模型（纯函数）：默认值、请求收集、示例回填
import { isParamVisible, normalizeOptions, normalizeParam, type BoxModule, type BoxExample, type BoxParam } from 'box-bridge'

export type FormValues = Record<string, string | number | boolean | string[] | null>

export function paramLabel(p: BoxParam): string {
  return p.label ?? p.name
}

export function initialValues(m: BoxModule): FormValues {
  const v: FormValues = {}
  for (const p of m.params) {
    const control = normalizeParam(p)
    if (p.default !== undefined && p.default !== null) {
      v[p.name] = p.default as string | number | boolean
      continue
    }
    switch (control) {
      case 'select':
        v[p.name] = normalizeOptions(p.options)[0]?.value ?? ''
        break
      case 'multiselect':
      case 'kv':
        v[p.name] = []
        break
      case 'file':
        v[p.name] = null
        break
      case 'switch':
        v[p.name] = false
        break
      case 'int':
      case 'slider':
        v[p.name] = p.min ?? 0
        break
      default:
        v[p.name] = ''
    }
  }
  return v
}

export function collectRequest(
  m: BoxModule,
  values: FormValues,
): { request: Record<string, unknown>; missing: string[] } {
  const request: Record<string, unknown> = {}
  const missing: string[] = []
  for (const p of m.params) {
    if (!isParamVisible(p, values)) continue // 不可见参数不校验也不发送
    const v = values[p.name]
    const empty =
      v === '' || v === undefined || v === null || (Array.isArray(v) && v.length === 0)
    if (p.required && empty) {
      missing.push(paramLabel(p))
      continue
    }
    if (empty) continue // 非必填空值不发送，核心用默认
    const control = normalizeParam(p)
    request[p.name] = control === 'int' || control === 'slider' || control === 'number' ? Number(v) : v
  }
  return { request, missing }
}

/** 示例回填：只写入 params 里存在的键（kv/multiselect 等数组类型原样传入） */
export function applyExample(m: BoxModule, values: FormValues, example: BoxExample): FormValues {
  const next = { ...values }
  for (const [k, val] of Object.entries(example.request)) {
    if (m.params.some((p) => p.name === k)) next[k] = val as string | number | boolean | string[] | null
  }
  return next
}

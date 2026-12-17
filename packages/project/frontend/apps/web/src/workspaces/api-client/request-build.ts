// 请求表单态 → net.http.request payload 组装（DEV-11 F2，spec §4.4）
// 纯函数：query/headers 启用行合成、auth 转换、body 三形态、Content-Type 规则
import { interpolate, collectUndefined } from './interpolate'

export interface ParamRow {
  key: string
  value: string
  enabled: boolean
}

export interface AuthConfig {
  type: 'none' | 'basic' | 'bearer' | 'api_key'
  user?: string
  pass?: string
  token?: string
  name?: string // api_key 参数名（header 名或 query 参数名），默认 X-API-Key
  key?: string
  in?: 'header' | 'query' // api_key 位置，默认 header
}

export interface ApiRequestForm {
  method: string
  url: string
  query: ParamRow[]
  headers: ParamRow[]
  auth: AuthConfig
  bodyType: 'none' | 'raw' | 'urlencoded'
  bodyRaw: string
  bodyRawLang: 'json' | 'text' | 'xml' | 'html'
  bodyForm: ParamRow[]
}

export interface BuiltRequest {
  payload: {
    url: string
    method: string
    headers: Record<string, string>
    body?: string
    timeout_ms?: number
  }
  warnings: string[] // 未定义的环境变量提示
}

const BODY_LANG_CONTENT_TYPE: Record<string, string> = {
  json: 'application/json',
  xml: 'application/xml',
  html: 'text/html',
}

/** 表单态 + 环境变量表 → bridge payload（插值 → query/headers/auth/body 组装） */
export function buildHttpPayload(form: ApiRequestForm, vars: Record<string, string>): BuiltRequest {
  const warnings: string[] = []
  const iv = (s: string): string => {
    warnings.push(...collectUndefined(s, vars).map((n) => `未定义的环境变量 {{${n}}}`))
    return interpolate(s, vars)
  }

  const method = (form.method || 'GET').toUpperCase()

  // URL + query 启用行合成（URL 里已有的 query 原样保留，参数表追加）
  let url = iv(form.url || '').trim()
  const extraQuery = (form.query ?? [])
    .filter((r) => r.enabled && r.key.trim())
    .map((r) => `${encodeURIComponent(iv(r.key))}=${encodeURIComponent(iv(r.value))}`)
  if (extraQuery.length) url += (url.includes('?') ? '&' : '?') + extraQuery.join('&')

  // headers 启用行（插值只作用值）
  const headers: Record<string, string> = {}
  for (const r of form.headers ?? []) {
    if (!r.enabled || !r.key.trim()) continue
    headers[r.key.trim()] = iv(r.value)
  }

  // auth → headers / query（spec §4.4）
  const auth = form.auth ?? { type: 'none' }
  if (auth.type === 'basic') {
    const raw = `${iv(auth.user ?? '')}:${iv(auth.pass ?? '')}`
    headers['Authorization'] = `Basic ${btoa(raw)}`
  } else if (auth.type === 'bearer') {
    headers['Authorization'] = `Bearer ${iv(auth.token ?? '')}`
  } else if (auth.type === 'api_key') {
    const name = auth.name?.trim() || 'X-API-Key'
    const key = iv(auth.key ?? '')
    if ((auth.in ?? 'header') === 'query') {
      url += (url.includes('?') ? '&' : '?') + `${encodeURIComponent(name)}=${encodeURIComponent(key)}`
    } else {
      headers[name] = key
    }
  }

  // body 三形态
  let body: string | undefined
  if (method !== 'GET' && method !== 'HEAD') {
    if (form.bodyType === 'raw' && form.bodyRaw.length) {
      body = iv(form.bodyRaw)
      if (form.bodyRawLang === 'json' && !hasHeader(headers, 'content-type')) {
        headers['Content-Type'] = 'application/json'
      } else if (form.bodyRawLang !== 'json' && !hasHeader(headers, 'content-type')) {
        headers['Content-Type'] = BODY_LANG_CONTENT_TYPE[form.bodyRawLang] ?? 'text/plain'
      }
    } else if (form.bodyType === 'urlencoded') {
      const parts = (form.bodyForm ?? [])
        .filter((r) => r.enabled && r.key.trim())
        .map((r) => `${encodeURIComponent(iv(r.key))}=${encodeURIComponent(iv(r.value))}`)
      body = parts.join('&')
      if (!hasHeader(headers, 'content-type')) {
        headers['Content-Type'] = 'application/x-www-form-urlencoded'
      }
    }
  }
  // GET/HEAD 忽略 body（桥层也会拒，UI 不提供入口）

  const payload: BuiltRequest['payload'] = { url, method, headers }
  if (body !== undefined) payload.body = body
  return { payload, warnings: [...new Set(warnings)] }
}

function hasHeader(headers: Record<string, string>, lowerName: string): boolean {
  return Object.keys(headers).some((k) => k.toLowerCase() === lowerName)
}

/** curl 导入回填：devtools.curl op=parse 的 request → 表单态（auth 还原为 Auth 配置） */
export function curlResultToForm(parsed: Record<string, unknown>): ApiRequestForm {
  const method = String(parsed.method ?? 'GET')
  const url = String(parsed.url ?? '')
  const headers: ParamRow[] = []
  let auth: AuthConfig = { type: 'none' }
  for (const pair of (parsed.headers as unknown[] | undefined) ?? []) {
    const [k, v] = pair as [string, string]
    if (/^authorization$/i.test(k)) {
      const m = /^basic\s+(.+)$/i.exec(v)
      if (m) {
        try {
          const [u, ...rest] = atob(m[1]).split(':')
          auth = { type: 'basic', user: u ?? '', pass: rest.join(':') }
        } catch {
          auth = { type: 'basic', user: '', pass: '' }
        }
        continue // 进 Auth 区，不再出现在 Headers 表
      }
      const b = /^bearer\s+(.+)$/i.exec(v)
      if (b) {
        auth = { type: 'bearer', token: b[1] }
        continue
      }
    }
    headers.push({ key: k, value: v, enabled: true })
  }
  // URL 上已有的 query 进参数表（便于逐项编辑）
  const query: ParamRow[] = []
  let basePath = url
  const qmark = url.indexOf('?')
  if (qmark >= 0) {
    basePath = url.slice(0, qmark)
    for (const part of url.slice(qmark + 1).split('&')) {
      if (!part) continue
      const eq = part.indexOf('=')
      const k = eq < 0 ? part : part.slice(0, eq)
      const v = eq < 0 ? '' : part.slice(eq + 1)
      const dec = (s: string): string => {
        try {
          return decodeURIComponent(s)
        } catch {
          return s
        }
      }
      query.push({ key: dec(k), value: dec(v), enabled: true })
    }
  }
  return {
    method,
    url: basePath,
    query,
    headers,
    auth,
    bodyType: parsed.body ? 'raw' : 'none',
    bodyRaw: String(parsed.body ?? ''),
    bodyRawLang: 'json',
    bodyForm: [],
  }
}

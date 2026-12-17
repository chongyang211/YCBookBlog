// host-bridge —— 宿主能力桥（spec DEV-10 §4.2）
//
// 契约：has(capability) / call(capability, payload, opts)；统一抛 HostCallError（七码）。
// Web 实现（createWebHostBridge）内置三个能力：
//   net.http.request  fetch HTTP 检查（超时/取消/10MB 上限/CORS 分类）
//   net.dns.resolve   DoH JSON API 多解析器并发（allSettled，单个失败不影响其余）
//   net.rdap.lookup   rdap.org 引导 + 结构化提取
// handlers 参数可覆盖内置实现或追加新能力（桌面端/测试注入用）。
// 约束：不做代理中转；错误脱敏（不透出请求头/响应敏感头原文）。

export type HostErrorCode =
  | 'NO_CAPABILITY'
  | 'CORS'
  | 'TIMEOUT'
  | 'NETWORK'
  | 'INVALID'
  | 'CANCELLED'
  | 'UNKNOWN'

export const DESKTOP_HINT = '网页端受浏览器跨域限制，请使用桌面端获得完整能力'

export class HostCallError extends Error {
  constructor(
    public readonly code: HostErrorCode,
    message: string,
    public readonly hint?: string,
  ) {
    super(message)
    this.name = 'HostCallError'
  }
}

export interface HostCallOptions {
  /** 调用方主动取消（区别于超时 → CANCELLED） */
  signal?: AbortSignal
}

export type HostHandler = (payload: unknown, opts: HostCallOptions) => Promise<unknown>

export interface HostBridge {
  has(capability: string): boolean
  call(capability: string, payload: unknown, opts?: HostCallOptions): Promise<unknown>
}

// ---- 通用工具 ----

const DEFAULT_TIMEOUT_MS = 15_000
const MAX_BODY_BYTES = 10 * 1024 * 1024 // 10MB

function isCrossOrigin(url: string): boolean {
  try {
    const origin =
      typeof location !== 'undefined' && location.origin ? location.origin : null
    if (!origin || origin === 'null') return true // 无宿主环境（测试/ssr）视为跨域
    return new URL(url, origin).origin !== origin
  } catch {
    return true
  }
}

function classifyFetchError(e: unknown, url: string, callerAborted: boolean): HostCallError {
  if (e instanceof HostCallError) return e
  if (e instanceof DOMException && e.name === 'AbortError') {
    return callerAborted
      ? new HostCallError('CANCELLED', '请求已取消')
      : new HostCallError('TIMEOUT', '请求超时')
  }
  if (e instanceof TypeError) {
    return isCrossOrigin(url)
      ? new HostCallError('CORS', `目标 ${url} 未开放跨域访问，浏览器无法读取响应`, DESKTOP_HINT)
      : new HostCallError('NETWORK', '网络请求失败，请检查本机网络连接')
  }
  return new HostCallError('UNKNOWN', e instanceof Error ? e.message : String(e))
}

/** 合并外部 signal 与内部超时信号；返回 callerAborted 判定用状态 */
function linkSignals(timeoutMs: number, external?: AbortSignal) {
  const ctrl = new AbortController()
  const timer = setTimeout(() => ctrl.abort(new DOMException('timeout', 'AbortError')), timeoutMs)
  let callerAborted = false
  const onExternalAbort = () => {
    callerAborted = true
    ctrl.abort(new DOMException('cancelled', 'AbortError'))
  }
  if (external) {
    if (external.aborted) onExternalAbort()
    else external.addEventListener('abort', onExternalAbort, { once: true })
  }
  const dispose = () => {
    clearTimeout(timer)
    external?.removeEventListener('abort', onExternalAbort)
  }
  return { signal: ctrl.signal, dispose, callerAborted: () => callerAborted }
}

function requireString(payload: Record<string, unknown>, field: string, cap: string): string {
  const v = payload[field]
  if (typeof v !== 'string' || !v.trim())
    throw new HostCallError('INVALID', `${cap}：缺少非空字符串参数 ${field}`)
  return v.trim()
}

// ---- net.http.request ----

async function httpInspect(payload: unknown, opts: HostCallOptions): Promise<unknown> {
  const p = (payload ?? {}) as Record<string, unknown>
  const url = requireString(p, 'url', 'net.http.request')
  const method = typeof p.method === 'string' && p.method.trim() ? p.method.trim().toUpperCase() : 'GET'
  const timeoutMs = typeof p.timeout_ms === 'number' && p.timeout_ms > 0 ? p.timeout_ms : DEFAULT_TIMEOUT_MS
  const headers = (p.headers && typeof p.headers === 'object' ? p.headers : {}) as Record<string, string>

  // probe 模式：no-cors 只报可达性（opaque 响应无状态/头可读）
  if (p.mode === 'probe') {
    const { signal, dispose, callerAborted } = linkSignals(timeoutMs, opts.signal)
    const started = performance.now()
    try {
      await fetch(url, { mode: 'no-cors', method: method === 'HEAD' ? 'HEAD' : 'GET', signal })
      return {
        ok: true,
        probe: true,
        reachable: true,
        note: '可达（细节受 CORS 限制）',
        elapsed_ms: Math.round(performance.now() - started),
        url_final: url,
      }
    } catch (e) {
      dispose()
      throw classifyFetchError(e, url, callerAborted())
    }
  }

  const { signal, dispose, callerAborted } = linkSignals(timeoutMs, opts.signal)
  const started = performance.now()
  // 请求体：仅 cors 模式；GET/HEAD 不允许带体（fetch 语义）
  const reqBody = typeof p.body === 'string' && p.body.length > 0 ? p.body : undefined
  if (reqBody !== undefined && (method === 'GET' || method === 'HEAD')) {
    dispose()
    throw new HostCallError('INVALID', `${method} 请求不能携带请求体`)
  }
  let res: Response
  try {
    res = await fetch(url, {
      method,
      headers,
      ...(reqBody !== undefined ? { body: reqBody } : {}),
      signal,
      redirect: 'follow',
    })
  } catch (e) {
    dispose()
    throw classifyFetchError(e, url, callerAborted())
  }

  let bodyText = ''
  let bodyTruncated = false
  const declared = res.headers.get('content-length')
  if (declared && Number(declared) > MAX_BODY_BYTES) {
    dispose()
    throw new HostCallError(
      'INVALID',
      `响应体超过 10MB 上限（Content-Length ${declared}），已拒绝读取`,
    )
  }
  try {
    bodyText = await res.text()
    if (new TextEncoder().encode(bodyText).length > MAX_BODY_BYTES) {
      bodyText = ''
      bodyTruncated = true
    }
  } catch {
    bodyTruncated = true // 读取失败如实降级为空体
  }
  dispose()

  const readable: Record<string, string> = {}
  res.headers.forEach((v, k) => {
    readable[k] = v
  })
  return {
    ok: true,
    status: res.status,
    status_text: res.statusText,
    headers: readable,
    body_text: bodyText,
    body_truncated: bodyTruncated,
    elapsed_ms: Math.round(performance.now() - started),
    url_final: res.url || url,
  }
}

// ---- net.dns.resolve（DoH JSON API） ----

export const DNS_TYPE_IDS: Record<string, number> = {
  A: 1,
  NS: 2,
  CNAME: 5,
  SOA: 6,
  PTR: 12,
  MX: 15,
  TXT: 16,
  AAAA: 28,
  SRV: 33,
  CAA: 257,
}

const RCODES: Record<number, string> = {
  0: 'NOERROR',
  1: 'FORMERR',
  2: 'SERVFAIL',
  3: 'NXDOMAIN',
  4: 'NOTIMP',
  5: 'REFUSED',
}

export interface DohResolver {
  id: string
  url: string
  headers?: Record<string, string>
}

/** 默认三家 DoH（spec §8-5）；resolvers 参数可覆盖/追加（自定义端点） */
export const DEFAULT_DOH_RESOLVERS: DohResolver[] = [
  { id: 'dns.google', url: 'https://dns.google/resolve' },
  { id: 'cloudflare-dns.com', url: 'https://cloudflare-dns.com/dns-query', headers: { Accept: 'application/dns-json' } },
  { id: 'dns.alidns.com', url: 'https://dns.alidns.com/resolve' },
]

function normalizeResolvers(input: unknown): DohResolver[] {
  const list = Array.isArray(input) && input.length ? input : DEFAULT_DOH_RESOLVERS
  return list.map((r) => {
    if (typeof r === 'string') {
      return { id: new URL(r).hostname, url: r }
    }
    const o = r as Partial<DohResolver>
    if (!o.url) throw new HostCallError('INVALID', 'net.dns.resolve：解析器端点缺少 url')
    return { id: o.id || new URL(o.url).hostname, url: o.url, headers: o.headers }
  })
}

async function queryDoh(
  resolver: DohResolver,
  name: string,
  typeId: number,
  timeoutMs: number,
  opts: HostCallOptions,
): Promise<unknown> {
  const u = new URL(resolver.url)
  u.searchParams.set('name', name)
  u.searchParams.set('type', String(typeId))
  const { signal, dispose, callerAborted } = linkSignals(timeoutMs, opts.signal)
  const started = performance.now()
  try {
    const res = await fetch(u.toString(), {
      headers: { Accept: 'application/dns-json', ...(resolver.headers ?? {}) },
      signal,
    })
    if (!res.ok) {
      return {
        resolver: resolver.id,
        ok: false,
        error: `HTTP ${res.status}`,
        elapsed_ms: Math.round(performance.now() - started),
      }
    }
    const data = (await res.json()) as {
      Status?: number
      Answer?: Array<{ name?: string; type?: number; TTL?: number; data?: string }>
    }
    return {
      resolver: resolver.id,
      ok: true,
      status: data.Status ?? -1,
      rcode: RCODES[data.Status ?? -1] ?? `RCODE_${data.Status}`,
      nxdomain: data.Status === 3,
      answers: (data.Answer ?? []).map((a) => ({
        name: a.name ?? name,
        type: a.type,
        ttl: a.TTL,
        data: a.data,
      })),
      elapsed_ms: Math.round(performance.now() - started),
    }
  } catch (e) {
    const err = classifyFetchError(e, u.toString(), callerAborted())
    return {
      resolver: resolver.id,
      ok: false,
      error: err.message,
      code: err.code,
      elapsed_ms: Math.round(performance.now() - started),
    }
  } finally {
    dispose()
  }
}

async function dnsResolve(payload: unknown, opts: HostCallOptions): Promise<unknown> {
  const p = (payload ?? {}) as Record<string, unknown>
  const name = requireString(p, 'name', 'net.dns.resolve')
  const typeName = typeof p.type === 'string' && p.type.trim() ? p.type.trim().toUpperCase() : 'A'
  const typeId = typeof p.type === 'number' ? p.type : DNS_TYPE_IDS[typeName]
  if (!typeId) throw new HostCallError('INVALID', `net.dns.resolve：不支持的记录类型 ${typeName}`)
  const resolvers = normalizeResolvers(p.resolvers)
  const timeoutMs = typeof p.timeout_ms === 'number' && p.timeout_ms > 0 ? p.timeout_ms : DEFAULT_TIMEOUT_MS
  const results = await Promise.allSettled(resolvers.map((r) => queryDoh(r, name, typeId, timeoutMs, opts)))
  return results.map((r) =>
    r.status === 'fulfilled'
      ? r.value
      : { resolver: '', ok: false, error: r.reason instanceof Error ? r.reason.message : String(r.reason) },
  )
}

// ---- net.rdap.lookup ----

const RDAP_BOOTSTRAP = 'https://rdap.org/domain/'

function daysUntil(iso: string): number | null {
  const t = Date.parse(iso)
  if (Number.isNaN(t)) return null
  return Math.floor((t - Date.now()) / 86_400_000)
}

function vcardName(entity: { vcardArray?: unknown[]; handle?: string }): string | null {
  const vcard = entity.vcardArray?.[1]
  if (Array.isArray(vcard)) {
    for (const item of vcard) {
      if (Array.isArray(item) && item[0] === 'fn' && typeof item[3] === 'string') return item[3]
    }
  }
  return entity.handle ?? null
}

async function rdapLookup(payload: unknown, opts: HostCallOptions): Promise<unknown> {
  const p = (payload ?? {}) as Record<string, unknown>
  const domain = requireString(p, 'domain', 'net.rdap.lookup').replace(/\.$/, '')
  const url = RDAP_BOOTSTRAP + encodeURIComponent(domain)
  const { signal, dispose, callerAborted } = linkSignals(DEFAULT_TIMEOUT_MS, opts.signal)
  const started = performance.now()
  let res: Response
  try {
    res = await fetch(url, { headers: { Accept: 'application/rdap+json' }, signal })
  } catch (e) {
    dispose()
    throw classifyFetchError(e, url, callerAborted())
  }
  if (!res.ok) {
    const elapsed = Math.round(performance.now() - started)
    dispose()
    return {
      ok: false,
      domain,
      error: res.status === 404 ? `未查到 ${domain} 的注册记录（RDAP 404）` : `RDAP 查询 HTTP ${res.status}`,
      status: res.status,
      elapsed_ms: elapsed,
    }
  }
  let data: {
    events?: Array<{ eventAction?: string; eventDate?: string }>
    entities?: Array<{ roles?: string[]; vcardArray?: unknown[]; handle?: string }>
    nameservers?: Array<{ ldhName?: string }>
    status?: string[]
  }
  try {
    data = await res.json()
  } catch {
    dispose()
    throw new HostCallError('INVALID', 'RDAP 响应不是合法 JSON')
  }
  dispose()

  const events: Record<string, string> = {}
  for (const ev of data.events ?? []) {
    if (ev.eventAction && ev.eventDate) events[ev.eventAction] = ev.eventDate
  }
  const registrarEntity = (data.entities ?? []).find((e) => e.roles?.includes('registrar'))
  const expiry = events.expiration
  const result: Record<string, unknown> = {
    ok: true,
    domain,
    url_final: res.url || url,
    registrar: registrarEntity ? vcardName(registrarEntity) : null,
    events,
    nameservers: (data.nameservers ?? []).map((n) => n.ldhName).filter(Boolean),
    status: data.status ?? [],
    elapsed_ms: Math.round(performance.now() - started),
  }
  if (expiry) {
    result.expiration = expiry
    const days = daysUntil(expiry)
    if (days !== null) result.days_to_expiry = days
  }
  return result
}

// ---- 桥 ----

/** Web 宿主能力桥；handlers 覆盖内置能力或追加新能力 */
export function createWebHostBridge(handlers: Record<string, HostHandler> = {}): HostBridge {
  const registry: Record<string, HostHandler> = {
    'net.http.request': httpInspect,
    'net.dns.resolve': dnsResolve,
    'net.rdap.lookup': rdapLookup,
    ...handlers,
  }
  return {
    has(capability: string): boolean {
      return capability in registry
    },
    async call(capability: string, payload: unknown, opts: HostCallOptions = {}): Promise<unknown> {
      const handler = registry[capability]
      if (!handler) throw new HostCallError('NO_CAPABILITY', `宿主未提供能力 ${capability}`)
      try {
        return await handler(payload, opts)
      } catch (e) {
        if (e instanceof HostCallError) throw e
        throw new HostCallError('UNKNOWN', e instanceof Error ? e.message : String(e))
      }
    },
  }
}

import { afterEach, beforeEach, describe, expect, it, vi } from 'vitest'
import { createWebHostBridge, HostCallError, registerHostModules, type BoxModule } from 'box-bridge'

// fetch mock（每用例自行装配，afterEach 恢复）
const fetchMock = vi.fn()
vi.stubGlobal('fetch', fetchMock)

afterEach(() => {
  fetchMock.mockReset()
  vi.unstubAllGlobals()
  vi.stubGlobal('fetch', fetchMock)
})

const okRes = (body: unknown, init: ResponseInit = {}) =>
  new Response(JSON.stringify(body), { status: 200, headers: { 'content-type': 'application/json' }, ...init })

describe('createWebHostBridge 契约', () => {
  it('has：内置三能力，未知能力 false', () => {
    const b = createWebHostBridge()
    expect(b.has('net.http.request')).toBe(true)
    expect(b.has('net.dns.resolve')).toBe(true)
    expect(b.has('net.rdap.lookup')).toBe(true)
    expect(b.has('net.ports')).toBe(false)
  })
  it('call 未知能力 → NO_CAPABILITY', async () => {
    const b = createWebHostBridge()
    await expect(b.call('net.whois', {})).rejects.toMatchObject({ code: 'NO_CAPABILITY' })
  })
  it('handlers 可覆盖内置与追加新能力', async () => {
    const b = createWebHostBridge({
      'net.http.request': async () => ({ ok: true, status: 418 }),
      'net.whois': async (p) => p,
    })
    expect(b.has('net.whois')).toBe(true)
    await expect(b.call('net.http.request', { url: 'https://x' })).resolves.toMatchObject({ status: 418 })
  })
  it('普通异常统一包装为 UNKNOWN', async () => {
    const b = createWebHostBridge({ 'x.y': async () => { throw new Error('boom') } })
    await expect(b.call('x.y', {})).rejects.toMatchObject({ code: 'UNKNOWN' })
  })
})

describe('net.http.request', () => {
  it('成功包络：状态/头/耗时/最终 URL', async () => {
    fetchMock.mockResolvedValueOnce(new Response('hello', { status: 201, headers: { 'x-tag': 't1' } }))
    const res = (await createWebHostBridge().call('net.http.request', { url: 'https://a.example' })) as Record<string, unknown>
    expect(res.status).toBe(201)
    expect(res.body_text).toBe('hello')
    // mock Response.url 为空 → 回退请求 URL；真实 fetch 为重定向后的最终 URL
    expect(res.url_final).toBe('https://a.example')
    expect((res.headers as Record<string, string>)['x-tag']).toBe('t1')
    expect(typeof res.elapsed_ms).toBe('number')
    expect(fetchMock.mock.calls[0][1].method).toBe('GET')
  })
  it('HTTP 4xx/5xx 不抛错（透传状态）', async () => {
    fetchMock.mockResolvedValueOnce(new Response('nope', { status: 503 }))
    const res = (await createWebHostBridge().call('net.http.request', { url: 'https://a.example' })) as Record<string, unknown>
    expect(res.status).toBe(503)
  })
  it('AbortError（超时）→ TIMEOUT；外部 signal 取消 → CANCELLED', async () => {
    fetchMock.mockRejectedValueOnce(new DOMException('timeout', 'AbortError'))
    await expect(createWebHostBridge().call('net.http.request', { url: 'https://a.example' })).rejects.toMatchObject({ code: 'TIMEOUT' })

    const ctrl = new AbortController()
    fetchMock.mockImplementationOnce((_u: string, init: RequestInit) => {
      ctrl.abort()
      return new Promise((_resolve, reject) => reject(new DOMException('cancelled', 'AbortError')))
    })
    await expect(
      createWebHostBridge().call('net.http.request', { url: 'https://a.example' }, { signal: ctrl.signal }),
    ).rejects.toMatchObject({ code: 'CANCELLED' })
  })
  it('TypeError → NETWORK（无宿主环境按跨域处理为 CORS）', async () => {
    fetchMock.mockRejectedValueOnce(new TypeError('Failed to fetch'))
    await expect(createWebHostBridge().call('net.http.request', { url: 'https://a.example' })).rejects.toMatchObject({
      code: 'CORS',
    })
  })
  it('Content-Length 超 10MB → INVALID 不读体', async () => {
    fetchMock.mockResolvedValueOnce(new Response('', { headers: { 'content-length': String(11 * 1024 * 1024) } }))
    await expect(createWebHostBridge().call('net.http.request', { url: 'https://a.example' })).rejects.toMatchObject({
      code: 'INVALID',
    })
  })
  it('缺 url → INVALID', async () => {
    await expect(createWebHostBridge().call('net.http.request', {})).rejects.toMatchObject({ code: 'INVALID' })
  })
  it('POST 带 body 透传 fetch init；GET 带 body → INVALID', async () => {
    fetchMock.mockResolvedValueOnce(new Response('ok'))
    await createWebHostBridge().call('net.http.request', { url: 'https://a.example', method: 'POST', body: 'k=1' })
    expect(fetchMock.mock.calls[0][1].body).toBe('k=1')
    fetchMock.mockResolvedValueOnce(new Response('ok'))
    await createWebHostBridge().call('net.http.request', { url: 'https://a.example', method: 'GET', body: 'x' })
      .then(() => { throw new Error('should reject') })
      .catch((e: HostCallError) => expect(e.code).toBe('INVALID'))
    // HEAD 同理
    fetchMock.mockResolvedValueOnce(new Response(''))
    await createWebHostBridge().call('net.http.request', { url: 'https://a.example', method: 'HEAD', body: 'x' })
      .then(() => { throw new Error('should reject') })
      .catch((e: HostCallError) => expect(e.code).toBe('INVALID'))
    // 空串 body 视为无体（本用例有效 fetch 共 2 次：POST 与此处的 GET）
    fetchMock.mockResolvedValueOnce(new Response('ok'))
    await createWebHostBridge().call('net.http.request', { url: 'https://a.example', method: 'GET', body: '' })
    expect(fetchMock.mock.calls[1][1].body).toBeUndefined()
  })
  it('probe 模式：no-cors 可达性（opaque 也算可达）', async () => {
    fetchMock.mockResolvedValueOnce({ status: 0, type: 'opaque' } as unknown as Response) // 模拟 opaque
    const res = (await createWebHostBridge().call('net.http.request', { url: 'https://a.example', mode: 'probe' })) as Record<string, unknown>
    expect(res.probe).toBe(true)
    expect(res.reachable).toBe(true)
    expect(String(res.note)).toContain('可达')
    expect(fetchMock.mock.calls[0][1].mode).toBe('no-cors')
  })
})

describe('net.dns.resolve', () => {
  it('多解析器并发：全部成功时透传 answers/rcode', async () => {
    fetchMock.mockImplementation(async () => okRes({ Status: 0, Answer: [{ name: 'example.com.', type: 1, TTL: 300, data: '93.184.216.34' }] }))
    const res = (await createWebHostBridge().call('net.dns.resolve', { name: 'example.com', type: 'A' })) as Array<Record<string, unknown>>
    expect(res).toHaveLength(3) // 默认三家
    for (const r of res) {
      expect(r.ok).toBe(true)
      expect(r.rcode).toBe('NOERROR')
      expect((r.answers as Array<{ data: string }>)[0].data).toBe('93.184.216.34')
    }
    expect(fetchMock).toHaveBeenCalledTimes(3)
  })
  it('单个解析器失败不影响其余（allSettled）', async () => {
    fetchMock.mockImplementation(async (u: string) => {
      if (u.includes('alidns')) throw new TypeError('Failed to fetch')
      return okRes({ Status: 0, Answer: [] })
    })
    const res = (await createWebHostBridge().call('net.dns.resolve', { name: 'example.com' })) as Array<Record<string, unknown>>
    const alidns = res.find((r) => r.resolver === 'dns.alidns.com')
    expect(alidns?.ok).toBe(false)
    expect(res.filter((r) => r.ok)).toHaveLength(2)
  })
  it('NXDOMAIN → nxdomain 标记', async () => {
    fetchMock.mockResolvedValueOnce(okRes({ Status: 3 }))
    const res = (await createWebHostBridge().call('net.dns.resolve', { name: 'nope.example' })) as Array<Record<string, unknown>>
    expect(res[0]?.nxdomain).toBe(true)
  })
  it('自定义解析器端点 + 非法参数', async () => {
    fetchMock.mockResolvedValueOnce(okRes({ Status: 0, Answer: [] }))
    const res = (await createWebHostBridge().call('net.dns.resolve', {
      name: 'a.com',
      resolvers: [{ id: 'my', url: 'https://doh.my/resolve' }],
    })) as Array<Record<string, unknown>>
    expect(res[0]?.resolver).toBe('my')
    await expect(createWebHostBridge().call('net.dns.resolve', { type: 'A' })).rejects.toMatchObject({ code: 'INVALID' })
    await expect(createWebHostBridge().call('net.dns.resolve', { name: 'a.com', type: 'BOGUS' })).rejects.toMatchObject({ code: 'INVALID' })
  })
})

describe('net.rdap.lookup', () => {
  it('结构化提取：注册商/事件/NS/到期倒计时', async () => {
    // 固定系统时钟：到期日是测试夹具常量，真实时钟流逝会让 days_to_expiry 归零（时间炸弹）
    vi.useFakeTimers()
    vi.setSystemTime(new Date('2026-07-01T00:00:00Z'))
    try {
      fetchMock.mockResolvedValueOnce(
        okRes({
          events: [
            { eventAction: 'registration', eventDate: '2020-01-01T00:00:00Z' },
            { eventAction: 'expiration', eventDate: '2027-01-01T00:00:00Z' },
          ],
          entities: [{ roles: ['registrar'], vcardArray: ['vcard', [['fn', {}, 'text', 'Example Registrar']]] }],
          nameservers: [{ ldhName: 'ns1.example.com' }, { ldhName: 'ns2.example.com' }],
          status: ['client transfer prohibited'],
        }),
      )
      const res = (await createWebHostBridge().call('net.rdap.lookup', { domain: 'example.com' })) as Record<string, unknown>
      expect(res.ok).toBe(true)
      expect(res.registrar).toBe('Example Registrar')
      expect((res.nameservers as string[])).toEqual(['ns1.example.com', 'ns2.example.com'])
      expect(res.expiration).toBe('2027-01-01T00:00:00Z')
      expect(res.days_to_expiry).toBe(184) // 2026-07-01 → 2027-01-01
    } finally {
      vi.useRealTimers()
    }
  })
  it('404 → 业务失败不抛 HostCallError', async () => {
    fetchMock.mockResolvedValueOnce(new Response('', { status: 404 }))
    const res = (await createWebHostBridge().call('net.rdap.lookup', { domain: 'x.com' })) as Record<string, unknown>
    expect(res.ok).toBe(false)
    expect(String(res.error)).toContain('404')
  })
  it('缺 domain → INVALID', async () => {
    await expect(createWebHostBridge().call('net.rdap.lookup', {})).rejects.toMatchObject({ code: 'INVALID' })
  })
})

describe('registerHostModules', () => {
  const base = { abi: 1, categories: [], modules: [] }
  const def: BoxModule = {
    id: 'network.dns',
    category: 'network',
    title: 'DNS 解析',
    params: [],
    result: { type: 'json-tree' },
  }
  it('追加模块且默认 impl=host，不改入参', () => {
    const merged = registerHostModules(base, [def])
    expect(merged.modules).toHaveLength(1)
    expect(merged.modules[0].impl).toBe('host')
    expect(base.modules).toHaveLength(0) // 纯函数
  })
  it('显式 impl 不被覆盖', () => {
    const merged = registerHostModules(base, [{ ...def, impl: 'hybrid' }])
    expect(merged.modules[0].impl).toBe('hybrid')
  })
})

describe('HostCallError', () => {
  it('携带 code 与 hint', () => {
    const e = new HostCallError('CORS', 'msg', 'hint')
    expect(e.code).toBe('CORS')
    expect(e.hint).toBe('hint')
    expect(e.name).toBe('HostCallError')
  })
})

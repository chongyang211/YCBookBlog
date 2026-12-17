import { afterEach, beforeEach, describe, expect, it, vi } from 'vitest'
import type { HostBridge } from 'box-bridge'
import {
  getHostBridge,
  hostInvoke,
  hostModules,
  setHostBridge,
} from '../../src/host/registry'
import { clearHistory, loadHistory, pushHistory } from '../../src/host/history'

// 独立 localStorage 环境（jsdom 已提供，清干净即可）
beforeEach(() => {
  localStorage.clear()
})

// ---- hostModules 形状 ----

describe('hostModules（manifest 定义）', () => {
  it('五个模块：id/category/impl/capabilities/ui', () => {
    const ids = hostModules.map((m) => m.id)
    expect(ids).toEqual([
      'network.dns',
      'network.rdap',
      'network.http.inspect',
      'network.domain',
      'api.request',
    ])
    for (const m of hostModules) {
      expect(m.params.length).toBeGreaterThan(0)
      expect(m.result.type).toBeTruthy()
      expect(m.capabilities?.length).toBeGreaterThan(0)
      for (const c of m.capabilities ?? []) expect(c).toMatch(/^net\./)
    }
  })
  it('工作台挂载：dns → network-dns，domain → network-domain，api.request → api-client', () => {
    const ws = Object.fromEntries(hostModules.map((m) => [m.id, m.ui?.workspace ?? null]))
    expect(ws['network.dns']).toBe('network-dns')
    expect(ws['network.domain']).toBe('network-domain')
    expect(ws['api.request']).toBe('api-client')
    expect(ws['network.rdap']).toBeNull()
    expect(ws['network.http.inspect']).toBeNull()
  })
  it('DNS 记录类型 ≥ 8 种（spec FR-5）', () => {
    const dns = hostModules.find((m) => m.id === 'network.dns')!
    const typeParam = dns.params.find((p) => p.name === 'type')!
    expect((typeParam.options as string[]).length).toBeGreaterThanOrEqual(8)
  })
})

// ---- hostInvoke 分派 ----

describe('hostInvoke（按模块 id 分派能力）', () => {
  const calls: Array<[string, unknown]> = []
  const fakeBridge: HostBridge = {
    has: (c) => true,
    call: async (c, p) => {
      calls.push([c, p])
      return { ok: true, capability: c, payload: p, status: 200, elapsed_ms: 1 }
    },
  }
  beforeEach(() => {
    calls.length = 0
    setHostBridge(fakeBridge)
  })
  afterEach(() => {
    setHostBridge(null)
  })

  it('network.dns → net.dns.resolve（默认 type=A，自定义解析器按行拆分）', async () => {
    await hostInvoke('network.dns', { name: 'example.com' })
    expect(calls[0][0]).toBe('net.dns.resolve')
    expect(calls[0][1]).toMatchObject({ name: 'example.com', type: 'A' })

    await hostInvoke('network.dns', { name: 'a.com', type: 'MX', resolvers: 'https://x/resolve\n https://y/resolve \n' })
    expect(calls[1][1]).toMatchObject({ type: 'MX', resolvers: ['https://x/resolve', 'https://y/resolve'] })
  })
  it('network.rdap → net.rdap.lookup', async () => {
    await hostInvoke('network.rdap', { domain: 'example.com' })
    expect(calls[0][0]).toBe('net.rdap.lookup')
    expect(calls[0][1]).toMatchObject({ domain: 'example.com' })
  })
  it('network.http.inspect → net.http.request + 历史脱敏落档', async () => {
    await hostInvoke('network.http.inspect', { url: 'https://api.example.com/v1?secret=1&token=2', method: 'GET' })
    expect(calls[0][0]).toBe('net.http.request')
    expect(calls[0][1]).toMatchObject({ url: 'https://api.example.com/v1?secret=1&token=2', mode: 'cors' })
    const hist = loadHistory()
    expect(hist).toHaveLength(1)
    expect(hist[0].host).toBe('api.example.com') // hostname，不含 path/query
    expect(hist[0].method).toBe('GET')
    expect(JSON.stringify(hist)).not.toContain('secret=1') // query 不落档
  })
  it('api.request → 表单组装 + net.http.request（不落 network 历史）', async () => {
    const apiHist = await import('../../src/workspaces/api-client/store')
    apiHist.clearHistory()
    await hostInvoke('api.request', {
      method: 'POST',
      url: 'https://httpbin.org/post',
      query: [],
      headers: [],
      auth: { type: 'none' },
      bodyType: 'raw',
      bodyRaw: '{"a":1}',
      bodyRawLang: 'json',
      bodyForm: [],
    })
    expect(calls[0][0]).toBe('net.http.request')
    expect(calls[0][1]).toMatchObject({
      method: 'POST',
      url: 'https://httpbin.org/post',
      body: '{"a":1}',
      headers: expect.objectContaining({ 'Content-Type': 'application/json' }),
    })
    // api.request 走独立历史 key（tb.api.history），不进 network 历史
    expect(loadHistory()).toHaveLength(0)
    expect(apiHist.loadHistory()).toHaveLength(1)
    apiHist.clearHistory()
  })
  it('未知模块报错', async () => {
    await expect(hostInvoke('network.whois', {})).rejects.toThrow('未知宿主模块')
  })
})

// ---- network.domain 体检编排 ----

describe('network.domain（三卡片 allSettled）', () => {
  function fakeBridgeWith(httpBehavior: 'ok' | 'fail'): HostBridge {
    return {
      has: () => true,
      call: async (c: string) => {
        if (c === 'net.dns.resolve') {
          return [{ resolver: 'dns.google', ok: true, rcode: 'NOERROR', answers: [{ data: '1.2.3.4' }] }]
        }
        if (c === 'net.rdap.lookup') return { ok: true, domain: 'a.com', registrar: 'R', days_to_expiry: 100 }
        if (c === 'net.http.request') {
          if (httpBehavior === 'fail') throw new Error('网络请求失败')
          return { ok: true, probe: true, reachable: true, note: '可达（细节受 CORS 限制）' }
        }
        throw new Error(`unexpected ${c}`)
      },
    }
  }

  beforeEach(() => setHostBridge(fakeBridgeWith('ok')))
  afterEach(() => setHostBridge(null))

  it('三卡片并行完成，overview 计数正确', async () => {
    const res = (await hostInvoke('network.domain', { domain: 'a.com' })) as {
      ok: boolean
      cards: Record<string, { ok: boolean }>
      overview: { ok_count: number; total: number }
    }
    expect(res.ok).toBe(true)
    expect(res.overview.total).toBe(3)
    expect(res.overview.ok_count).toBe(3)
    expect(res.cards.dns.ok).toBe(true)
    expect(res.cards.rdap.ok).toBe(true)
    expect(res.cards.http.ok).toBe(true)
  })
  it('单卡片失败不影响其余（RDAP 抛错 → 该卡 fail，其余完成）', async () => {
    setHostBridge({
      has: () => true,
      call: async (c: string) => {
        if (c === 'net.rdap.lookup') throw new Error('RDAP 查询 HTTP 500')
        if (c === 'net.dns.resolve')
          return [{ resolver: 'dns.google', ok: true, rcode: 'NOERROR', answers: [] }]
        return { ok: true, probe: true, reachable: true }
      },
    })
    const res = (await hostInvoke('network.domain', { domain: 'a.com' })) as {
      cards: Record<string, { ok: boolean }>
      overview: { ok_count: number; total: number }
    }
    expect(res.cards.rdap.ok).toBe(false)
    expect(res.cards.dns.ok).toBe(true)
    expect(res.cards.http.ok).toBe(true)
    expect(res.overview.ok_count).toBe(2)
  })
  it('缺 domain 报错；末尾点号去除', async () => {
    await expect(hostInvoke('network.domain', {})).rejects.toThrow('domain')
    const res = (await hostInvoke('network.domain', { domain: 'a.com.' })) as { domain: string }
    expect(res.domain).toBe('a.com')
  })
})

// ---- 历史脱敏 ----

describe('network 历史（tb.network.history，≤50 条）', () => {
  it('push 脱敏：仅 method/host/status/耗时；上限 50', () => {
    pushHistory('GET', 'https://a.example/p?x=1', 200, 10)
    pushHistory('HEAD', 'https://b.example', 0, 20)
    const list = loadHistory()
    expect(list[0]).toMatchObject({ method: 'HEAD', host: 'b.example', status: 0, elapsed_ms: 20 })
    for (let i = 0; i < 60; i++) pushHistory('GET', `https://h${i}.example`, 200, 1)
    expect(loadHistory()).toHaveLength(50)
  })
  it('clearHistory 清空', () => {
    pushHistory('GET', 'https://a.example', 200, 1)
    clearHistory()
    expect(loadHistory()).toHaveLength(0)
  })
  it('非法 URL 截断不落 query', () => {
    pushHistory('GET', 'not a url?secret=1', 200, 1)
    const h = loadHistory()[0]
    expect(h.host).not.toContain('secret')
  })
})

// ---- 单例桥 ----

describe('getHostBridge', () => {
  afterEach(() => setHostBridge(null))
  it('默认返回 Web 桥（含三个内置能力）', () => {
    const b = getHostBridge()
    expect(b.has('net.http.request')).toBe(true)
    expect(b.has('net.dns.resolve')).toBe(true)
    expect(b.has('net.rdap.lookup')).toBe(true)
  })
})

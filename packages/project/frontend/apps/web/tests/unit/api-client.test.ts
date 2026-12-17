import { beforeEach, describe, expect, it } from 'vitest'
import {
  buildHttpPayload,
  curlResultToForm,
  type ApiRequestForm,
} from '../../src/workspaces/api-client/request-build'
import { collectUndefined, interpolate } from '../../src/workspaces/api-client/interpolate'
import {
  clearHistory,
  deleteCollection,
  deleteRequest,
  exportAll,
  importAll,
  loadCollections,
  loadEnvironments,
  loadHistory,
  pushHistory,
  removeHistory,
  saveEnvironments,
  saveRequest,
} from '../../src/workspaces/api-client/store'

beforeEach(() => {
  localStorage.clear()
})

const form = (over: Partial<ApiRequestForm>): ApiRequestForm => ({
  method: 'GET',
  url: 'https://httpbin.org/get',
  query: [],
  headers: [],
  auth: { type: 'none' },
  bodyType: 'none',
  bodyRaw: '',
  bodyRawLang: 'json',
  bodyForm: [],
  ...over,
})

// ---- 插值 ----

describe('interpolate（{{var}} 环境插值）', () => {
  it('基本替换与保留', () => {
    const vars = { host: 'httpbin.org', token: 't1' }
    expect(interpolate('https://{{host}}/get', vars)).toBe('https://httpbin.org/get')
    expect(interpolate('Bearer {{missing}}', vars)).toBe('Bearer {{missing}}')
  })
  it('collectUndefined 去重收集', () => {
    expect(collectUndefined('{{a}}/{{b}}/{{a}}', { a: '1' })).toEqual(['b'])
  })
})

// ---- 请求组装 ----

describe('buildHttpPayload（表单 → bridge payload）', () => {
  it('query 启用行合成 URL（禁用行跳过；已有 query 追加 &）', () => {
    const b = buildHttpPayload(
      form({
        url: 'https://x.y/p?base=1',
        query: [
          { key: 'a', value: '1', enabled: true },
          { key: 'skip', value: 'x', enabled: false },
          { key: '', value: '空 key 行应被跳过', enabled: true },
        ],
      }),
      {},
    )
    expect(b.payload.url).toBe('https://x.y/p?base=1&a=1')
  })
  it('auth basic/bearer/api_key（header 与 query 两式）', () => {
    const b1 = buildHttpPayload(form({ auth: { type: 'basic', user: 'u', pass: 'p' } }), {})
    expect(b1.payload.headers['Authorization']).toBe(`Basic ${btoa('u:p')}`)
    const b2 = buildHttpPayload(form({ auth: { type: 'bearer', token: 't' } }), {})
    expect(b2.payload.headers['Authorization']).toBe('Bearer t')
    const b3 = buildHttpPayload(form({ auth: { type: 'api_key', name: 'X-Key', key: 'k' } }), {})
    expect(b3.payload.headers['X-Key']).toBe('k')
    const b4 = buildHttpPayload(form({ auth: { type: 'api_key', name: 'k', key: 'v', in: 'query' } }), {})
    expect(b4.payload.url).toBe('https://httpbin.org/get?k=v')
  })
  it('body：raw JSON 自动补 Content-Type；urlencoded 编码拼接；GET 忽略 body', () => {
    const raw = buildHttpPayload(
      form({ method: 'POST', bodyType: 'raw', bodyRaw: '{"a":1}', bodyRawLang: 'json' }),
      {},
    )
    expect(raw.payload.body).toBe('{"a":1}')
    expect(raw.payload.headers['Content-Type']).toBe('application/json')
    const enc = buildHttpPayload(
      form({
        method: 'POST',
        bodyType: 'urlencoded',
        bodyForm: [
          { key: 'a b', value: '1&2', enabled: true },
          { key: 'off', value: 'x', enabled: false },
        ],
      }),
      {},
    )
    expect(enc.payload.body).toBe('a%20b=1%262')
    expect(enc.payload.headers['Content-Type']).toBe('application/x-www-form-urlencoded')
    const get = buildHttpPayload(form({ method: 'GET', bodyType: 'raw', bodyRaw: 'x' }), {})
    expect(get.payload.body).toBeUndefined()
  })
  it('显式 Content-Type 不被覆盖；环境插值作用于值并产出 warnings', () => {
    const b = buildHttpPayload(
      form({
        method: 'POST',
        headers: [{ key: 'Content-Type', value: 'text/custom', enabled: true }],
        bodyType: 'raw',
        bodyRaw: 'https://{{host}}',
        bodyRawLang: 'json',
      }),
      {},
    )
    expect(b.payload.headers['Content-Type']).toBe('text/custom')
    const w = buildHttpPayload(form({ url: 'https://{{missing}}/x' }), {})
    expect(w.warnings.some((s) => s.includes('{{missing}}'))).toBe(true)
  })
})

// ---- curl 导入回填 ----

describe('curlResultToForm（parse → 表单）', () => {
  it('headers/Basic auth/body 还原', () => {
    const f = curlResultToForm({
      method: 'POST',
      url: 'https://x.y/p',
      headers: [
        ['K', 'V'],
        ['Authorization', `Basic ${btoa('u:p')}`],
      ],
      body: 'x=1',
      query: [],
    })
    expect(f.method).toBe('POST')
    expect(f.headers).toHaveLength(1) // Authorization 进 Auth 区
    expect(f.headers[0].key).toBe('K')
    expect(f.auth).toEqual({ type: 'basic', user: 'u', pass: 'p' })
    expect(f.bodyType).toBe('raw')
    expect(f.bodyRaw).toBe('x=1')
  })
  it('多条 Authorization 后写覆盖（Bearer 还原）', () => {
    const f = curlResultToForm({
      method: 'GET',
      url: 'https://x.y/p',
      headers: [
        ['Authorization', `Basic ${btoa('u:p')}`],
        ['Authorization', 'Bearer tk'],
      ],
      query: [],
    })
    expect(f.headers).toHaveLength(0)
    expect(f.auth).toEqual({ type: 'bearer', token: 'tk' })
  })
  it('URL query 拆进参数表并解码', () => {
    const f = curlResultToForm({ method: 'GET', url: 'https://x.y/p?a=1&b=%E4%BD%A0' })
    expect(f.url).toBe('https://x.y/p')
    expect(f.query).toEqual([
      { key: 'a', value: '1', enabled: true },
      { key: 'b', value: '你', enabled: true },
    ])
  })
})

// ---- 存储层 ----

describe('api-client store（集合/环境/历史/导出导入）', () => {
  it('集合存取/删除/上限', () => {
    const form1 = form({ url: 'https://a' })
    saveRequest('c1', { id: 'r1', name: '请求 1', form: form1 })
    saveRequest('c1', { id: 'r2', name: '请求 2', form: form1 })
    saveRequest('c2', { id: 'r1', name: '另一集合', form: form1 })
    let cols = loadCollections()
    expect(cols).toHaveLength(2)
    expect(cols[0].requests).toHaveLength(2)
    cols = deleteRequest('c1', 'r1')
    expect(cols[0].requests).toHaveLength(1)
    cols = deleteCollection('c2')
    expect(cols).toHaveLength(1)
  })
  it('历史 ≤50、可单删/清空', () => {
    for (let i = 0; i < 55; i++) pushHistory('GET', `https://h${i}.example`, 200, 1)
    expect(loadHistory()).toHaveLength(50)
    const first = loadHistory()[0]
    removeHistory(first.ts)
    expect(loadHistory()).toHaveLength(49)
    clearHistory()
    expect(loadHistory()).toHaveLength(0)
  })
  it('导出导入往返一致（id 冲突保留本地）', () => {
    saveRequest('c1', { id: 'r1', name: 'N', form: form({ url: 'https://a' }) })
    const envs = saveEnvironments([{ id: 'e1', name: '生产', vars: { host: 'x' } }])
    expect(envs).toHaveLength(1)
    const exported = exportAll()
    expect(exported.version).toBe(1)
    // 清空后导入
    localStorage.clear()
    const merged = importAll(exported)
    expect(merged.collections[0].requests[0].form.url).toBe('https://a')
    expect(merged.environments[0].vars.host).toBe('x')
    // 再次导入同 id → 不重复
    const again = importAll(exported)
    expect(again.collections).toHaveLength(1)
    expect(again.environments).toHaveLength(1)
  })
  it('导入格式错误报错', () => {
    expect(() => importAll({ version: 2 } as never)).toThrow('导入格式不正确')
  })
  it('loadEnvironments 空数据', () => {
    expect(loadEnvironments()).toEqual([])
  })
})

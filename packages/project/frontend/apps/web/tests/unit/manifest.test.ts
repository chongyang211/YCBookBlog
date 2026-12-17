import { describe, expect, it } from 'vitest'
import {
  emptyResultSpec,
  isParamVisible,
  isPlatformSupported,
  moduleLayout,
  moduleStatus,
  normalizeOptions,
  normalizeParam,
  normalizeResultType,
  type BoxModule,
} from 'box-bridge'

const mod = (over: Partial<BoxModule>): BoxModule => ({
  id: 'x',
  category: 'devtools',
  title: 'X',
  params: [],
  result: { type: 'string' },
  ...over,
})

describe('normalizeParam（旧 schema 兼容）', () => {
  it('旧写法 string+options → select', () => {
    expect(normalizeParam({ name: 'op', type: 'string', options: ['a', 'b'] })).toBe('select')
  })
  it('旧写法 string+multiline → textarea', () => {
    expect(normalizeParam({ name: 'text', type: 'string', multiline: true })).toBe('textarea')
  })
  it('string+multiline+language=json → code', () => {
    expect(normalizeParam({ name: 'text', type: 'string', multiline: true, language: 'json' })).toBe(
      'code',
    )
  })
  it('int 有 min+max → slider，否则 int', () => {
    expect(normalizeParam({ name: 'n', type: 'int', min: 0, max: 8 })).toBe('slider')
    expect(normalizeParam({ name: 'n', type: 'int', min: 0 })).toBe('int')
  })
  it('bool → switch，number → number', () => {
    expect(normalizeParam({ name: 'b', type: 'bool' })).toBe('switch')
    expect(normalizeParam({ name: 'n', type: 'number' })).toBe('number')
  })
  it('v2 类型直判与未知类型降级', () => {
    for (const [t, want] of [
      ['kv', 'kv'],
      ['file', 'file'],
      ['secret', 'secret'],
      ['multiselect', 'multiselect'],
      ['code', 'code'],
      ['select', 'select'],
      ['wysiwyg', 'string'], // 未知类型降级文本输入
    ] as const) {
      expect(normalizeParam({ name: 'x', type: t })).toBe(want)
    }
  })
})

describe('normalizeOptions / isParamVisible', () => {
  it('string[] 与对象数组双形态', () => {
    expect(normalizeOptions(['a'])).toEqual([{ value: 'a', label: 'a' }])
    expect(normalizeOptions([{ value: 'v', label: '显示' }])).toEqual([
      { value: 'v', label: '显示' },
    ])
  })
  it('dependsOn 显隐', () => {
    const p = { dependsOn: { op: 'encrypt', mode: ['cbc', 'ctr'] } }
    expect(isParamVisible(p, { op: 'encrypt', mode: 'ctr' })).toBe(true)
    expect(isParamVisible(p, { op: 'decrypt', mode: 'ctr' })).toBe(false)
    expect(isParamVisible(p, { op: 'encrypt', mode: 'ecb' })).toBe(false)
    expect(isParamVisible({}, {})).toBe(true)
  })
})

describe('moduleStatus / moduleLayout / platform', () => {
  it('status 缺省 live', () => {
    expect(moduleStatus({})).toBe('live')
    expect(moduleStatus({ status: 'coming' })).toBe('coming')
  })
  it('layout 分派', () => {
    expect(moduleLayout({})).toEqual({ kind: 'form' })
    expect(moduleLayout({ ui: { layout: 'split' } })).toEqual({ kind: 'split' })
    expect(moduleLayout({ ui: { layout: 'weird', workspace: 'demo' } })).toEqual({
      kind: 'workspace',
      id: 'demo',
    })
    expect(moduleLayout({ ui: { layout: 'weird' } })).toEqual({ kind: 'form' })
  })
  it('platforms 缺省全端可用', () => {
    expect(isPlatformSupported({}, 'web')).toBe(true)
    expect(isPlatformSupported({ platforms: ['desktop'] }, 'web')).toBe(false)
    expect(isPlatformSupported({ platforms: ['desktop', 'web'] }, 'web')).toBe(true)
  })
})

describe('normalizeResultType 别名表', () => {
  it('旧类型映射 v2 渲染器名', () => {
    expect(normalizeResultType('json_diff')).toBe('diff')
    expect(normalizeResultType('jwt')).toBe('json-tree')
    expect(normalizeResultType('cron')).toBe('json-tree')
    expect(normalizeResultType('regex')).toBe('json-tree')
    expect(normalizeResultType('string')).toBe('text')
    expect(normalizeResultType('qrcode')).toBe('qrcode') // 未知别名原样
    expect(normalizeResultType(undefined)).toBe('text')
  })
  it('emptyResultSpec 兜底', () => {
    expect(emptyResultSpec()).toEqual({ type: 'string' })
  })
})

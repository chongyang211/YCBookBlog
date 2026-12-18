import { beforeEach, describe, expect, it } from 'vitest'
import {
  DATA_KEYS,
  clearAllData,
  clearKey,
  exportAllData,
  hasSensitiveData,
  importAllData,
  keyCount,
} from '../../src/settings/data-keys'

beforeEach(() => {
  localStorage.clear()
})

describe('data-keys 登记', () => {
  it('登记 10 个 tb.* key（DEV-16 增视频工坊历史，DEV-20 增媒体预设）', () => {
    expect(DATA_KEYS).toHaveLength(10)
    expect(DATA_KEYS.every((k) => k.key.startsWith('tb.'))).toBe(true)
    const keys = DATA_KEYS.map((k) => k.key)
    expect(keys).toContain('tb.theme')
    expect(keys).toContain('tb.api.collections')
    expect(keys).toContain('tb.api.history')
    expect(keys).toContain('tb.audiostudio.history')
    expect(keys).toContain('tb.videostudio.history')
    expect(keys).toContain('tb.media.presets')
  })
})

describe('exportAllData / importAllData（整包往返）', () => {
  it('导出格式：version 1 + exported_at + 有内容的 key', () => {
    localStorage.setItem('tb.jsonlab.history', JSON.stringify([{ ts: 1 }]))
    localStorage.setItem('tb.theme', 'dark')
    localStorage.setItem('tb.network.history', '[]') // 空数组也原样带出
    const out = exportAllData()
    expect(out.version).toBe(1)
    expect(typeof out.exported_at).toBe('string')
    expect(out.data['tb.theme']).toBe('dark')
    expect(out.data['tb.jsonlab.history']).toEqual([{ ts: 1 }])
    expect(out.data['tb.network.history']).toEqual([])
    expect(out.data['tb.api.collections']).toBeUndefined() // 无内容不进导出
  })

  it('导入整体覆盖写入；未知 key 跳过', () => {
    localStorage.setItem('tb.api.history', JSON.stringify([{ ts: 9, url: 'old' }]))
    const n = importAllData({
      version: 1,
      exported_at: '2026-12-18T00:00:00Z',
      data: {
        'tb.api.history': [{ ts: 1, url: 'new' }],
        'tb.theme': 'light',
        'tb.unknown.key': [1], // 未登记 key 不写入
      },
    })
    expect(n).toBe(2)
    expect(JSON.parse(localStorage.getItem('tb.api.history') ?? '[]')).toEqual([{ ts: 1, url: 'new' }])
    expect(localStorage.getItem('tb.theme')).toBe('light')
  })

  it('导入非 version 1 报错', () => {
    expect(() => importAllData({ version: 2, data: {} })).toThrow('导入格式不正确')
    expect(() => importAllData(null)).toThrow('导入格式不正确')
    expect(() => importAllData({ version: 1, data: 'x' })).toThrow('导入格式不正确')
  })

  it('导出→清空→导入往返一致', () => {
    localStorage.setItem('tb.api.collections', JSON.stringify([{ id: 'c1', name: '集合' }]))
    localStorage.setItem('tb.qrstudio.history', JSON.stringify([1, 2, 3]))
    const snapshot = exportAllData()
    clearAllData()
    expect(localStorage.getItem('tb.api.collections')).toBeNull()
    importAllData(snapshot)
    expect(JSON.parse(localStorage.getItem('tb.api.collections') ?? '[]')).toEqual([{ id: 'c1', name: '集合' }])
    expect(JSON.parse(localStorage.getItem('tb.qrstudio.history') ?? '[]')).toEqual([1, 2, 3])
  })
})

describe('clearAllData / clearKey', () => {
  it('清除全部后各 key 为空，theme 回默认 auto', () => {
    localStorage.setItem('tb.theme', 'dark')
    localStorage.setItem('tb.api.history', JSON.stringify([1]))
    clearAllData()
    expect(localStorage.getItem('tb.api.history')).toBeNull()
    expect(localStorage.getItem('tb.theme')).toBe('auto')
  })

  it('单项清除只动该 key', () => {
    localStorage.setItem('tb.api.history', JSON.stringify([1]))
    localStorage.setItem('tb.theme', 'dark')
    clearKey('tb.api.history')
    expect(localStorage.getItem('tb.api.history')).toBeNull()
    expect(localStorage.getItem('tb.theme')).toBe('dark')
  })
})

describe('keyCount / hasSensitiveData', () => {
  it('list key 计数组长度，value key 有值计 1', () => {
    expect(keyCount('tb.api.history')).toBe(0)
    localStorage.setItem('tb.api.history', JSON.stringify([1, 2, 3]))
    expect(keyCount('tb.api.history')).toBe(3)
    localStorage.setItem('tb.theme', 'dark')
    expect(keyCount('tb.theme')).toBe(1)
    localStorage.setItem('tb.api.history', 'not-json') // 解析失败计 0
    expect(keyCount('tb.api.history')).toBe(0)
  })

  it('敏感判断：接口集合/环境变量非空', () => {
    expect(hasSensitiveData()).toBe(false)
    localStorage.setItem('tb.api.environments', JSON.stringify([{ id: 'e1', vars: { token: 'x' } }]))
    expect(hasSensitiveData()).toBe(true)
    clearAllData()
    localStorage.setItem('tb.api.collections', JSON.stringify([{ id: 'c1' }]))
    expect(hasSensitiveData()).toBe(true)
    localStorage.removeItem('tb.api.collections')
    localStorage.removeItem('tb.api.environments')
    expect(hasSensitiveData()).toBe(false)
  })
})

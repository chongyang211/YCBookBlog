import { describe, expect, it } from 'vitest'
import { applyExample, collectRequest, initialValues, type FormValues } from '../../src/formModel'
import type { BoxModule } from 'box-bridge'

const m: BoxModule = {
  id: 'demo',
  category: 'devtools',
  title: 'Demo',
  result: { type: 'string' },
  params: [
    { name: 'text', type: 'string', multiline: true, required: true },
    { name: 'op', type: 'string', options: ['a', 'b'], default: 'a' },
    { name: 'n', type: 'int', min: 1, max: 9, default: 3 },
    { name: 'flag', type: 'bool', default: false },
    { name: 'mode', type: 'string', options: ['cbc', 'ctr'], dependsOn: { flag: true } },
  ],
}

describe('initialValues', () => {
  it('按 default 与类型零值填充', () => {
    const v = initialValues(m)
    expect(v.text).toBe('')
    expect(v.op).toBe('a')
    expect(v.n).toBe(3)
    expect(v.flag).toBe(false)
    expect(v.mode).toBe('cbc') // select 无 default 取第一项
  })
})

describe('collectRequest', () => {
  it('必填缺失回报；可选空值不发送；int 强转', () => {
    const v = initialValues(m)
    const r = collectRequest(m, v)
    expect(r.missing).toEqual(['text'])
    v.text = 'hello'
    const r2 = collectRequest(m, v)
    expect(r2.missing).toEqual([])
    expect(r2.request.n).toBe(3)
    expect(r2.request.op).toBe('a')
    expect(r2.request).not.toHaveProperty('mode') // flag=false → mode 不可见不发送
    v.flag = true
    v.mode = 'ctr'
    const r3 = collectRequest(m, v)
    expect(r3.request.mode).toBe('ctr')
  })
})

describe('applyExample', () => {
  it('只写入已知参数键', () => {
    const v: FormValues = initialValues(m)
    const next = applyExample(m, v, { label: '示例', request: { text: '{"a":1}', bogus: 1 } })
    expect(next.text).toBe('{"a":1}')
    expect(next).not.toHaveProperty('bogus')
  })
})

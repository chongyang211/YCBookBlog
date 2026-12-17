// jsonlab —— json-lab 工作台纯函数与宿主侧模块（DEV-7 spec §5.2）
import { afterEach, beforeEach, describe, expect, it } from 'vitest'
import {
  DEFAULT_OPTIONS,
  OPS,
  WORKER_THRESHOLD_BYTES,
  buildRequest,
  needsWorker,
  opDef,
} from '../../src/workspaces/json-lab/ops'
import {
  clearHistory,
  loadHistory,
  pushHistory,
  removeHistory,
} from '../../src/workspaces/json-lab/history'
import { EXAMPLES } from '../../src/workspaces/json-lab/examples'
import { validateSchema } from '../../src/workspaces/json-lab/ajv'

describe('ops：操作映射与请求组装', () => {
  it('OPS 覆盖 spec §3.2 的全部操作 tab', () => {
    const ids = OPS.map((o) => o.id)
    for (const id of [
      'pretty',
      'minify',
      'validate',
      'escape',
      'unescape',
      'stats',
      'diff',
      'path',
      'convert',
      'schema',
      'codegen',
    ]) {
      expect(ids).toContain(id)
    }
  })

  it('操作到 invoke 目标映射正确', () => {
    expect(opDef('pretty').moduleId).toBe('devtools.json')
    expect(opDef('diff').moduleId).toBe('devtools.json.diff')
    expect(opDef('path').moduleId).toBe('devtools.json.path')
    expect(opDef('convert').moduleId).toBe('devtools.json.convert')
    expect(opDef('codegen').moduleId).toBe('devtools.json.codegen')
    expect(opDef('schema').moduleId).toBeNull() // 宿主 Ajv
  })

  it('buildRequest 组装各操作参数', () => {
    expect(buildRequest('pretty', '{}', '', DEFAULT_OPTIONS)).toEqual({
      text: '{}',
      op: 'pretty',
      indent: 2,
      sort_keys: false,
    })
    expect(buildRequest('diff', 'a', 'b', DEFAULT_OPTIONS)).toEqual({ a: 'a', b: 'b' })
    expect(buildRequest('path', '[]', '', DEFAULT_OPTIONS)).toEqual({
      text: '[]',
      path: '$',
      limit: 200,
    })
    expect(buildRequest('convert', 'a: 1', '', { ...DEFAULT_OPTIONS, from: 'yaml', to: 'json' }))
      .toEqual({
        text: 'a: 1',
        from: 'yaml',
        to: 'json',
        csv_delimiter: ',',
        csv_header: true,
        xml_root: 'root',
      })
    expect(buildRequest('schema', '{}', '{}', DEFAULT_OPTIONS)).toBeNull()
  })

  it('needsWorker：仅核心操作且超 2MB 才转 worker', () => {
    const big = 'x'.repeat(WORKER_THRESHOLD_BYTES + 1)
    expect(needsWorker('pretty', big)).toBe(true)
    expect(needsWorker('pretty', 'x')).toBe(false)
    expect(needsWorker('schema', big)).toBe(false) // 宿主操作不做 worker（spec §8.7）
  })
})

describe('history：localStorage 存档', () => {
  beforeEach(() => {
    localStorage.clear()
  })
  afterEach(() => {
    localStorage.clear()
  })

  it('push/加载/去重/上限 20', () => {
    for (let i = 0; i < 25; i++) pushHistory('pretty', `input-${i}`)
    let list = loadHistory()
    expect(list.length).toBe(20)
    expect(list[0].text).toBe('input-24')

    pushHistory('pretty', 'input-10') // 已存在 → 去重后提到最前
    list = loadHistory()
    expect(list[0].text).toBe('input-10')
    expect(list.length).toBe(20)
  })

  it('remove 与 clear', () => {
    pushHistory('pretty', 'a')
    const ts = loadHistory()[0].ts
    removeHistory(ts)
    expect(loadHistory()).toHaveLength(0)
    pushHistory('pretty', 'b')
    clearHistory()
    expect(loadHistory()).toHaveLength(0)
  })
})

describe('examples：内置示例', () => {
  it('四组示例均为非空文本', () => {
    expect(EXAMPLES.map((e) => e.name)).toEqual(['嵌套对象', '大数组', '大数字与浮点', '转义文本'])
    for (const ex of EXAMPLES) expect(ex.text.length).toBeGreaterThan(0)
  })
})

describe('ajv：宿主 Schema 校验', () => {
  it('合法数据通过', async () => {
    const r = await validateSchema('{"n":1}', '{"type":"object","required":["n"]}')
    expect(r.ok).toBe(true)
    if (r.ok) expect(r.valid).toBe(true)
  })

  it('数据不合法给错误路径列表', async () => {
    const r = await validateSchema('{"n":"x"}', '{"type":"object","required":["n"],"properties":{"n":{"type":"number"}}}')
    expect(r.ok).toBe(true)
    if (r.ok) {
      expect(r.valid).toBe(false)
      expect(r.errors.length).toBeGreaterThan(0)
      expect(r.errors[0].path).toBe('$.n')
    }
  })

  it('非法 JSON 分别给出数据/Schema 区分提示', async () => {
    const badData = await validateSchema('{bad', '{"type":"object"}')
    expect(badData.ok).toBe(false)
    if (!badData.ok) expect(badData.error).toContain('数据')

    const badSchema = await validateSchema('{}', '{bad')
    expect(badSchema.ok).toBe(false)
    if (!badSchema.ok) expect(badSchema.error).toContain('Schema')
  })

  it('format 关键字（ajv-formats）生效', async () => {
    const r = await validateSchema('{"url":"not-a-url"}', '{"type":"object","properties":{"url":{"type":"string","format":"uri"}}}')
    expect(r.ok).toBe(true)
    if (r.ok) expect(r.valid).toBe(false)
  })
})

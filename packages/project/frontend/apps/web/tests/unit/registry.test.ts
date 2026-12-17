import { describe, expect, it } from 'vitest'
import { h } from 'vue'
import {
  listRenderers,
  registerRenderer,
  resolveRenderer,
} from '../../src/registry/renderers'
import { registerWorkspace, resolveWorkspace } from '../../src/registry/workspaces'
import '../../src/registry/renderers/index' // 内置渲染器自注册

const Demo = { render: () => h('div', 'demo') }

describe('renderers 注册表', () => {
  it('注册与解析；未知类型回退 TextRenderer', () => {
    registerRenderer('demo-test', Demo)
    expect(resolveRenderer('demo-test')).toBe(Demo)
    expect(resolveRenderer('not-registered-anywhere')).toBeDefined()
    expect(listRenderers()).toContain('json-tree')
    expect(listRenderers()).toContain('diff')
  })
  it('覆盖注册', () => {
    const A = { render: () => h('i') }
    const B = { render: () => h('b') }
    registerRenderer('override-test', A)
    expect(resolveRenderer('override-test')).toBe(A)
    registerRenderer('override-test', B)
    expect(resolveRenderer('override-test')).toBe(B)
  })
  it('内置别名渲染器齐备（10 类 + string）', () => {
    for (const t of [
      'text',
      'code',
      'json-tree',
      'diff',
      'keyvalue',
      'table',
      'qrcode',
      'image',
      'cert',
      'http-response',
    ]) {
      expect(listRenderers(), t).toContain(t)
    }
  })
})

describe('workspaces 注册表', () => {
  it('注册/解析/未知返回 null', () => {
    registerWorkspace('demo-ws', Demo)
    expect(resolveWorkspace('demo-ws')).toBe(Demo)
    expect(resolveWorkspace('nope')).toBeNull()
    expect(resolveWorkspace(undefined)).toBeNull()
  })
})

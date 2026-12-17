import { describe, expect, it } from 'vitest'
import { mount } from '@vue/test-utils'
import DiffRenderer from '../../src/registry/renderers/DiffRenderer.vue'
import QrRenderer from '../../src/registry/renderers/QrRenderer.vue'
import { buildTree } from '../../../../packages/box-ui/src/components/json-tree'
import type { BoxModule } from 'box-bridge'

const mod: BoxModule = {
  id: 'devtools.json.diff',
  category: 'devtools',
  title: 'JSON 对比',
  params: [],
  result: { type: 'json_diff' },
}

describe('DiffRenderer', () => {
  it('渲染 devtools.json.diff 真实响应（路径 + 新增/删除/变更徽标）', () => {
    const w = mount(DiffRenderer, {
      props: {
        module: mod,
        result: {
          ok: true,
          valid: true,
          same: false,
          counts: { added: 1, removed: 1, changed: 1 },
          changes: [
            { path: '$.a', kind: 'added', to: 1 },
            { path: '$.b', kind: 'removed', from: 2 },
            { path: '$.c', kind: 'changed', from: 3, to: 4 },
          ],
        },
        spec: mod.result,
      },
    })
    const text = w.text()
    expect(text).toContain('$.a')
    expect(text).toContain('新增')
    expect(text).toContain('删除')
    expect(text).toContain('变更')
  })
})

describe('QrRenderer / QrCanvas', () => {
  it('canvas 尺寸 = size*scale（scale≥4）', () => {
    const w = mount(QrRenderer, {
      props: {
        module: { ...mod, id: 'devtools.qrcode', result: { type: 'qrcode' } },
        result: { modules: '10'.repeat(21), size: 21, version: 1, ecc: 'M' },
        spec: { type: 'qrcode' },
      },
    })
    const canvas = w.find('canvas')
    expect(canvas.exists()).toBe(true)
    expect(Number(canvas.attributes('width'))).toBeGreaterThanOrEqual(21 * 4)
  })
})

describe('buildTree（box-ui 纯函数）', () => {
  it('对象 → 键列表；数组/标量 → 单根', () => {
    const nodes = buildTree({ a: 1, b: [true, null] })
    expect(nodes.map((n) => n.key)).toEqual(['a', 'b'])
    const arr = buildTree([1, 2])
    expect(arr).toHaveLength(1)
    expect(arr[0].type).toBe('array')
    const scalar = buildTree('x')
    expect(scalar[0].type).toBe('string')
  })
})

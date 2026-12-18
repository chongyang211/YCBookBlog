import { describe, expect, it } from 'vitest'
import { mount } from '@vue/test-utils'
import { defineComponent } from 'vue'
import { Button, JsonViewer, RawViewer, Select, Textarea, Input, HIGHLIGHT_LIMIT } from 'box-ui'
import { buildTree, NODE_LIMIT } from 'box-ui'
import { useHotkeys } from '../../src/composables/useHotkeys'

// ---- box-ui 表单控件 a11y（DEV-12 FR-5） ----

describe('box-ui 表单控件 ariaLabel 直达内部控件', () => {
  it('Input：aria-label 落在 <input> 而非 label 包裹层', () => {
    const w = mount(Input, { props: { modelValue: '', ariaLabel: '用户名' } })
    const input = w.find('input')
    expect(input.attributes('aria-label')).toBe('用户名')
    expect(w.find('label').attributes('aria-label')).toBeUndefined()
  })

  it('Textarea：aria-label 落在 <textarea>', () => {
    const w = mount(Textarea, { props: { modelValue: '', ariaLabel: '备注' } })
    expect(w.find('textarea').attributes('aria-label')).toBe('备注')
  })

  it('Select：aria-label 落在 <select>', () => {
    const w = mount(Select, {
      props: { modelValue: 'a', options: [{ value: 'a', label: 'A' }], ariaLabel: '排序' },
    })
    expect(w.find('select').attributes('aria-label')).toBe('排序')
  })

  it('不传 ariaLabel 时不输出该属性', () => {
    const w = mount(Input, { props: { modelValue: '' } })
    expect(w.find('input').attributes('aria-label')).toBeUndefined()
  })
})

describe('Button aria-busy（DEV-12 FR-5）', () => {
  it('loading 时输出 aria-busy=true，否则不输出', () => {
    expect(mount(Button, { props: { loading: true } }).find('button').attributes('aria-busy')).toBe('true')
    expect(mount(Button).find('button').attributes('aria-busy')).toBeUndefined()
  })
})

// ---- JsonViewer / RawViewer region 语义与大文本降级（DEV-12 FR-6/FR-9） ----

describe('JsonViewer / RawViewer region 与阈值', () => {
  it('<pre> 带 role=region 与 aria-label', () => {
    const v = mount(JsonViewer, { props: { code: '{"a":1}' } })
    expect(v.find('pre').attributes('role')).toBe('region')
    expect(v.find('pre').attributes('aria-label')).toBe('结果')
    const r = mount(RawViewer, { props: { code: 'plain' } })
    expect(r.find('pre').attributes('role')).toBe('region')
  })

  it('label prop 透传', () => {
    const v = mount(JsonViewer, { props: { code: 'x', label: '响应体' } })
    expect(v.find('pre').attributes('aria-label')).toBe('响应体')
  })

  it(`超过 ${HIGHLIGHT_LIMIT} 字符降级：提示降级、无高亮 span、纯文本保留`, () => {
    const big = '{"a":' + '1'.repeat(HIGHLIGHT_LIMIT + 1) + '}'
    const v = mount(JsonViewer, { props: { code: big } })
    expect(v.find('.degraded').exists()).toBe(true)
    expect(v.find('pre .tk-str').exists()).toBe(false)
    expect(v.find('pre').text()).toBe(big)
  })

  it('阈值内正常高亮（有 token span）', () => {
    const v = mount(JsonViewer, { props: { code: '{"k": "v"}', language: 'json' } })
    expect(v.find('.degraded').exists()).toBe(false)
    expect(v.find('pre span').exists()).toBe(true)
  })
})

// ---- JsonTree 预构建上限（DEV-12 FR-9） ----

describe('buildTree 预构建上限', () => {
  it('总节点数超过 NODE_LIMIT 时停止展开并标 truncated', () => {
    // 根数组 200 个元素（CHILD_LIMIT 内），每个元素是 150 长度的叶子数组
    // （全量 1+200×151=30201 节点 > 20000 预算）。深度优先构建到预算耗尽后，
    // 剩余元素数组整棵省略（truncated=150）。
    const root: unknown[] = []
    for (let i = 0; i < 200; i++) {
      const inner: unknown[] = []
      for (let j = 0; j < 150; j++) inner.push(`${i}-${j}`)
      root.push(inner)
    }
    const tree = buildTree(root)
    let sawLimitTruncated = false
    let count = 0
    const walk = (nodes: ReturnType<typeof buildTree>): void => {
      for (const n of nodes) {
        count++
        if (n.truncated === 150) sawLimitTruncated = true // 该层 150 项全部未构建
        if (n.children) walk(n.children)
      }
    }
    walk(tree)
    expect(sawLimitTruncated).toBe(true)
    expect(count).toBeLessThan(30201)
    expect(count).toBeGreaterThan(20000) // 预算内部分已完整构建
  })

  it('常量导出：NODE_LIMIT 为 20000', () => {
    expect(NODE_LIMIT).toBe(20000)
  })
})

// ---- useHotkeys 注册/注销配对（DEV-12 FR-10） ----

describe('useHotkeys 注册与注销', () => {
  const makeHost = (reg: (hk: ReturnType<typeof useHotkeys>) => void) =>
    defineComponent({
      setup() {
        reg(useHotkeys())
        return () => null
      },
    })

  const keyEvent = (init: Partial<KeyboardEvent>): KeyboardEvent =>
    new KeyboardEvent('keydown', { bubbles: true, cancelable: true, ...init })

  it('注册后按键触发；卸载后不再触发（无残留监听）', () => {
    const calls: string[] = []
    const w = mount(makeHost((hk) => hk.question(() => calls.push('q'))))
    window.dispatchEvent(keyEvent({ key: '?' }))
    expect(calls).toEqual(['q'])
    w.unmount()
    window.dispatchEvent(keyEvent({ key: '?' }))
    expect(calls).toEqual(['q']) // 卸载后无新增
  })

  it('输入态不触发（textarea 内派发冒泡后仍被过滤），普通态触发', () => {
    const calls: string[] = []
    const w = mount(
      makeHost((hk) => {
        hk.question(() => calls.push('q'))
        hk.slash(() => calls.push('s'))
      }),
    )
    const target = document.createElement('textarea')
    document.body.appendChild(target)
    target.dispatchEvent(keyEvent({ key: '?' }))
    target.dispatchEvent(keyEvent({ key: '/' }))
    expect(calls).toEqual([]) // 输入态被过滤
    window.dispatchEvent(keyEvent({ key: '?' }))
    window.dispatchEvent(keyEvent({ key: '/' }))
    expect(calls).toEqual(['q', 's'])
    target.remove()
    w.unmount()
  })

  it('question 只匹配 ?，单按 / 不触发', () => {
    const calls: string[] = []
    const w = mount(makeHost((hk) => hk.question(() => calls.push('q'))))
    window.dispatchEvent(keyEvent({ key: '/' }))
    expect(calls).toEqual([])
    window.dispatchEvent(keyEvent({ key: '?' }))
    expect(calls).toEqual(['q'])
    w.unmount()
  })
})

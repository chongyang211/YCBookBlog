// p5-regressions —— 优化清单 8.1 前端三项回归：L1 client abort 监听泄漏、设置页计数不刷新、L1 wasm 子路径部署
import { afterEach, describe, expect, it, vi } from 'vitest'
import { mount } from '@vue/test-utils'
import { nextTick } from 'vue'
import { L1Client } from '../../src/media/engine/l1/client'
import { loadL1Module } from '../../src/media/engine/l1/session'

// ---- P6：请求结束后必须摘掉 abort 监听，复用同一 signal 的后续请求不能被误杀 ----

class FakeWorker {
  static last: FakeWorker | null = null
  onmessage: ((e: { data: unknown }) => void) | null = null
  onerror: ((e: unknown) => void) | null = null
  terminated = false
  inbox: Array<{ id: number }> = []
  constructor(public url: URL) {
    FakeWorker.last = this
  }
  postMessage(msg: { id: number }, _transfer?: unknown): void {
    this.inbox.push(msg)
  }
  /** 测试侧手动完成某个请求 */
  respond(id: number, ok = true): void {
    this.onmessage?.({ data: { id, ok, channels: ok ? [new Float32Array(4)] : undefined, error: ok ? undefined : 'x' } })
  }
  terminate(): void {
    this.terminated = true
  }
}

afterEach(() => {
  vi.unstubAllGlobals()
})

describe('L1Client abort 监听', () => {
  it('请求结束后移除监听：之后 abort 同一 signal 不会终止 worker、不影响新请求', async () => {
    vi.stubGlobal('Worker', FakeWorker)
    const c = new L1Client()
    const controller = new AbortController()
    const channels = [new Float32Array(4)]

    const first = c.run('gain', channels, { gain: 1 }, controller.signal)
    const w = FakeWorker.last!
    w.respond(w.inbox[0].id)
    await first
    expect(w.terminated).toBe(false)

    // 第二个请求在途；此时 abort 旧 signal：旧监听已摘掉，不应把 worker 杀掉
    const second = c.run('gain', channels, { gain: 1 }, controller.signal)
    w.respond(w.inbox[1].id)
    await second

    const third = c.run('gain', channels, { gain: 1 })
    controller.abort()
    expect(w.terminated).toBe(false)
    w.respond(w.inbox[2].id)
    await expect(third).resolves.toBeTruthy()
  })

  it('请求在途时 abort 仍然取消（terminate + CANCELLED）', async () => {
    vi.stubGlobal('Worker', FakeWorker)
    const c = new L1Client()
    const controller = new AbortController()
    const p = c.run('gain', [new Float32Array(4)], { gain: 1 }, controller.signal)
    controller.abort()
    await expect(p).rejects.toMatchObject({ code: 'CANCELLED' })
    expect(FakeWorker.last!.terminated).toBe(true)
  })
})

// ---- P8：L1 wasm 路径经 BASE_URL 解析 ----

describe('loadL1Module 路径', () => {
  it('默认 URL 以 import.meta.env.BASE_URL 开头，而不是写死的 /wasm/', async () => {
    const seen: string[] = []
    vi.stubGlobal('fetch', async (url: string) => {
      seen.push(url)
      return { ok: false, status: 404 } as Response
    })
    await expect(loadL1Module('audio')).rejects.toThrow(/L1 模块加载失败/)
    expect(seen[0].startsWith(`${import.meta.env.BASE_URL}wasm/l1/`)).toBe(true)
  })
})

// ---- P7：设置页数据计数在导入 / 清除后刷新 ----

vi.mock('box-ui', () => ({
  Button: { name: 'Button', props: ['variant', 'disabled'], template: '<button type="button"><slot /></button>' },
  Modal: { name: 'Modal', props: ['open'], template: '<div><slot /></div>' },
  ThemeToggle: { name: 'ThemeToggle', template: '<span />' },
}))
vi.mock('../../src/store', () => ({ store: { manifest: null } }))

describe('SettingsView 数据计数', () => {
  it('清除单项后计数与总数立即刷新', async () => {
    localStorage.clear()
    localStorage.setItem('tb.jsonlab.history', JSON.stringify([{ ts: 1 }, { ts: 2 }]))
    localStorage.setItem('tb.api.history', JSON.stringify([{ ts: 1 }]))
    const { default: SettingsView } = await import('../../src/views/SettingsView.vue')
    const w = mount(SettingsView, { attachTo: document.body })
    try {
      const head = () => w.find('#s-data').text()
      expect(head()).toContain('共 3 条')
      const rows = w.findAll('.key-row')
      const jsonRow = rows.find((r) => r.text().includes('tb.jsonlab.history'))!
      expect(jsonRow.text()).toContain('2 条')
      await jsonRow.find('button').trigger('click')
      await nextTick()
      expect(head()).toContain('共 1 条')
      const after = w.findAll('.key-row').find((r) => r.text().includes('tb.jsonlab.history'))!
      expect(after.text()).toContain('0 条')
    } finally {
      w.unmount()
      localStorage.clear()
    }
  })
})

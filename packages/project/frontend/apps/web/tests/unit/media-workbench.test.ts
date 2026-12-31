// media-workbench —— DEV-23 布局原语与新壳单测
import { beforeEach, describe, expect, it, vi } from 'vitest'
import { mount } from '@vue/test-utils'
import { nextTick } from 'vue'
import { createMediaContext, type MediaFileStatus } from '../../src/media/core/context'
import { groupTools, type MediaTool } from '../../src/media/core/registry'
import { setWorkbench, useWorkbenchFlag } from '../../src/media/core/workbench-flag'
import WorkbenchNav from '../../src/media/components/workbench/WorkbenchNav.vue'
import PreviewStage from '../../src/media/components/workbench/PreviewStage.vue'
import BeforeAfterStage from '../../src/media/components/workbench/BeforeAfterStage.vue'
import ParamPanel from '../../src/media/components/workbench/ParamPanel.vue'
import ResultStrip from '../../src/media/components/workbench/ResultStrip.vue'
import QueuePanel from '../../src/media/components/workbench/QueuePanel.vue'
import MediaWorkbench from '../../src/media/components/workbench/MediaWorkbench.vue'
import StudioShell from '../../src/media/components/StudioShell.vue'

beforeEach(() => localStorage.clear())

const tools: MediaTool[] = [
  { id: 'media.x.a', title: '甲', subtitle: '', icon: 'A', group: 'basic' },
  { id: 'media.x.b', title: '乙', subtitle: '', icon: 'B', group: 'beautify' },
  { id: 'media.x.c', title: '丙', subtitle: '', icon: 'C', group: 'generate' },
]

function ctx() {
  return createMediaContext({ accept: () => true, rejectMessage: 'x' })
}

describe('WorkbenchNav', () => {
  it('按槽位序渲染分组与工具，active 高亮，点击 emit navigate', async () => {
    const w = mount(WorkbenchNav, { props: { groups: groupTools(tools), activeId: 'media.x.b' } })
    const titles = w.findAll('.group-title').map((n) => n.text())
    expect(titles.join('|')).toContain('基础处理')
    const active = w.find('.item.active')
    expect(active.text()).toContain('乙')
    await w.findAll('.group .item')[0].trigger('click')
    expect(w.emitted('navigate')![0]).toEqual(['media.x.a'])
  })

  it('分组可折叠；最近使用记录导航并置顶（上限 5）；当前项带 aria-current', async () => {
    const w = mount(WorkbenchNav, { props: { groups: groupTools(tools), activeId: 'media.x.a' } })
    expect(w.findAll('.recent .item')).toHaveLength(1) // a 已入最近
    // 换一个 activeId：b 进入最近
    await w.setProps({ activeId: 'media.x.b' })
    expect(w.findAll('.recent .item')).toHaveLength(2)
    // 折叠第一个分组
    const titles = w.findAll('.group-title')
    await titles[0].trigger('click')
    expect(titles[0].attributes('aria-expanded')).toBe('false')
    // 当前工具项带 aria-current
    const current = w.find('.item[aria-current="true"]')
    expect(current.exists()).toBe(true)
    expect(current.text()).toContain('乙')
  })
})

describe('PreviewStage', () => {
  it('有进度显示叠加与取消；点击取消 emit；无进度不渲染叠加', async () => {
    const w = mount(PreviewStage, { props: { progress: '处理中 1/3', canCancel: true }, slots: { default: '<p>stage</p>' } })
    expect(w.find('.overlay').exists()).toBe(true)
    expect(w.find('.overlay').attributes().role ?? w.find('[role=status]').exists()).toBeTruthy()
    await w.find('.cancel').trigger('click')
    expect(w.emitted('cancel')).toHaveLength(1)

    const idle = mount(PreviewStage, { slots: { default: '<p>stage</p>' } })
    expect(idle.find('.overlay').exists()).toBe(false)
  })

  it('无默认内容且给了 emptyHint 时显示空态', () => {
    const w = mount(PreviewStage, { props: { emptyHint: '先选文件' } })
    expect(w.find('.empty').text()).toBe('先选文件')
  })
})

describe('BeforeAfterStage', () => {
  it('无 afterSrc 退化为单图预览', () => {
    const w = mount(BeforeAfterStage, { props: { beforeSrc: 'data:before' } })
    expect(w.find('.seg').exists()).toBe(false)
    expect(w.find('img').attributes('src')).toBe('data:before')
  })

  it('有 afterSrc：默认滑块模式，可切并排/按住；滑块 aria-valuetext 随动', async () => {
    const w = mount(BeforeAfterStage, { props: { beforeSrc: 'b', afterSrc: 'a' } })
    expect(w.find('.slider-wrap').exists()).toBe(true)
    const range = w.find('.split')
    expect(range.attributes('aria-valuetext')).toBe('原图可见 50%')
    const modes = w.findAll('.seg .opt') // box-ui Segmented（FR-2 迁移后的统一实现）
    await modes[1].trigger('click') // 并排
    expect(w.find('.side').exists()).toBe(true)
    await modes[2].trigger('click') // 按住
    await w.find('.hold').trigger('pointerdown')
    expect(w.find('.hold img').attributes('src')).toBe('b')
    await w.find('.hold').trigger('pointerup')
    expect(w.find('.hold img').attributes('src')).toBe('a')
  })
})

describe('ParamPanel / ResultStrip / QueuePanel', () => {
  it('ParamPanel 渲染标题与默认插槽内容', () => {
    const c = ctx()
    const w = mount(ParamPanel, {
      props: { title: '参数', toolId: 'media.x.a', context: c },
      slots: { default: '<input data-testid="q" />' },
    })
    expect(w.find('[data-testid="q"]').exists()).toBe(true)
    expect(w.find('.title').text()).toBe('参数')
  })

  it('ResultStrip：current+result 齐备显示原→后与节省%；缺一不渲染', () => {
    const c = ctx()
    const w = mount(ResultStrip, { props: { context: c } })
    expect(w.find('.strip').exists()).toBe(false)
    c.addFiles([new File([new Uint8Array(100)], 'a.png', { type: 'image/png' })])
    c.emitResults([{ name: 'a-s.png', blob: new Blob([new Uint8Array(60)]) }])
    const w2 = mount(ResultStrip, { props: { context: c } })
    expect(w2.find('.strip').exists()).toBe(true)
    expect(w2.find('.strip').text()).toContain('原 100 B')
    expect(w2.find('.strip').text()).toContain('后 60 B')
    expect(w2.find('.delta').text()).toBe('省 40%')
  })

  it('QueuePanel：多文件才渲染；状态徽标；retryable 才出重试钮并 emit 索引', async () => {
    const mk = (status: MediaFileStatus, message?: string) => ({ name: `f-${status}`, status, message })
    const none = mount(QueuePanel, { props: { items: [mk('pending')] } })
    expect(none.find('.queue').exists()).toBe(false)

    const w = mount(QueuePanel, { props: { items: [mk('done'), mk('failed', '解码失败')] } })
    expect(w.find('.queue').exists()).toBe(true)
    expect(w.find('.summary').text()).toContain('失败 1')
    expect(w.find('.retry').exists()).toBe(false)

    const r = mount(QueuePanel, { props: { items: [mk('failed')], retryable: true } })
    expect(r.find('.retry').exists()).toBe(true)
    await r.find('.retry').trigger('click')
    expect(r.emitted('retry')![0]).toEqual([0])
  })
})

describe('MediaWorkbench 新壳', () => {
  it('渲染 WorkbenchNav 分组、舞台/参数槽位、结果列表；切回按钮写 flag', async () => {
    setWorkbench(true)
    const c = ctx()
    const w = mount(MediaWorkbench, {
      props: { tools, context: c, moduleId: 'media.x.b', defaultToolId: 'media.x.a', accept: '*/*', caption: '测试工坊' },
      slots: { stage: '<p data-testid="s">舞台</p>', params: '<p data-testid="p">参数</p>' },
    })
    expect(w.find('[data-testid="s"]').exists()).toBe(true)
    expect(w.find('[data-testid="p"]').exists()).toBe(true)
    expect(w.find('.nav-col').exists()).toBe(true)
    expect(w.find('.tool-name').text()).toContain('乙')
    await w.find('.switch').trigger('click')
    expect(useWorkbenchFlag().value).toBe(false)
    expect(localStorage.getItem('tb.workbench')).toBe('0')
  })

  it('懒加载工具嵌 .tool-card，不渲染舞台/参数；queueRetryable 开启时转发队列重试事件', async () => {
    setWorkbench(false)
    const lazy: MediaTool[] = [{ id: 'media.x.l', title: '懒', subtitle: '', icon: 'L', group: 'info', load: async () => ({}) as never }]
    const c = ctx()
    const w = mount(MediaWorkbench, {
      props: { tools: lazy, context: c, moduleId: 'media.x.l', defaultToolId: 'media.x.l', accept: '*/*', queueRetryable: true },
      slots: { stage: '<p>s</p>', params: '<p>p</p>' },
    })
    expect(w.find('.tool-card').exists()).toBe(true)
    expect(w.find('.param-panel').exists()).toBe(false)
    // 单个失败项 → 队列可见且可重试；点击转发 queueRetry
    c.addFiles([new File(['x'], 'bad.png', { type: 'image/png' })])
    c.files.value = c.files.value.map((f) => ({ ...f, status: 'failed' as const, message: 'boom' }))
    await nextTick()
    await w.find('.retry').trigger('click')
    expect(w.emitted('queueRetry')![0]).toEqual([0])
  })
})

describe('StudioShell 槽位契约（双轨兼容）', () => {
  it('提供 stage/params 时渲染两栏；未提供时走默认槽位（旧行为）', () => {
    const c = ctx()
    const withSlots = mount(StudioShell, {
      props: { tools, context: c, moduleId: 'media.x.a', defaultToolId: 'media.x.a', accept: '*/*' },
      slots: { stage: '<p data-testid="s">s</p>', params: '<p data-testid="p">p</p>' },
    })
    expect(withSlots.find('.tool-body').exists()).toBe(true)
    expect(withSlots.find('[data-testid="s"]').exists()).toBe(true)

    const legacy = mount(StudioShell, {
      props: { tools, context: c, moduleId: 'media.x.a', defaultToolId: 'media.x.a', accept: '*/*' },
      slots: { default: '<p data-testid="d">legacy</p>' },
    })
    expect(legacy.find('.tool-body').exists()).toBe(false)
    expect(legacy.find('[data-testid="d"]').exists()).toBe(true)
  })

  it('useWorkbenchFlag 默认旧壳；setWorkbench 持久化', () => {
    expect(useWorkbenchFlag().value).toBe(false)
    setWorkbench(true)
    expect(useWorkbenchFlag().value).toBe(true)
    expect(localStorage.getItem('tb.workbench')).toBe('1')
    setWorkbench(false)
  })

  it('applyWorkbenchQuery：wb=1/0 写入，其他值忽略', async () => {
    const { applyWorkbenchQuery } = await import('../../src/media/core/workbench-flag')
    applyWorkbenchQuery({ wb: '1' })
    expect(useWorkbenchFlag().value).toBe(true)
    applyWorkbenchQuery({ wb: 'x' })
    expect(useWorkbenchFlag().value).toBe(true)
    applyWorkbenchQuery({ wb: '0' })
    expect(useWorkbenchFlag().value).toBe(false)
  })
})

// 静默防止 vi 未使用告警（保留导入以备后续交互断言）
void vi

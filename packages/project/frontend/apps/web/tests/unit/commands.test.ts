import { describe, expect, it } from 'vitest'
import { buildModuleCommands, buildStaticCommands, filterCommands } from '../../src/commands'
import type { BoxManifest } from 'box-bridge'

const manifest: BoxManifest = {
  abi: 1,
  categories: [{ id: 'devtools', title: '开发工具', icon: '🛠️', subtitle: '', status: 'live' }],
  modules: [
    {
      id: 'devtools.json',
      category: 'devtools',
      title: 'JSON 工具箱',
      params: [],
      result: { type: 'string' },
      tags: ['格式化'],
    },
    {
      id: 'devtools.secret',
      category: 'devtools',
      title: '隐藏工具',
      params: [],
      result: { type: 'string' },
      status: 'hidden',
    },
    {
      id: 'devtools.json.path',
      category: 'devtools',
      title: 'JSONPath 查询',
      params: [],
      result: { type: 'string' },
      ui: { hidden: true },
    },
    {
      // DEV-19：隐藏的工作台工具是可直达目的地，命令面板保留
      id: 'media.image.filter',
      category: 'media',
      title: '图片滤镜',
      params: [],
      result: { type: 'string' },
      ui: { hidden: true, workspace: 'image-studio' },
    },
  ],
}

describe('buildModuleCommands', () => {
  it('过滤 hidden（status 与 ui.hidden）；keywords 含 id/category/tags', () => {
    const items = buildModuleCommands(manifest, { devtools: '开发工具' })
    // 仅 ui.hidden 的被排除；ui.hidden + ui.workspace（工作台工具，DEV-19）保留
    expect(items.map((i) => i.id)).toEqual(['tool:devtools.json', 'tool:media.image.filter'])
    expect(items[1].to).toBe('/t/media.image.filter')
    expect(items[0].id).toBe('tool:devtools.json')
    expect(items[0].keywords).toContain('devtools.json')
    expect(items[0].keywords).toContain('格式化')
    expect(items[0].hint).toBe('开发工具')
  })
  it('空 manifest 返回空', () => {
    expect(buildModuleCommands(null)).toEqual([])
  })
})

describe('buildStaticCommands / filterCommands', () => {
  const all = [...buildModuleCommands(manifest), ...buildStaticCommands()]
  it('空查询返回全部；大小写不敏感；无命中返回空', () => {
    expect(filterCommands(all, '')).toHaveLength(all.length)
    expect(filterCommands(all, 'json')).toHaveLength(1)
    expect(filterCommands(all, 'JSON')).toHaveLength(1)
    expect(filterCommands(all, '不存在')).toEqual([])
  })
})

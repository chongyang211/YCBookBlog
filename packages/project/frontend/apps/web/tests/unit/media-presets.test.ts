// DEV-20 批一：预设 / 资源治理 / 粘贴导入
import { beforeEach, describe, expect, it } from 'vitest'
import { createMediaContext, type MediaParamBridge } from '../../src/media/core/context'
import { extractClipboardImages, pasteFileName } from '../../src/media/core/clipboard'
import {
  MAX_CUSTOM_PRESETS,
  PRESET_KEY,
  applyPreset,
  exportPresets,
  mergeImported,
  normalizePresets,
  parsePresetFile,
  presetsFor,
  readCustomPresets,
  removePreset,
  savePreset as save,
  type MediaPreset,
} from '../../src/media/core/presets'
import { BUILTIN_PRESETS } from '../../src/media/core/preset-builtin'
import {
  clearMediaResults,
  mediaUsage,
  registerMediaContext,
  releaseAllObjectUrls,
  releaseObjectUrl,
  resetMediaResources,
  trackObjectUrl,
} from '../../src/media/core/resources'
import { imageTools } from '../../src/workspaces/image-studio/tools'
import { audioTools } from '../../src/workspaces/audio-studio/tools'
import { videoTools } from '../../src/workspaces/video-studio/tools'

beforeEach(() => {
  localStorage.clear()
  resetMediaResources()
})

describe('media/core/presets 纯函数', () => {
  it('savePreset：同工具同名覆盖，不覆盖别的工具', () => {
    let list = save([], 't1', 'A', { q: 1 })
    list = save(list, 't1', ' A ', { q: 2 })
    list = save(list, 't2', 'A', { q: 3 })
    expect(list.map((p) => [p.toolId, p.params.q])).toEqual([
      ['t1', 2],
      ['t2', 3],
    ])
  })

  it('超过上限时淘汰最早的自定义预设', () => {
    let list: MediaPreset[] = []
    for (let i = 0; i < MAX_CUSTOM_PRESETS + 5; i++) list = save(list, 't', `p${i}`, { i })
    expect(list).toHaveLength(MAX_CUSTOM_PRESETS)
    expect(list[0].name).toBe('p5')
  })

  it('removePreset 只删指定 id', () => {
    const list = save([], 't', 'A', { q: 1 })
    expect(removePreset(list, 'nope')).toHaveLength(1)
    expect(removePreset(list, list[0].id)).toHaveLength(0)
  })

  it('presetsFor：内置在前，自定义在后，只取本工具', () => {
    const custom = save([], 'media.image.compress', '我的', { quality: 10 })
    const ids = presetsFor(BUILTIN_PRESETS, custom, 'media.image.compress').map((p) => p.id)
    expect(ids[0]).toBe('bi-webp-80')
    expect(ids[ids.length - 1]).toBe(custom[0].id)
    expect(presetsFor(BUILTIN_PRESETS, custom, 'media.image.info')).toEqual([])
  })

  it('applyPreset：没有读写器或预设时返回 0，有则透传参数', () => {
    const got: Array<Record<string, unknown>> = []
    const bridge: Pick<MediaParamBridge, 'apply'> = { apply: (p) => got.push(p) }
    expect(applyPreset(null, BUILTIN_PRESETS[0])).toBe(0)
    expect(applyPreset(bridge as MediaParamBridge, null)).toBe(0)
    expect(applyPreset(bridge as MediaParamBridge, BUILTIN_PRESETS[0])).toBe(2)
    expect(got[0]).toEqual({ quality: 80, format: 'image/webp' })
  })

  it('损坏数据降级为空；结构不对的条目丢弃', () => {
    localStorage.setItem(PRESET_KEY, '{not json')
    expect(readCustomPresets()).toEqual([])
    localStorage.setItem(PRESET_KEY, JSON.stringify([{ id: 'a', toolId: 't', name: 'ok', params: {} }, { id: 1 }, null]))
    expect(normalizePresets(JSON.parse(localStorage.getItem(PRESET_KEY)!))).toHaveLength(1)
    expect(normalizePresets('x')).toEqual([])
  })

  it('导入导出：往返一致；非法文件报中文错误且不落盘', () => {
    const custom = save([], 't', 'A', { q: 1 })
    const text = exportPresets(custom)
    expect(parsePresetFile(text)).toEqual(custom)
    expect(() => parsePresetFile('nope')).toThrow('不是合法的 JSON 文件')
    expect(() => parsePresetFile(JSON.stringify({ version: 1, presets: [] }))).toThrow('不是百宝箱媒体预设文件')
    expect(() => parsePresetFile(JSON.stringify({ version: 1, kind: 'baoboxiang.media.presets', presets: [] }))).toThrow('没有可用的预设')
    expect(localStorage.getItem(PRESET_KEY)).toBeNull()
  })

  it('mergeImported：同工具同名覆盖，其余追加', () => {
    const current = save([], 't', 'A', { q: 1 })
    const merged = mergeImported(current, [
      { id: 'x', toolId: 't', name: 'A', params: { q: 9 } },
      { id: 'y', toolId: 't', name: 'B', params: { q: 2 } },
    ])
    expect(merged.map((p) => [p.name, p.params.q])).toEqual([
      ['A', 9],
      ['B', 2],
    ])
  })
})

describe('内置预设表', () => {
  it('每条预设的工具 id 都存在于对应工坊注册表', () => {
    const known = new Set([...imageTools, ...audioTools, ...videoTools].map((t) => t.id))
    for (const p of BUILTIN_PRESETS) expect(known.has(p.toolId), p.toolId).toBe(true)
    expect(new Set(BUILTIN_PRESETS.map((p) => p.id)).size).toBe(BUILTIN_PRESETS.length)
  })

  it('首批 6 个预设覆盖图片压缩 / 音频转换 / 视频压缩 / 视频分辨率', () => {
    const tools = new Set(BUILTIN_PRESETS.map((p) => p.toolId))
    expect([...tools].sort()).toEqual(['media.audio.convert', 'media.image.compress', 'media.video.compress', 'media.video.resize'])
    expect(BUILTIN_PRESETS).toHaveLength(6)
  })
})

describe('media/core/resources 结果占用与清空', () => {
  const accept = (f: File): boolean => f.type.startsWith('image/')
  const blob = (n: number): Blob => new Blob([new Uint8Array(n)])

  it('占用 = 已登记上下文的结果 Blob 体积之和；取消登记后不计', () => {
    const a = createMediaContext({ accept, rejectMessage: '' })
    const b = createMediaContext({ accept, rejectMessage: '' })
    const off = registerMediaContext(a)
    registerMediaContext(b)
    a.emitResults([{ name: 'a', blob: blob(100) }])
    b.emitResults([{ name: 'b', blob: blob(30) }, { name: 'c', blob: blob(20) }])
    expect(mediaUsage()).toEqual({ contexts: 2, results: 3, bytes: 150 })
    off()
    expect(mediaUsage()).toEqual({ contexts: 1, results: 2, bytes: 50 })
  })

  it('一键清空后各上下文结果区为空；没有结果时返回 0', () => {
    const a = createMediaContext({ accept, rejectMessage: '' })
    registerMediaContext(a)
    a.emitResults([{ name: 'a', blob: blob(10) }])
    expect(clearMediaResults()).toBe(1)
    expect(a.results.value).toEqual([])
    expect(mediaUsage().bytes).toBe(0)
    expect(clearMediaResults()).toBe(0)
  })

  it('ObjectURL：登记后释放幂等，未登记的 url 不动', () => {
    // jsdom 没有 URL.revokeObjectURL，测试内补一个记录器
    const revoked: string[] = []
    const original = URL.revokeObjectURL
    URL.revokeObjectURL = (u: string) => {
      revoked.push(u)
    }
    try {
      expect(trackObjectUrl('u1')).toBe('u1')
      releaseObjectUrl('u1')
      releaseObjectUrl('u1')
      releaseObjectUrl('unknown')
      expect(revoked).toEqual(['u1'])
      trackObjectUrl('u2')
      releaseAllObjectUrls()
      releaseAllObjectUrls()
      expect(revoked).toEqual(['u1', 'u2'])
    } finally {
      URL.revokeObjectURL = original
    }
  })
})

describe('media/core/clipboard 粘贴导入', () => {
  it('只取 image/* 项；无文件名的截图按时间命名', () => {
    const date = new Date(2026, 11, 18, 9, 5, 3)
    expect(pasteFileName('image/png', date)).toBe('paste-090503.png')
    expect(pasteFileName('image/unknown', date)).toBe('paste-090503.png')
    const items = [
      { type: 'text/plain', getAsFile: () => new File(['t'], 't.txt', { type: 'text/plain' }) },
      { type: 'image/png', getAsFile: () => new File(['p'], '', { type: 'image/png' }) },
      { type: 'image/jpeg', getAsFile: () => new File(['j'], 'shot.jpg', { type: 'image/jpeg' }) },
      { type: 'image/gif', getAsFile: () => null },
    ]
    const files = extractClipboardImages(items, date)
    expect(files.map((f) => f.name)).toEqual(['paste-090503.png', 'shot.jpg'])
    expect(files[0].type).toBe('image/png')
  })

  it('剪贴板没有图片时返回空数组', () => {
    expect(extractClipboardImages([{ type: 'text/html', getAsFile: () => null }])).toEqual([])
  })
})

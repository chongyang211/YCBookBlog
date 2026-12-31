// DEV-19 媒体共享层：工具注册表 / 统一文件上下文 / 历史工厂 / manifest 收敛
import { beforeEach, describe, expect, it } from 'vitest'
import { duplicateToolIds, groupTools, MEDIA_SLOT_LABELS, MEDIA_SLOT_ORDER, resolveTool } from '../../src/media/core/registry'
import { baseName, derivedName } from '../../src/media/core/download'
import { fmtBytes } from '../../src/media/core/format'
import { createHistoryStore, type HistoryItem } from '../../src/media/core/history'
import { createMediaContext } from '../../src/media/core/context'
import { audioTools, AUDIO_DEFAULT_TOOL, AUDIO_SLOT_LABELS, AUDIO_STUDIO_ID } from '../../src/workspaces/audio-studio/tools'
import { imageTools, IMAGE_DEFAULT_TOOL, IMAGE_SLOT_LABELS, IMAGE_STUDIO_ID } from '../../src/workspaces/image-studio/tools'
import { videoTools, VIDEO_DEFAULT_TOOL, VIDEO_SLOT_LABELS, VIDEO_STUDIO_ID } from '../../src/workspaces/video-studio/tools'
import { readHistory as readAudio, pushHistory as pushAudio, clearHistory as clearAudio } from '../../src/workspaces/audio-studio/store'
import { readHistory as readVideo, pushHistory as pushVideo, clearHistory as clearVideo } from '../../src/workspaces/video-studio/store'

const png = () => new File(['abc'], 'a.png', { type: 'image/png' })
const mp3 = () => new File(['abc'], 'a.mp3', { type: 'audio/mpeg' })

beforeEach(() => localStorage.clear())

describe('media/core/registry', () => {
  it('三族注册表 id 唯一，且每族恰有一个默认工具', () => {
    for (const [tools, def] of [
      [imageTools, IMAGE_DEFAULT_TOOL],
      [audioTools, AUDIO_DEFAULT_TOOL],
      [videoTools, VIDEO_DEFAULT_TOOL],
    ] as const) {
      expect(duplicateToolIds(tools)).toEqual([])
      expect(tools.some((t) => t.id === def)).toBe(true)
      // 工具 id 与工坊入口卡 id 不冲突
      expect(tools.some((t) => t.id.endsWith('.studio'))).toBe(false)
    }
  })

  it('groupTools 按槽位固定顺序聚合，空槽位不出现，同槽内保持输入顺序', () => {
    const groups = groupTools([
      { id: 'a', title: 'A', subtitle: '', icon: '', group: 'generate' },
      { id: 'b', title: 'B', subtitle: '', icon: '', group: 'basic' },
      { id: 'c', title: 'C', subtitle: '', icon: '', group: 'generate' },
      { id: 'd', title: 'D', subtitle: '', icon: '', group: 'basic' },
      { id: 'e', title: 'E', subtitle: '', icon: '', group: 'beautify' },
    ])
    expect(groups.map((g) => [g.slot, g.label, g.tools.map((t) => t.id)])).toEqual([
      ['basic', MEDIA_SLOT_LABELS.basic, ['b', 'd']],
      ['beautify', MEDIA_SLOT_LABELS.beautify, ['e']],
      ['generate', MEDIA_SLOT_LABELS.generate, ['a', 'c']],
    ])
    expect(groups.some((g) => g.slot === 'info')).toBe(false)
  })

  it('groupTools 槽位展示名可被族内覆盖（未覆盖回落默认名）', () => {
    const groups = groupTools(
      [
        { id: 'x', title: 'X', subtitle: '', icon: '', group: 'info' },
        { id: 'y', title: 'Y', subtitle: '', icon: '', group: 'beautify' },
      ],
      { beautify: '画面与美化' },
    )
    expect(groups.map((g) => g.label)).toEqual(['画面与美化', '信息与数据'])
  })

  it('DEV-21：三族每个工具的 group 都属于四槽位，槽位顺序与展示名固定', () => {
    for (const tools of [imageTools, audioTools, videoTools]) {
      for (const t of tools) expect(MEDIA_SLOT_ORDER).toContain(t.group)
    }
    expect(groupTools(imageTools, IMAGE_SLOT_LABELS).map((g) => g.label)).toEqual([
      '基础处理', '画质与美化', '信息与数据', '生成与拆分',
    ])
    expect(groupTools(audioTools, AUDIO_SLOT_LABELS).map((g) => g.label)).toEqual([
      '基础处理', '音质与效果', '信息与数据', '生成与拆分',
    ])
    expect(groupTools(videoTools, VIDEO_SLOT_LABELS).map((g) => [g.slot, g.label])).toEqual([
      ['basic', '基础处理'],
      ['beautify', '画面与美化'],
      ['info', '信息与数据'],
      ['generate', '生成与拆分'],
    ])
  })

  it('DEV-21：槽位归属与去歧义标题', () => {
    const slotOf = (tools: typeof imageTools, id: string) => tools.find((t) => t.id === id)?.group
    expect(slotOf(imageTools, 'media.image.compress')).toBe('basic')
    expect(slotOf(imageTools, 'media.image.resize')).toBe('basic')
    expect(slotOf(imageTools, 'media.image.filter')).toBe('beautify')
    expect(slotOf(imageTools, 'media.image.watermark')).toBe('beautify')
    expect(slotOf(imageTools, 'media.image.exif')).toBe('info')
    expect(slotOf(imageTools, 'media.image.info')).toBe('info')
    expect(slotOf(imageTools, 'media.image.palette')).toBe('info')
    expect(slotOf(imageTools, 'media.image.similar')).toBe('info')
    expect(slotOf(imageTools, 'media.image.diff')).toBe('info')
    expect(slotOf(imageTools, 'media.image.favicon')).toBe('generate')
    expect(slotOf(imageTools, 'media.image.collage')).toBe('generate')
    expect(slotOf(imageTools, 'media.image.split')).toBe('generate')
    expect(slotOf(imageTools, 'media.image.grid-collage')).toBe('generate')
    expect(slotOf(imageTools, 'media.image.animate')).toBe('generate')

    expect(slotOf(audioTools, 'media.audio.convert')).toBe('basic')
    expect(slotOf(audioTools, 'media.audio.trim')).toBe('basic')
    expect(slotOf(audioTools, 'media.audio.merge')).toBe('basic')
    expect(slotOf(audioTools, 'media.audio.volume')).toBe('beautify')
    expect(slotOf(audioTools, 'media.audio.mix')).toBe('beautify')
    expect(slotOf(audioTools, 'media.audio.tag')).toBe('info')
    expect(slotOf(audioTools, 'media.audio.silence')).toBe('generate')
    expect(slotOf(audioTools, 'media.audio.ringtone')).toBe('generate')

    expect(slotOf(videoTools, 'media.video.convert')).toBe('basic')
    expect(slotOf(videoTools, 'media.video.trim')).toBe('basic')
    expect(slotOf(videoTools, 'media.video.speed')).toBe('basic')
    expect(slotOf(videoTools, 'media.video.crop')).toBe('beautify')
    expect(slotOf(videoTools, 'media.video.resize')).toBe('beautify')
    expect(slotOf(videoTools, 'media.video.watermark')).toBe('beautify')
    expect(slotOf(videoTools, 'media.video.gif')).toBe('generate')
    expect(slotOf(videoTools, 'media.video.frame')).toBe('generate')

    const titleOf = (tools: typeof imageTools, id: string) => tools.find((t) => t.id === id)?.title
    expect(titleOf(imageTools, 'media.image.resize')).toBe('缩放裁剪')
    expect(titleOf(audioTools, 'media.audio.merge')).toBe('合并')
    expect(titleOf(videoTools, 'media.video.trim')).toBe('时长裁剪')
    expect(titleOf(videoTools, 'media.video.crop')).toBe('画面裁剪')
  })

  it('resolveTool：入口卡 id / 未知 id 回落默认工具', () => {
    expect(resolveTool(imageTools, 'media.image.filter', IMAGE_DEFAULT_TOOL).id).toBe('media.image.filter')
    expect(resolveTool(imageTools, IMAGE_STUDIO_ID, IMAGE_DEFAULT_TOOL).id).toBe(IMAGE_DEFAULT_TOOL)
    expect(resolveTool(videoTools, 'media.not-exist', VIDEO_DEFAULT_TOOL).id).toBe(VIDEO_DEFAULT_TOOL)
    expect(resolveTool(audioTools, undefined, AUDIO_DEFAULT_TOOL).id).toBe(AUDIO_DEFAULT_TOOL)
  })

  it('视频：原「画面」拆为 crop / resize，原「更多」拆为 thumbnails / split，mute 有注册条目', () => {
    const ids = videoTools.map((t) => t.id)
    for (const id of ['media.video.crop', 'media.video.resize', 'media.video.thumbnails', 'media.video.split', 'media.video.mute']) {
      expect(ids).toContain(id)
    }
    expect(ids).toHaveLength(14)
  })
})

describe('media/core/context', () => {
  function imageCtx() {
    return createMediaContext({ accept: (f) => f.type.startsWith('image/'), rejectMessage: '请选择图片' })
  }

  it('addFiles 按 filter 过滤并返回接收数；current 取首个文件', () => {
    const ctx = imageCtx()
    expect(ctx.addFiles([png(), mp3()])).toBe(1)
    expect(ctx.files.value).toHaveLength(1)
    expect(ctx.current.value?.name).toBe('a.png')
    expect(ctx.addFiles([mp3()])).toBe(0)
    expect(ctx.current.value?.name).toBe('a.png')
  })

  it('removeFile 移除当前文件后 current 顺延；clearFiles 清空', () => {
    const ctx = imageCtx()
    ctx.addFiles([png(), new File(['x'], 'b.png', { type: 'image/png' })])
    ctx.removeFile(0)
    expect(ctx.current.value?.name).toBe('b.png')
    ctx.clearFiles()
    expect(ctx.files.value).toHaveLength(0)
    expect(ctx.current.value).toBeNull()
  })

  it('emitResults：默认前插追加（上限 50），replace 先清空', () => {
    const ctx = imageCtx()
    const item = { name: 'a.png', blob: new Blob(['x']) }
    ctx.emitResults([item])
    ctx.emitResults([{ ...item, name: 'b.png' }])
    expect(ctx.results.value.map((r) => r.name)).toEqual(['b.png', 'a.png'])
    ctx.emitResults([item], true)
    expect(ctx.results.value.map((r) => r.name)).toEqual(['a.png'])
    for (let i = 0; i < 60; i++) ctx.emitResults([{ ...item, name: `n${i}` }])
    expect(ctx.results.value).toHaveLength(50)
  })

  it('useAsInput：结果转成 File 进入文件槽并成为当前文件；类型不符则拒绝', () => {
    const ctx = imageCtx()
    ctx.addFiles([png()])
    const ok = ctx.useAsInput({ name: 'a-filter.png', blob: new Blob(['yy'], { type: 'image/png' }) })
    expect(ok).toBe(true)
    expect(ctx.current.value?.name).toBe('a-filter.png')
    expect(ctx.files.value).toHaveLength(2)
    expect(ctx.accept(ctx.current.value!)).toBe(true)
    expect(ctx.useAsInput({ name: 'x.mp3', blob: new Blob(['y'], { type: 'audio/mpeg' }) })).toBe(false)
    expect(ctx.current.value?.name).toBe('a-filter.png')
  })
})

describe('media/core/history', () => {
  it('createHistoryStore：上限 20、ts 单调、损坏数据降级为空', () => {
    const store = createHistoryStore<HistoryItem & { op: string }>('tb.test.history')
    for (let i = 0; i < 25; i++) store.push({ name: `f${i}`, op: 'x', inputBytes: 1, outputBytes: 1 })
    const list = store.read()
    expect(list).toHaveLength(20)
    expect(list[0].name).toBe('f24')
    for (let i = 1; i < list.length; i++) expect(list[i - 1].ts).toBeGreaterThan(list[i].ts)
    localStorage.setItem('tb.test.history', '{bad json')
    expect(store.read()).toEqual([])
    store.push({ name: 'z', op: 'x', inputBytes: 1, outputBytes: 1 })
    expect(store.read()).toHaveLength(1)
    store.clear()
    expect(store.read()).toEqual([])
  })

  it('音频/视频历史 store 保持 KEY 与条目结构（兼容既有数据）', () => {
    pushAudio('a.mp3', 'convert', 10, 5, 'mp3')
    pushVideo('a.mp4', 'trim', 10, 5, 'remux')
    const a = readAudio()
    const v = readVideo()
    expect(a[0]).toMatchObject({ name: 'a.mp3', op: 'convert', inputBytes: 10, outputBytes: 5, format: 'mp3' })
    expect(v[0]).toMatchObject({ name: 'a.mp4', op: 'trim', inputBytes: 10, outputBytes: 5, mode: 'remux' })
    expect(JSON.parse(localStorage.getItem('tb.audiostudio.history')!)).toHaveLength(1)
    expect(JSON.parse(localStorage.getItem('tb.videostudio.history')!)).toHaveLength(1)
    clearAudio()
    clearVideo()
    expect(readAudio()).toEqual([])
    expect(readVideo()).toEqual([])
  })
})

describe('media/core/download & format', () => {
  it('baseName / derivedName / fmtBytes', () => {
    expect(baseName('a.b.png')).toBe('a.b')
    expect(baseName('noext')).toBe('noext')
    expect(derivedName('photo.png', 'watermark', '.PNG')).toBe('photo-watermark.PNG')
    expect(fmtBytes(512)).toBe('512 B')
    expect(fmtBytes(2048)).toBe('2.0 KB')
    expect(fmtBytes(3 * 1024 * 1024)).toBe('3.0 MB')
    expect(fmtBytes(2 * 1024 ** 3)).toBe('2.00 GB')
  })
})

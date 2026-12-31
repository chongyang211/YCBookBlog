// image-studio 引擎单测（DEV-13 批次一）：命名/编码转换/inspect 适配/批量隔离与取消/能力探针/manifest 注册
import { describe, expect, it, vi } from 'vitest'
import { outputName, type ImageResultItem } from '../../src/workspaces/image-studio/engine/types'
import { fileToBase64, inspectImage, runImageBatch } from '../../src/workspaces/image-studio/engine/image'
import { probeImageCaps } from '../../src/workspaces/image-studio/engine/capabilities'
import { mediaModules, audioModules } from '../../src/host/registry'
import { registerHostModules, type BoxManifest } from 'box-bridge'

describe('image-studio engine', () => {
  it('outputName 生成 {base}-{op}.{ext}', () => {
    expect(outputName('photo.png', 'compress', 'image/jpeg')).toBe('photo-compress.jpg')
    expect(outputName('a.b.webp', 'convert', 'image/webp')).toBe('a.b-convert.webp')
    expect(outputName('无扩展名', 'clearExif', 'image/png')).toBe('无扩展名-clearExif.png')
  })

  it('fileToBase64 输出纯 base64（去 dataURL 前缀）', async () => {
    const b64 = await fileToBase64(new Blob(['hello']))
    expect(b64).toBe('aGVsbG8=')
  })

  it('inspectImage 截头部并送 media.image.inspect', async () => {
    const calls: Array<{ id: string; req: Record<string, unknown> }> = []
    const meta = await inspectImage(async (id, req) => {
      calls.push({ id, req })
      return { ok: true, format: 'png', width: 3, height: 2 }
    }, new Blob(['hello']))
    expect(calls[0].id).toBe('media.image.inspect')
    // hello → aGVsbG8=
    expect((calls[0].req as { b64: string }).b64).toBe('aGVsbG8=')
    expect(meta.width).toBe(3)
  })

  it('runImageBatch 单项失败不阻塞其余项（jsdom 无 Canvas → 全部失败隔离）', async () => {
    const errors: string[] = []
    const done: string[] = []
    const f1 = new File(['a'], 'a.png', { type: 'image/png' })
    const f2 = new File(['b'], 'b.png', { type: 'image/png' })
    await runImageBatch('compress', [f1, f2], { compress: { quality: 80, format: 'auto' } }, {
      onItemDone: (_i, item) => done.push(item.name),
      onItemError: (_i, name) => errors.push(name),
    })
    expect(errors).toEqual(['a.png', 'b.png'])
    expect(done).toEqual([])
  })

  it('runImageBatch 取消后不再处理后续项', async () => {
    const started: string[] = []
    const controller = new AbortController()
    const f1 = new File(['a'], 'a.png', { type: 'image/png' })
    const f2 = new File(['b'], 'b.png', { type: 'image/png' })
    await runImageBatch('compress', [f1, f2], { compress: { quality: 80, format: 'auto' } }, {
      signal: controller.signal,
      onItemStart: (i) => {
        started.push(String(i))
        controller.abort() // 第一项开始即取消
      },
    })
    expect(started).toEqual(['0'])
  })

  it('probeImageCaps 在 jsdom（无 Canvas 上下文）下优雅降级', async () => {
    const caps = await probeImageCaps()
    expect(caps.createImageBitmap).toBe(false)
    expect(caps.available).toBe(false)
    expect(caps.encode).toEqual([])
  })

  it('媒体宿主模块注册进 manifest：入口卡可见、工具隐藏，路由与能力齐（DEV-13/14/17/19/20：图片入口+17 工具、音频入口+11 工具）', () => {
    const manifest = { categories: [], modules: [] } as unknown as BoxManifest
    const merged = registerHostModules(manifest, [...mediaModules, ...audioModules])
    const media = merged.modules.filter((m) => m.category === 'media')
    expect(media.length).toBe(31)
    // 工具条目全部 ui.hidden（分类页不铺卡片，命令面板可搜、/t/<id> 直达）
    for (const m of media.filter((x) => x.id.startsWith('media.image.') && x.id !== 'media.image.studio')) {
      expect(m.impl).toBe('host')
      expect(m.ui?.workspace).toBe('image-studio')
      expect(m.ui?.hidden).toBe(true)
      expect(m.capabilities).toContain('media.canvas')
    }
    const studio = media.find((x) => x.id === 'media.image.studio')
    expect(studio?.ui).toEqual({ workspace: 'image-studio', group: '工坊' })
    expect(studio?.title).toBe('图片工坊')
    // 顺序 = 图片工具注册表顺序（tools.ts 为单一事实来源）
    expect(media.filter((x) => x.id.startsWith('media.image.')).map((m) => m.id)).toEqual([
      'media.image.studio',
      'media.image.compress',
      'media.image.convert',
      'media.image.resize',
      'media.image.exif',
      'media.image.filter',
      'media.image.watermark',
      'media.image.info',
      'media.image.palette',
      'media.image.base64',
      'media.image.favicon',
      'media.image.collage',
      'media.image.split',
      'media.image.grid-collage',
      'media.image.svg',
      'media.image.frames',
      'media.image.animate',
      'media.image.similar',
      'media.image.diff',
    ])
    for (const m of media.filter((x) => x.id.startsWith('media.audio.') && x.id !== 'media.audio.studio')) {
      expect(m.impl).toBe('host')
      expect(m.ui?.workspace).toBe('audio-studio')
      expect(m.ui?.hidden).toBe(true)
      expect(m.capabilities).toContain('media.audio')
    }
    expect(media.filter((x) => x.id.startsWith('media.audio.')).map((m) => m.id)).toEqual([
      'media.audio.studio',
      'media.audio.convert',
      'media.audio.extract',
      'media.audio.trim',
      'media.audio.merge',
      'media.audio.volume',
      'media.audio.speed',
      'media.audio.mix',
      'media.audio.silence',
      'media.audio.tag',
      'media.audio.info',
      'media.audio.ringtone',
    ])
  })
})

describe('image-studio 自由裁剪（B2-T2）', () => {
  it('normCropRect 归一化矩形映射到源像素', async () => {
    const { normCropRect } = await import('../../src/workspaces/image-studio/engine/image')
    expect(normCropRect(1000, 500, { x: 0.1, y: 0.2, w: 0.5, h: 0.4 })).toEqual({
      sx: 100,
      sy: 100,
      sw: 500,
      sh: 200,
    })
    // 越界钳制：w 超出右边界截断，至少 1px
    expect(normCropRect(1000, 500, { x: 0.8, y: 0.9, w: 0.5, h: 0.5 })).toEqual({
      sx: 800,
      sy: 450,
      sw: 200,
      sh: 50,
    })
    // 全零矩形回退整图
    expect(normCropRect(1000, 500, { x: 0, y: 0, w: 0, h: 0 })).toEqual({ sx: 0, sy: 0, sw: 1000, sh: 500 })
  })

  it('defaultAdjust 含 cropRect=null，cropRatio 类型含 custom', async () => {
    const { defaultAdjust } = await import('../../src/workspaces/image-studio/engine/image')
    expect(defaultAdjust().cropRect).toBeNull()
    expect(defaultAdjust().cropRatio).toBe('')
  })
})

describe('image-studio export-zip（B2-T1）', () => {
  it('zipFiles 打包多个结果项，unzip 解出文件名与内容一致', async () => {
    const { zipFiles, unzipToMap } = await import('../../src/workspaces/image-studio/export-zip')
    const item = (name: string, text: string): ImageResultItem => ({
      name,
      outName: name,
      blob: new Blob([text]),
      mime: 'image/png',
      inputBytes: text.length,
      outputBytes: text.length,
      elapsedMs: 1,
    })
    const data = await zipFiles([item('a.png', 'aaa'), item('b.jpg', 'bbb')])
    const map = await unzipToMap(data)
    expect(Object.keys(map).sort()).toEqual(['a.png', 'b.jpg'])
    expect(new TextDecoder().decode(map['a.png'])).toBe('aaa')
    expect(new TextDecoder().decode(map['b.jpg'])).toBe('bbb')
  })

  it('同名 outName 自动去重为 -2 序号', async () => {
    const { zipFiles, unzipToMap } = await import('../../src/workspaces/image-studio/export-zip')
    const item = (outName: string, text: string): ImageResultItem => ({
      name: outName,
      outName,
      blob: new Blob([text]),
      mime: 'image/png',
      inputBytes: text.length,
      outputBytes: text.length,
      elapsedMs: 1,
    })
    const data = await zipFiles([item('a.png', 'first'), item('a.png', 'second')])
    const map = await unzipToMap(data)
    expect(Object.keys(map).sort()).toEqual(['a-2.png', 'a.png'])
    expect(new TextDecoder().decode(map['a.png'])).toBe('first')
    expect(new TextDecoder().decode(map['a-2.png'])).toBe('second')
  })
})

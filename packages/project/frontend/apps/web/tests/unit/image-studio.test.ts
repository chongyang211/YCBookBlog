// image-studio 引擎单测（DEV-13 批次一）：命名/编码转换/inspect 适配/批量隔离与取消/能力探针/manifest 注册
import { describe, expect, it, vi } from 'vitest'
import { outputName } from '../../src/workspaces/image-studio/engine/types'
import { fileToBase64, inspectImage, runImageBatch } from '../../src/workspaces/image-studio/engine/image'
import { probeImageCaps } from '../../src/workspaces/image-studio/engine/capabilities'
import { mediaModules } from '../../src/host/registry'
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

  it('六个媒体宿主模块注册进 manifest：impl=host、路由 image-studio、media 分类', () => {
    const manifest = { categories: [], modules: [] } as unknown as BoxManifest
    const merged = registerHostModules(manifest, mediaModules)
    const media = merged.modules.filter((m) => m.category === 'media')
    expect(media.length).toBe(6)
    for (const m of media) {
      expect(m.impl).toBe('host')
      expect(m.ui?.workspace).toBe('image-studio')
      expect(m.capabilities).toContain('media.canvas')
    }
    expect(media.map((m) => m.id)).toEqual([
      'media.image.compress',
      'media.image.convert',
      'media.image.resize',
      'media.image.exif',
      'media.image.info',
      'media.image.base64',
    ])
  })
})

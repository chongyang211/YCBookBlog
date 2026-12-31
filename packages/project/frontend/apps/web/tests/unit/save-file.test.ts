// save-file 单测（v2.6.0 plan-0-project-desktop-host-bridge）
// 覆盖：Web 锚点路径 / 桌面宿主调用（成功·取消·失败·payload 形态）/ saveBytes 封装 / invoke 拒绝
import { afterEach, beforeEach, describe, expect, it, vi } from 'vitest'
import { saveBlob, saveBytes, type DesktopInvoker } from 'box-bridge'

describe('saveBlob', () => {
  let createObjectURL: ReturnType<typeof vi.fn>
  let revokeObjectURL: ReturnType<typeof vi.fn>

  beforeEach(() => {
    createObjectURL = vi.fn(() => 'blob:mock')
    revokeObjectURL = vi.fn()
    vi.stubGlobal('URL', { ...URL, createObjectURL, revokeObjectURL })
  })

  afterEach(() => {
    vi.unstubAllGlobals()
    vi.restoreAllMocks()
  })

  function stubClick(): ReturnType<typeof vi.fn> {
    const click = vi.fn()
    vi.spyOn(HTMLAnchorElement.prototype, 'click').mockImplementation(click as () => void)
    return click
  }

  it('web 平台走锚点下载，不调宿主', async () => {
    const click = stubClick()
    const invoke = vi.fn()
    const res = await saveBlob('web', 'a.txt', 'text/plain', new Blob(['hi']), invoke as DesktopInvoker)
    expect(res.ok).toBe(true)
    expect(click).toHaveBeenCalledTimes(1)
    expect(invoke).not.toHaveBeenCalled()
  })

  it('desktop 平台调 box_host_call，payload 为 base64', async () => {
    const invoke = vi.fn(async (_cmd: string, args: Record<string, unknown>) => {
      const req = args.request as { action: string; payload: { suggestedName: string; mime: string; data: string } }
      expect(req.action).toBe('file.save')
      expect(req.payload.suggestedName).toBe('a.txt')
      expect(req.payload.mime).toBe('text/plain')
      // "hi" → base64 "aGk="
      expect(req.payload.data).toBe('aGk=')
      return { ok: true, data: { path: '/tmp/a.txt' } }
    })
    const res = await saveBlob('desktop', 'a.txt', 'text/plain', new Blob(['hi']), invoke as DesktopInvoker)
    expect(res).toEqual({ ok: true, path: '/tmp/a.txt' })
    expect(invoke).toHaveBeenCalledWith('box_host_call', expect.anything())
  })

  it('desktop 用户取消返回 cancelled', async () => {
    const invoke = vi.fn(async () => ({ ok: false, data: { cancelled: true }, error: 'cancelled' }))
    const res = await saveBlob('desktop', 'a.txt', '', new Blob(['hi']), invoke as DesktopInvoker)
    expect(res).toMatchObject({ ok: false, cancelled: true })
  })

  it('desktop 写盘失败返回 error', async () => {
    const invoke = vi.fn(async () => ({ ok: false, error: 'write failed: EACCES' }))
    const res = await saveBlob('desktop', 'a.txt', '', new Blob(['hi']), invoke as DesktopInvoker)
    expect(res).toEqual({ ok: false, error: 'write failed: EACCES' })
  })

  it('invoke 抛异常时向上传递（调用方 catch）', async () => {
    const invoke = vi.fn(async () => {
      throw new Error('bridge down')
    })
    await expect(saveBlob('desktop', 'a.txt', '', new Blob(['hi']), invoke as DesktopInvoker)).rejects.toThrow(
      'bridge down',
    )
  })

  it('desktop 且空 mime 时 payload 省略 mime 字段', async () => {
    const invoke = vi.fn(async (_cmd: string, args: Record<string, unknown>) => {
      const payload = (args.request as { payload: Record<string, unknown> }).payload
      expect('mime' in payload).toBe(false)
      return { ok: true, data: {} }
    })
    await saveBlob('desktop', 'a.bin', '', new Blob([new Uint8Array([1])]), invoke as DesktopInvoker)
    expect(invoke).toHaveBeenCalledTimes(1)
  })
})

describe('saveBytes', () => {
  it('desktop 下把字节封装为 Blob 再走宿主', async () => {
    const invoke = vi.fn(async (_cmd: string, args: Record<string, unknown>) => {
      const payload = (args.request as { payload: { data: string } }).payload
      // zip 字节流走 base64，与 Blob 路径一致
      expect(typeof payload.data).toBe('string')
      return { ok: true, data: { path: '/tmp/r.zip' } }
    })
    const res = await saveBytes('desktop', 'r.zip', 'application/zip', new Uint8Array([1, 2, 3]), invoke as DesktopInvoker)
    expect(res.ok).toBe(true)
    expect(res.path).toBe('/tmp/r.zip')
  })

  it('web 下走锚点', async () => {
    vi.stubGlobal('URL', {
      ...URL,
      createObjectURL: vi.fn(() => 'blob:mock'),
      revokeObjectURL: vi.fn(),
    })
    const click = vi.fn()
    vi.spyOn(HTMLAnchorElement.prototype, 'click').mockImplementation(click as () => void)
    const res = await saveBytes('web', 'r.zip', 'application/zip', new Uint8Array([1]))
    expect(res.ok).toBe(true)
    expect(click).toHaveBeenCalledTimes(1)
  })
})

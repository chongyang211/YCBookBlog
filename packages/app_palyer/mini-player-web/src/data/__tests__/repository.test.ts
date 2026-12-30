import { describe, it, expect, beforeEach } from 'vitest'
import 'fake-indexeddb/auto'
import { repository } from '@/data/repository'
import { db, DEFAULT_SETTINGS } from '@/data/db'
import type { MediaItem } from '@/types'

const media = (id: string, type: MediaItem['type'] = 'audio'): MediaItem => ({
  id, type, title: id, artist: 'a', album: 'b', durationMs: 1000, filename: `${id}.mp3`, size: 1,
  mime: 'audio/mpeg', addedAt: 1, source: 'directory', file: new File(['x'], `${id}.mp3`),
})

beforeEach(async () => {
  await db.delete()
  await db.open()
})

describe('settings', () => {
  it('首次读取返回默认设置，保存后按字段合并', async () => {
    const s = await repository.loadSettings()
    expect(s).toEqual(DEFAULT_SETTINGS)
    await repository.saveSettings({ volume: 0.3, lastQueueIds: ['a', 'b'], lastMediaId: 'a' })
    const s2 = await repository.loadSettings()
    expect(s2.volume).toBe(0.3)
    expect(s2.lastQueueIds).toEqual(['a', 'b'])
    expect(s2.lastMediaId).toBe('a')
    expect(s2.theme).toBe(DEFAULT_SETTINGS.theme)
  })
})

describe('media', () => {
  it('入库时去掉 file / coverUrl，读回时保留其余字段', async () => {
    const m = media('m1')
    m.coverUrl = 'blob:fake'
    await repository.addMediaBatch([m])
    const row = await repository.getMedia('m1')
    expect(row?.title).toBe('m1')
    expect(row?.file).toBeUndefined()
    expect(row?.coverUrl).toBeUndefined()
  })

  it('重复导入同一 id 只保留一条，列表按添加时间倒序', async () => {
    await repository.addMediaBatch([media('a'), media('b')])
    await repository.addMediaBatch([{ ...media('a'), title: 'a2' }])
    const list = await repository.listMedia()
    expect(list.map(m => m.id)).toEqual(['b', 'a'])
    expect(list.find(m => m.id === 'a')?.title).toBe('a2')
  })
})

describe('playRecord / favorite', () => {
  it('记录断点后可读回最后一次位置', async () => {
    await repository.addMediaBatch([media('a')])
    await repository.recordPlay('a', 1200)
    await repository.recordPlay('a', 5600)
    expect(await repository.getLastPosition('a')).toBe(5600)
    expect(await repository.getLastPosition('missing')).toBe(0)
  })

  it('toggleFavorite 来回切换', async () => {
    await repository.addMediaBatch([media('a')])
    expect(await repository.toggleFavorite('a')).toBe(true)
    expect(await repository.isFavorite('a')).toBe(true)
    expect(await repository.toggleFavorite('a')).toBe(false)
  })
})

describe('fileHandles', () => {
  it('句柄可写入并读回同一个对象', async () => {
    const fakeHandle = { kind: 'directory', name: 'Music' } as unknown as FileSystemDirectoryHandle
    await repository.putHandle('library-dir', fakeHandle)
    const row = await repository.getHandle('library-dir')
    // fake-indexeddb 走结构化克隆，只比较内容（真实浏览器对句柄按引用保存）
    expect(row?.handle).toEqual(fakeHandle)
    expect(typeof row?.savedAt).toBe('number')
    expect(await repository.getHandle('nope')).toBeUndefined()
  })

  it('clearAll 清掉句柄与媒体', async () => {
    await repository.putHandle('library-dir', { kind: 'directory' } as unknown as FileSystemDirectoryHandle)
    await repository.addMediaBatch([media('a')])
    await repository.clearAll()
    expect(await repository.getHandle('library-dir')).toBeUndefined()
    expect(await repository.listMedia()).toEqual([])
  })
})

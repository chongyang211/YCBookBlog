// MediaRepository：对上层暴露"全部/音频/视频/我喜欢/历史/歌单/评分"七类查询 + 写入。
// 对应架构篇 §1.2 的 ② Repository 层。
//
// 关键取舍：
//  - 不缓存 Blob URL（coverUrl）：由每次查询时按需 createObjectURL，调用方负责 revoke
//  - media 表写入前已经 strip 掉 .file（不能存 File 对象本身），cover 存 Blob
//  - 历史记录做 200 条上限（阶段⑤需求 §05）

import { liveQuery, type Observable } from 'dexie'
import { db, DEFAULT_SETTINGS, type FileHandleRow } from './db'
import type {
  MediaItem,
  MediaType,
  PlayRecord,
  Playlist,
  Settings,
} from '@/types'

const HISTORY_LIMIT = 200

function stripRuntimeFields(m: MediaItem): MediaItem {
  // 存库前要删掉只在内存里的 file/coverUrl
  const clone = { ...m }
  delete clone.file
  delete clone.coverUrl
  return clone
}

function rehydrateCoverUrl(m: MediaItem): MediaItem {
  if (m.cover && !m.coverUrl) {
    m.coverUrl = URL.createObjectURL(m.cover)
  }
  return m
}

export const repository = {
  /* ---------------- media ---------------- */
  async addMediaBatch(items: MediaItem[]): Promise<number> {
    const toInsert = items.map(stripRuntimeFields)
    return db.media.bulkPut(toInsert).then(() => items.length)
  },

  async getMedia(id: string): Promise<MediaItem | undefined> {
    const row = await db.media.get(id)
    return row ? rehydrateCoverUrl(row) : undefined
  },

  async listMedia(type?: MediaType): Promise<MediaItem[]> {
    const col = type ? db.media.where('type').equals(type) : db.media.toCollection()
    const rows = await col.reverse().sortBy('addedAt')
    return rows.map(rehydrateCoverUrl)
  },

  observeMedia(type?: MediaType): Observable<MediaItem[]> {
    return liveQuery(() => this.listMedia(type))
  },

  async deleteMedia(id: string): Promise<void> {
    await db.transaction('rw', db.media, db.favorite, db.rating, db.playRecord, async () => {
      await db.media.delete(id)
      await db.favorite.delete(id)
      await db.rating.delete(id)
      await db.playRecord.where('mediaId').equals(id).delete()
    })
  },

  async searchMedia(keyword: string): Promise<MediaItem[]> {
    const kw = keyword.trim().toLowerCase()
    if (!kw) return []
    const all = await db.media.toArray()
    return all
      .filter(m =>
        m.title.toLowerCase().includes(kw) ||
        m.artist.toLowerCase().includes(kw) ||
        m.album.toLowerCase().includes(kw) ||
        m.filename.toLowerCase().includes(kw),
      )
      .map(rehydrateCoverUrl)
  },

  /* ---------------- favorite ---------------- */
  async toggleFavorite(mediaId: string): Promise<boolean> {
    const exists = await db.favorite.get(mediaId)
    if (exists) {
      await db.favorite.delete(mediaId)
      return false
    }
    await db.favorite.put({ id: mediaId, addedAt: Date.now() })
    return true
  },

  async isFavorite(mediaId: string): Promise<boolean> {
    return !!(await db.favorite.get(mediaId))
  },

  async listFavorites(): Promise<MediaItem[]> {
    const favs = await db.favorite.orderBy('addedAt').reverse().toArray()
    const items = await Promise.all(favs.map(f => this.getMedia(f.id)))
    return items.filter((x): x is MediaItem => !!x)
  },

  /* ---------------- play record ---------------- */
  async recordPlay(mediaId: string, position: number): Promise<void> {
    const id = `${mediaId}-${Date.now()}`
    const rec: PlayRecord = { id, mediaId, position, playedAt: Date.now() }
    await db.playRecord.put(rec)
    // 控制上限：超过 HISTORY_LIMIT 条就按时间旧→新删除
    const total = await db.playRecord.count()
    if (total > HISTORY_LIMIT) {
      const extra = total - HISTORY_LIMIT
      const olds = await db.playRecord.orderBy('playedAt').limit(extra).primaryKeys()
      await db.playRecord.bulkDelete(olds)
    }
  },

  async getLastPosition(mediaId: string): Promise<number> {
    const last = await db.playRecord.where('mediaId').equals(mediaId).reverse().sortBy('playedAt')
    return last[0]?.position ?? 0
  },

  async listHistory(limit = 100): Promise<MediaItem[]> {
    const records = await db.playRecord.orderBy('playedAt').reverse().limit(limit).toArray()
    const seen = new Set<string>()
    const unique: PlayRecord[] = []
    for (const r of records) {
      if (!seen.has(r.mediaId)) {
        seen.add(r.mediaId)
        unique.push(r)
      }
    }
    const items = await Promise.all(unique.map(r => this.getMedia(r.mediaId)))
    return items.filter((x): x is MediaItem => !!x)
  },

  /* ---------------- playlist ---------------- */
  async createPlaylist(name: string): Promise<Playlist> {
    const pl: Playlist = {
      id: `pl-${Date.now()}`,
      name,
      mediaIds: [],
      createdAt: Date.now(),
    }
    await db.playlist.put(pl)
    return pl
  },

  async listPlaylists(): Promise<Playlist[]> {
    return db.playlist.orderBy('createdAt').reverse().toArray()
  },

  async addToPlaylist(playlistId: string, mediaId: string): Promise<void> {
    const pl = await db.playlist.get(playlistId)
    if (!pl) return
    if (!pl.mediaIds.includes(mediaId)) {
      pl.mediaIds.push(mediaId)
      await db.playlist.put(pl)
    }
  },

  async deletePlaylist(id: string): Promise<void> {
    await db.playlist.delete(id)
  },

  /* ---------------- settings ---------------- */
  async loadSettings(): Promise<Settings> {
    const s = await db.settings.get('global')
    if (s) return s
    await db.settings.put(DEFAULT_SETTINGS)
    return { ...DEFAULT_SETTINGS }
  },

  async saveSettings(partial: Partial<Settings>): Promise<void> {
    const cur = await this.loadSettings()
    await db.settings.put({ ...cur, ...partial, id: 'global' })
  },

  /* ---------------- file handle（刷新页面重放） ---------------- */
  async putHandle(id: string, handle: FileSystemFileHandle | FileSystemDirectoryHandle): Promise<void> {
    const row: FileHandleRow = { id, handle, savedAt: Date.now() }
    await db.fileHandles.put(row)
  },

  async getHandle(id: string): Promise<FileHandleRow | undefined> {
    return db.fileHandles.get(id)
  },

  /* ---------------- 清空 ---------------- */
  async clearAll(): Promise<void> {
    await Promise.all([
      db.media.clear(),
      db.playRecord.clear(),
      db.favorite.clear(),
      db.playlist.clear(),
      db.rating.clear(),
      db.fileHandles.clear(),
    ])
  },
}

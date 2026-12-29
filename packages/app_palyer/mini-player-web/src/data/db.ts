// Dexie（IndexedDB 封装）数据库定义。
// 对应书中 §05 阶段④：本地持久化。
//
// 为什么分这么多表？与架构篇 §1.3 对齐：
//   - media / playRecord / favorite / playlist / rating 五张业务表
//   - settings 存全局单例配置（id='global'）
//   - fileHandles 存 FileSystemHandle，专门为"刷新页面还能继续放本地文件"
import Dexie, { type Table } from 'dexie'
import type {
  MediaItem,
  PlayRecord,
  Favorite,
  Playlist,
  Rating,
  Settings,
} from '@/types'

/** FileSystemHandle 由浏览器维护引用，可以塞进 IndexedDB —— 这是 Web 端"记住上次目录"的唯一正道 */
export interface FileHandleRow {
  id: string
  handle: FileSystemFileHandle | FileSystemDirectoryHandle
  savedAt: number
}

class MiniPlayerDB extends Dexie {
  media!: Table<MediaItem, string>
  playRecord!: Table<PlayRecord, string>
  favorite!: Table<Favorite, string>
  playlist!: Table<Playlist, string>
  rating!: Table<Rating, string>
  settings!: Table<Settings, string>
  fileHandles!: Table<FileHandleRow, string>

  constructor() {
    super('mini_player_web')
    // 版本 1 的 schema：主键 + 常用索引
    this.version(1).stores({
      media: 'id, type, title, artist, album, addedAt',
      playRecord: 'id, mediaId, playedAt',
      favorite: 'id, addedAt',
      playlist: 'id, name, createdAt',
      rating: 'mediaId, score',
      settings: 'id',
      fileHandles: 'id, savedAt',
    })
  }
}

export const db = new MiniPlayerDB()

/** 默认设置（store 第一次启动时写入） */
export const DEFAULT_SETTINGS: Settings = {
  id: 'global',
  theme: 'auto',
  volume: 0.8,
  loopMode: 'order',
  playbackRate: 1,
  eqEnabled: false,
  eqGains: new Array(10).fill(0),
  eqPreset: 'flat',
  locale: 'zh-CN',
  lastQueueIds: [],
  lastMediaId: undefined,
}

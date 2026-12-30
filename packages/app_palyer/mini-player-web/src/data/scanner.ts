// 媒体扫描 / 导入。
// 对应书中 §03 阶段② 媒体导入与列表：三种导入通道（showDirectoryPicker / webkitdirectory / 拖拽）。
//
// 本模块只负责"把 File 变成 MediaItem"——存储/查询归 repository.ts 管。
//
// 2026-10-29 修复：filesToMedia 完成后，自动 fileCache.registerAll(items)
// 这样即使 db 存库时 strip 了 file 字段，内存池里还留着 File，播放时能正确读取。

import { parseBlob } from 'music-metadata-browser'
import type { MediaItem, MediaType } from '@/types'
import { fileCache } from '@/service/fileCache'

const AUDIO_EXT = new Set(['mp3', 'flac', 'm4a', 'aac', 'ogg', 'wav', 'opus'])
const VIDEO_EXT = new Set(['mp4', 'mkv', 'mov', 'webm', 'm4v'])

export function detectMediaType(file: File): MediaType | null {
  // 优先用 MIME，退化到扩展名（Web 端的 mime 不总是准确）
  if (file.type.startsWith('audio/')) return 'audio'
  if (file.type.startsWith('video/')) return 'video'
  const ext = file.name.split('.').pop()?.toLowerCase() ?? ''
  if (AUDIO_EXT.has(ext)) return 'audio'
  if (VIDEO_EXT.has(ext)) return 'video'
  return null
}

/** 稳定 ID：相同文件再次导入 ID 一样（去重用）。目录恢复时也用它把新取到的 File 对回曲库条目 */
export function stableId(file: File): string {
  return `media-${file.name}-${file.size}-${file.lastModified}`
}

/** 把一个 File 变成 MediaItem；读取失败也不抛，返回最小可用结构 */
export async function fileToMediaItem(
  file: File,
  source: MediaItem['source'],
  fileHandleKey?: string,
): Promise<MediaItem | null> {
  const type = detectMediaType(file)
  if (!type) return null

  const base: MediaItem = {
    id: stableId(file),
    type,
    title: file.name.replace(/\.[^.]+$/, ''),
    artist: 'Unknown',
    album: 'Unknown',
    durationMs: 0,
    filename: file.name,
    size: file.size,
    mime: file.type || `${type}/*`,
    addedAt: Math.floor(Date.now() / 1000),  // 契约口径：Unix 秒（旧数据存的毫秒，排序容忍）
    source,
    file,
    fileHandleKey,
  }

  // 只有音频走 music-metadata-browser（视频走 <video> 元数据事件在加载时读）
  if (type === 'audio') {
    try {
      const meta = await parseBlob(file)
      if (meta.common.title) base.title = meta.common.title
      if (meta.common.artist) base.artist = meta.common.artist
      if (meta.common.album) base.album = meta.common.album
      if (meta.format.duration) base.durationMs = Math.floor(meta.format.duration * 1000)

      const pic = meta.common.picture?.[0]
      if (pic) {
        const blob = new Blob([new Uint8Array(pic.data)], { type: pic.format })
        base.cover = blob
        base.coverUrl = URL.createObjectURL(blob)
      }
    } catch (e) {
      // 解析失败不致命——文件仍然可播，只是元数据空
      console.warn('[scanner] parse metadata failed:', file.name, e)
    }
  } else if (type === 'video') {
    // 视频也尝试拿时长，用一个临时 <video> probe
    try {
      base.durationMs = await probeVideoDuration(file)
    } catch {/* noop */}
  }

  return base
}

function probeVideoDuration(file: File): Promise<number> {
  return new Promise((res, rej) => {
    const url = URL.createObjectURL(file)
    const v = document.createElement('video')
    v.preload = 'metadata'
    v.src = url
    v.onloadedmetadata = () => {
      const ms = Math.floor(v.duration * 1000)
      URL.revokeObjectURL(url)
      res(ms || 0)
    }
    v.onerror = () => {
      URL.revokeObjectURL(url)
      rej(new Error('probe failed'))
    }
  })
}

/** 递归遍历 DirectoryHandle（File System Access API） */
export async function* walkDirectoryHandle(
  dir: FileSystemDirectoryHandle,
): AsyncGenerator<File> {
  // @ts-expect-error TS 内置声明的 entries 还没覆盖
  for await (const [name, entry] of dir.entries()) {
    if (entry.kind === 'directory') {
      yield* walkDirectoryHandle(entry as FileSystemDirectoryHandle)
    } else {
      try {
        const file = await (entry as FileSystemFileHandle).getFile()
        yield new File([file], name, { type: file.type, lastModified: file.lastModified })
      } catch (e) {
        console.warn('[scanner] get file failed:', name, e)
      }
    }
  }
}

/** 批量把 File[] 转为 MediaItem[]（忽略不认识的类型）
 *  完成后自动把 File 注册到 fileCache 内存池 —— 这是修复"文件无法播放"的关键一环 */
export async function filesToMedia(
  files: File[],
  source: MediaItem['source'],
): Promise<MediaItem[]> {
  const items = await Promise.all(files.map(f => fileToMediaItem(f, source)))
  const valid = items.filter((x): x is MediaItem => x !== null)
  fileCache.registerAll(valid)
  return valid
}

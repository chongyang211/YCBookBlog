// src/main/library.ts —— 曲库 / 收藏 / 历史 / 设置 / 会话，全部落在 yc_kv
//
// 键空间（都在同一个 kv 目录）：
//   media:<id>      MediaItem 的 JSON
//   media:index     全部 id 的 JSON 数组（保证顺序稳定）
//   fav:<id>        收藏时间（Unix 秒）
//   history:<id>    { lastPlayedAt, positionMs }
//   setting:<key>   设置项（JSON 编码）
//   session:queue   上次会话 { ids, index, positionMs }
//
// 标签 / 时长 / 封面由 yc_media 读取；封面写到 userData/covers/<id>.<ext>，
// 渲染层通过 media:// 协议直接当图片地址用。

import crypto from 'node:crypto';
import fs from 'node:fs';
import path from 'node:path';
import { app } from 'electron';
import { getNative, type YcKv } from './native/bindings';
import type { MediaItem, ScanProgress, Settings, Session } from '@shared/types';
import { findSidecar, decodeSidecar, isMediaFile, mediaTypeOf } from '@shared/lyrics';
import { normalizeLoopMode, parseSession, restoreSession } from '@shared/persistence';
import { log } from './log';

const DEFAULT_SETTINGS: Settings = {
  volume: 0.8,
  loopMode: 'order',
  rate: 1,
  theme: 'auto',
  restoreOnStart: true,
};

const K = {
  media: (id: string) => `media:${id}`,
  index: 'media:index',
  fav: (id: string) => `fav:${id}`,
  history: (id: string) => `history:${id}`,
  setting: (key: string) => `setting:${key}`,
  session: 'session:queue',
};

/** 稳定 ID：path+size+mtime 的 sha1 前 16 位（文件内容变化会得到新 ID） */
export function stableId(filePath: string, size: number, mtimeMs: number): string {
  return crypto.createHash('sha1').update(`${filePath}|${size}|${Math.floor(mtimeMs)}`).digest('hex').slice(0, 16);
}

interface StoredMedia extends Omit<MediaItem, 'favorite' | 'exists' | 'lastPlayedAt' | 'lastPositionMs'> {
  mtimeMs: number;
}
interface HistoryRecord { lastPlayedAt: number; positionMs: number; }

export class Library {
  private kv: YcKv;
  private coverDir: string;

  constructor(kvDir: string) {
    this.kv = getNative().kvOpen(kvDir);
    this.coverDir = path.join(app.getPath('userData'), 'covers');
    fs.mkdirSync(this.coverDir, { recursive: true });
  }

  close(): void {
    try {
      this.kv.sync();
    } finally {
      this.kv.close();
    }
  }

  // ---------------- 设置 / 会话 ----------------

  getSetting<K extends keyof Settings>(key: K): Settings[K] {
    const raw = this.kv.getString(K.setting(key));
    if (raw === null) return DEFAULT_SETTINGS[key];
    try {
      const v = JSON.parse(raw) as Settings[K];
      if (v === null || v === undefined) return DEFAULT_SETTINGS[key];
      // LoopMode 旧持久化值兼容（sequence/shuffle → order/random），写回统一新值
      if (key === 'loopMode') return normalizeLoopMode(v) as Settings[K];
      return v;
    } catch {
      return DEFAULT_SETTINGS[key];
    }
  }

  setSetting<K extends keyof Settings>(key: K, value: Settings[K]): void {
    this.kv.put(K.setting(key), JSON.stringify(value));
  }

  saveSession(s: Session): void {
    this.kv.put(K.session, JSON.stringify(s));
  }

  loadSession(): Session | null {
    return parseSession(this.kv.getString(K.session));
  }

  /** 还原会话：跳过已不存在的曲目 */
  restoreSession(): { items: MediaItem[]; index: number; positionMs: number } | null {
    const s = this.loadSession();
    if (!s) return null;
    const r = restoreSession(s, (id) => {
      const m = this.readMedia(id);
      return !!m && fs.existsSync(m.path);
    });
    if (!r) return null;
    return { items: r.ids.map((id) => this.decorate(this.readMedia(id)!)), index: r.index, positionMs: r.positionMs };
  }

  // ---------------- 曲库 ----------------

  private readIndex(): string[] {
    try {
      const v = JSON.parse(this.kv.getString(K.index) ?? '[]');
      return Array.isArray(v) ? (v.filter((x) => typeof x === 'string') as string[]) : [];
    } catch {
      return [];
    }
  }

  private writeIndex(ids: string[]): void {
    this.kv.put(K.index, JSON.stringify(ids));
  }

  private readMedia(id: string): StoredMedia | null {
    const raw = this.kv.getString(K.media(id));
    if (!raw) return null;
    try {
      return JSON.parse(raw) as StoredMedia;
    } catch {
      return null;
    }
  }

  private readHistory(id: string): HistoryRecord | null {
    const raw = this.kv.getString(K.history(id));
    if (!raw) return null;
    try {
      return JSON.parse(raw) as HistoryRecord;
    } catch {
      return null;
    }
  }

  /** 补上收藏 / 历史与"文件是否仍在"的运行时字段 */
  private decorate(m: StoredMedia): MediaItem {
    const h = this.readHistory(m.id);
    const { mtimeMs: _mtime, ...rest } = m;
    void _mtime;
    return {
      ...rest,
      favorite: this.kv.contains(K.fav(m.id)),
      lastPlayedAt: h?.lastPlayedAt,
      lastPositionMs: h?.positionMs,
      exists: fs.existsSync(m.path),
    };
  }

  listMedia(): MediaItem[] {
    const out: MediaItem[] = [];
    for (const id of this.readIndex()) {
      const m = this.readMedia(id);
      if (m) out.push(this.decorate(m));
    }
    return out;
  }

  getMedia(id: string): MediaItem | null {
    const m = this.readMedia(id);
    return m ? this.decorate(m) : null;
  }

  toggleFavorite(id: string): boolean {
    if (this.kv.contains(K.fav(id))) {
      this.kv.remove(K.fav(id));
      return false;
    }
    this.kv.put(K.fav(id), String(Math.floor(Date.now() / 1000)));
    return true;
  }

  recordPlay(id: string, positionMs: number): void {
    this.kv.put(K.history(id), JSON.stringify({ lastPlayedAt: Math.floor(Date.now() / 1000), positionMs: Math.max(0, Math.floor(positionMs)) } satisfies HistoryRecord));
  }

  /** 删除文件已不存在的条目，返回清理数量 */
  removeMissing(): number {
    const keep: string[] = [];
    let removed = 0;
    for (const id of this.readIndex()) {
      const m = this.readMedia(id);
      if (m && fs.existsSync(m.path)) {
        keep.push(id);
      } else {
        this.kv.remove(K.media(id));
        this.kv.remove(K.fav(id));
        this.kv.remove(K.history(id));
        ++removed;
      }
    }
    if (removed) this.writeIndex(keep);
    return removed;
  }

  clearLibrary(): void {
    for (const id of this.readIndex()) {
      this.kv.remove(K.media(id));
      this.kv.remove(K.fav(id));
      this.kv.remove(K.history(id));
    }
    this.kv.remove(K.index);
    this.kv.remove(K.session);
    // 清理封面缓存
    for (const f of fs.readdirSync(this.coverDir)) {
      try { fs.rmSync(path.join(this.coverDir, f)); } catch { /* 单个文件删不掉不影响整体 */ }
    }
  }

  // ---------------- 扫描 / 导入 ----------------

  /**
   * 导入目录（递归）或单个文件。每处理若干文件让出一次事件循环，避免 FFI 同步调用长时间占住主进程。
   * 目录内本次没有再见到的旧条目会被移除（文件被改名 / 删除）。
   */
  async importPaths(paths: string[], onProgress: (p: ScanProgress) => void): Promise<number> {
    const files: string[] = [];
    for (const p of paths) {
      if (!fs.existsSync(p)) continue;
      if (fs.statSync(p).isDirectory()) await this.collectFiles(p, files, (done) => onProgress({ phase: 'scanning', done }));
      else if (isMediaFile(p)) files.push(p);
    }

    const index = this.readIndex();
    const indexSet = new Set(index);
    const seen = new Set<string>();
    let done = 0;
    for (const file of files) {
      try {
        const id = this.ingestFile(file);
        if (id) {
          seen.add(id);
          if (!indexSet.has(id)) {
            indexSet.add(id);
            index.push(id);
          }
        }
      } catch (e) {
        log.warn('library', `ingest failed ${file}: ${(e as Error).message}`);
      }
      if (++done % 8 === 0) {
        onProgress({ phase: 'reading-tags', done });
        await new Promise<void>((r) => setImmediate(r));
      }
    }

    // 目录导入：移除根目录下本次没扫到的旧条目
    const roots = paths.filter((p) => fs.existsSync(p) && fs.statSync(p).isDirectory()).map((p) => path.resolve(p) + path.sep);
    if (roots.length) {
      const kept: string[] = [];
      for (const id of index) {
        const m = this.readMedia(id);
        const underRoots = m && roots.some((r) => m.path.startsWith(r));
        if (underRoots && !seen.has(id)) {
          this.kv.remove(K.media(id));
          this.kv.remove(K.fav(id));
          this.kv.remove(K.history(id));
        } else {
          kept.push(id);
        }
      }
      this.writeIndex(kept);
    } else {
      this.writeIndex(index);
    }
    this.kv.sync();
    onProgress({ phase: 'done', done });
    return seen.size;
  }

  private async collectFiles(root: string, out: string[], onTick: (done: number) => void): Promise<void> {
    const stack: string[] = [root];
    let n = 0;
    while (stack.length) {
      const dir = stack.pop()!;
      let entries: fs.Dirent[];
      try {
        entries = await fs.promises.readdir(dir, { withFileTypes: true });
      } catch {
        continue;   // 无权限目录跳过
      }
      for (const e of entries) {
        const full = path.join(dir, e.name);
        if (e.isDirectory()) {
          if (e.name.startsWith('.')) continue;
          stack.push(full);
        } else if (e.isFile() && isMediaFile(e.name)) {
          out.push(full);
          if (++n % 64 === 0) {
            onTick(n);
            await new Promise<void>((r) => setImmediate(r));
          }
        }
      }
    }
  }

  /** 读标签与封面并落库；返回 id，无法解析时返回 null */
  private ingestFile(file: string): string | null {
    const abs = path.resolve(file);
    const st = fs.statSync(abs);
    const id = stableId(abs, st.size, st.mtimeMs);

    const base: StoredMedia = {
      id,
      type: mediaTypeOf(abs),
      path: abs,
      title: path.basename(abs).replace(/\.[^.]+$/, ''),
      sizeBytes: st.size,
      addedAt: Math.floor(Date.now() / 1000),
      durationMs: 0,
      mtimeMs: st.mtimeMs,
    };
    const prev = this.readMedia(id);
    if (prev) base.addedAt = prev.addedAt;   // 重复导入保留首次入库时间

    const info = getNative().readMetadata(abs, true);
    if (info) {
      if (info.title) base.title = info.title;
      if (info.artist) base.artist = info.artist;
      if (info.album) base.album = info.album;
      if (info.durationMs > 0) base.durationMs = info.durationMs;
      if (info.cover && info.cover.length) {
        const ext = info.coverMime === 'image/png' ? 'png' : 'jpg';
        const coverPath = path.join(this.coverDir, `${id}.${ext}`);
        try {
          fs.writeFileSync(coverPath, info.cover);
          base.coverPath = coverPath;
        } catch (e) {
          log.warn('library', `cover write failed ${coverPath}: ${(e as Error).message}`);
        }
      }
    } else {
      log.debug('library', `readInfo failed ${abs}: ${getNative().lastError()}`);
    }
    this.kv.put(K.media(id), JSON.stringify(base));
    return id;
  }

  // ---------------- 歌词 / 字幕 ----------------

  /** 同名 .lrc → 内嵌歌词；都没有返回 null */
  getLyrics(mediaPath: string): string | null {
    const dir = path.dirname(mediaPath);
    try {
      const entries = fs.readdirSync(dir);
      const hit = findSidecar(entries, mediaPath, ['.lrc']);
      if (hit) return decodeSidecar(fs.readFileSync(path.join(dir, hit)));
    } catch {
      /* 目录不可读：退回内嵌歌词 */
    }
    const info = getNative().readMetadata(mediaPath, false);
    return info?.lyrics ?? null;
  }

  /** 同名 .srt 优先于 .vtt；没有返回 null */
  getSubtitles(mediaPath: string): string | null {
    try {
      const dir = path.dirname(mediaPath);
      const hit = findSidecar(fs.readdirSync(dir), mediaPath, ['.srt', '.vtt']);
      return hit ? decodeSidecar(fs.readFileSync(path.join(dir, hit))) : null;
    } catch {
      return null;
    }
  }

}


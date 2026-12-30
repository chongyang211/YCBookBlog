// src/shared/types.ts —— IPC 契约与核心类型
//
// renderer 永远不直接访问 Node；所有主进程能力都经 preload 暴露的 Api 走 IPC。
// 字段命名与 Web / Qt 端的 MediaItem 对齐，便于跨端对照。

export type MediaType = 'audio' | 'video';

export interface MediaItem {
  id: string;              // 稳定主键：sha1(path+size+mtime) 前 16 位
  type: MediaType;
  path: string;            // 绝对路径
  title: string;
  artist?: string;
  album?: string;
  durationMs: number;
  sizeBytes: number;
  addedAt: number;         // Unix 秒
  coverPath?: string;      // 封面缓存文件（media:// 可直接作为 img src）
  favorite: boolean;
  lastPlayedAt?: number;   // Unix 秒，没播过为空
  lastPositionMs?: number;
  exists: boolean;         // 运行时字段：文件是否仍存在
}

export type PlaybackState = 'idle' | 'loading' | 'playing' | 'paused' | 'ended' | 'error';
/** 播放模式：顺序循环 / 单曲循环 / 随机 */
export type LoopMode = 'sequence' | 'single' | 'shuffle';

export interface LrcLine {
  timeMs: number;
  text: string;
  translation: string | null;
}

export interface SubtitleCue {
  startMs: number;
  endMs: number;
  text: string;
}

/** 重启后要恢复的会话：队列顺序、当前曲、进度 */
export interface Session {
  ids: string[];
  index: number;
  positionMs: number;
}

/** 主进程还原后的会话：队列已按 id 解析为曲目 */
export interface RestoredSession {
  items: MediaItem[];
  index: number;
  positionMs: number;
}

export interface Settings {
  volume: number;
  loopMode: LoopMode;
  rate: number;
  theme: 'auto' | 'light' | 'dark';
  restoreOnStart: boolean;
}

export interface ScanProgress {
  done: number;
  phase: 'scanning' | 'reading-tags' | 'done';
}

// ---------- IPC 契约（main ↔ renderer） ----------

export interface Api {
  getVersion(): Promise<{ app: string; electron: string; native: string }>;
  pickDirectory(): Promise<string | null>;
  pickFiles(): Promise<string[]>;
  /** 拖拽进窗口的 File 对象 → 磁盘路径（Electron 32+ 需经 webUtils 取） */
  pathForFile(file: File): string;
  /** 扫描目录或导入文件（递归）；进度经 onScanProgress 推送 */
  importPaths(paths: string[]): Promise<{ total: number }>;
  onScanProgress(cb: (p: ScanProgress) => void): () => void;
  listMedia(): Promise<MediaItem[]>;
  getMedia(id: string): Promise<MediaItem | null>;
  toggleFavorite(id: string): Promise<boolean>;
  recordPlay(id: string, positionMs: number): Promise<void>;
  getSetting<K extends keyof Settings>(key: K): Promise<Settings[K]>;
  setSetting<K extends keyof Settings>(key: K, value: Settings[K]): Promise<void>;
  saveSession(s: Session): Promise<void>;
  /** 还原上次会话：ids 已解析为曲目并剔除磁盘上已不存在的项；无可还原内容返回 null */
  loadSession(): Promise<RestoredSession | null>;
  /** 同名 .lrc → 内嵌歌词；都没有返回 null */
  getLyrics(path: string): Promise<string | null>;
  parseLrc(text: string): Promise<LrcLine[]>;
  /** 同名 .srt / .vtt 原文；没有返回 null */
  getSubtitles(path: string): Promise<string | null>;
  removeMissing(): Promise<number>;
  clearLibrary(): Promise<void>;
  showItemInFolder(path: string): Promise<void>;
  /** 系统用"打开方式"或第二个实例传入的文件 */
  onOpenFiles(cb: (paths: string[]) => void): () => void;
}

declare global {
  interface Window {
    api: Api;
  }
}

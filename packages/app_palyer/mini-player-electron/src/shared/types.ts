// src/shared/types.ts —— IPC 契约与核心类型
//
// renderer 永远不直接访问 Node；所有主进程能力都经 preload 暴露的 Api 走 IPC。
// 契约类型（MediaItem / LoopMode / PlaybackState / LyricLine / SubtitleCue）以 shared-contract
// 为单一事实来源（@contract），本文件 extends / re-export 补 Electron 端差异化字段。
// LoopMode 2026-12-30 起为 order/single/random；旧持久化值 sequence/shuffle 由
// library.getSetting 兼容映射（见 @shared/persistence 的 normalizeLoopMode）。

import type { LoopMode, MediaItem as ContractMediaItem } from '@contract/types';

export type {
  MediaType,
  PlaybackState,
  LoopMode,
  LyricLine,
  LyricsDocument,
  SubtitleCue,
} from '@contract/types';

/** 歌词行的端内别名（历史命名，等价契约 LyricLine） */
export type LrcLine = import('@contract/types').LyricLine;

export interface MediaItem extends ContractMediaItem {
  /* 继承契约：id/type/title/artist?/album?/durationMs/addedAt(Unix 秒)/coverPath? */

  path: string;            // 绝对路径
  sizeBytes: number;
  favorite: boolean;
  lastPlayedAt?: number;   // Unix 秒，没播过为空
  lastPositionMs?: number;
  exists: boolean;         // 运行时字段：文件是否仍存在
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

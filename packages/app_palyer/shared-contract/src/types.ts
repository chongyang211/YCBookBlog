// 统一媒体契约类型：mini-player-web 与 mini-player-electron 共用的单一事实来源。
//
// 口径约定（2026-12-30 Phase 0 拍板）：
//   - 时长一律 durationMs（毫秒）；addedAt 一律 Unix 秒
//   - 循环模式 order / single / random（原 Electron 的 sequence/shuffle 由读取侧兼容映射）
//   - PlaybackState 取 Web 全集 7 值（含 ready；Qt/Android 无 ready 态，映射见 docs/protocol-mapping.md）
//   - 各端在各自类型里 extends 契约 MediaItem，补差异化字段（Web: File/fileHandleKey…；Electron: path/sizeBytes…），
//     底层资源定位方式本质不同（File 对象 vs 文件路径 vs content URI），不强行统一

export type MediaType = 'audio' | 'video';

/** 播放状态全集（7 值） */
export type PlaybackState =
  | 'idle'
  | 'loading'
  | 'ready'
  | 'playing'
  | 'paused'
  | 'ended'
  | 'error';

/** 循环模式：顺序循环 / 单曲循环 / 随机播放 */
export type LoopMode = 'order' | 'single' | 'random';

/** 契约级媒体条目：只含四端共有的核心字段，各端 extends 后补自身字段 */
export interface MediaItem {
  /** 端内稳定主键（Web: 文件名+大小+mtime 组合；Electron: sha1(path+size+mtime) 前 16 位） */
  id: string;
  type: MediaType;
  title: string;
  artist?: string;
  album?: string;
  /** 时长，毫秒 */
  durationMs: number;
  /** 添加到库的时间，Unix 秒 */
  addedAt: number;
  /** 封面定位（端内语义：Electron 为缓存文件路径走 media://；Web 为 blob URL，字段名不同） */
  coverPath?: string;
}

/** LRC 一行（按 timeMs 升序）。
 *  同一时间戳的连续行按 native（common_core media/lrc.cpp）规则合并：首行原文，后续行进 translation */
export interface LyricLine {
  /** 毫秒 */
  timeMs: number;
  text: string;
  /** 双语歌词译文（同时间戳的下一行）；单语歌词无此字段 */
  translation?: string;
}

/** parseLrc 的返回：行列表 + 元信息 + 全局偏移 */
export interface LyricsDocument {
  lines: LyricLine[];
  /** [ti:]/[ar:]/[al:]/[by:] 等元信息 */
  meta: Record<string, string>;
  /** 全局偏移毫秒（正值表示整体提前）。
   *  与 native 行为对齐由使用方生效：对比位置用 positionMs - offset，不烘进 timeMs */
  offset: number;
}

/** 一条字幕（SRT / WebVTT 解析结果） */
export interface SubtitleCue {
  startMs: number;
  endMs: number;
  text: string;
}

// 播放状态仓库：队列 / 当前曲 / 播放态 / 歌词字幕 / 设置持久化
// 实际的 <audio>/<video> 元素由 components/PlayerEngine 驱动，仓库只保存状态与决策。

import { create } from 'zustand';
import type { LrcLine, LoopMode, MediaItem, PlaybackState, SubtitleCue } from '@shared/types';
import { indexOfId, moved, pickAfterRemove, pickNextIndex, pickPrevIndex } from '@shared/queueLogic';
import { engine } from './engineBridge';

const MAX_ERROR_STREAK = 50;

interface PlayerStore {
  queue: MediaItem[];
  currentId?: string;
  state: PlaybackState;
  positionMs: number;
  durationMs: number;
  volume: number;
  muted: boolean;
  loopMode: LoopMode;
  rate: number;
  seeking: boolean;
  lyrics: LrcLine[];
  subtitles: SubtitleCue[];
  /** 最近一次错误文案（Toast 用） */
  lastError?: string;
  errorStreak: number;

  playList(items: MediaItem[], index: number): void;
  playItem(item: MediaItem): void;
  jumpTo(id: string): void;
  next(auto: boolean): void;
  prev(): void;
  remove(id: string): void;
  move(from: number, to: number): void;
  playNext(item: MediaItem): void;
  append(item: MediaItem): void;
  clearQueue(): void;

  setEngineState(s: PlaybackState): void;
  setPosition(ms: number): void;
  setDuration(ms: number): void;
  setSeeking(b: boolean): void;
  setVolume(v: number): void;
  toggleMute(): void;
  setLoopMode(m: LoopMode): void;
  setRate(r: number): void;
  setLyrics(lines: LrcLine[]): void;
  setSubtitles(cues: SubtitleCue[]): void;
  reportError(message: string): { skip: boolean };
  /** 恢复会话后直接写入（不触发播放） */
  adoptRestored(items: MediaItem[], index: number, positionMs: number): void;
}

export const usePlayer = create<PlayerStore>((set, get) => ({
  queue: [],
  currentId: undefined,
  state: 'idle',
  positionMs: 0,
  durationMs: 0,
  volume: 0.8,
  muted: false,
  loopMode: 'order',
  rate: 1,
  seeking: false,
  lyrics: [],
  subtitles: [],
  errorStreak: 0,

  playList: (items, index) => set(() => {
    if (!items.length) return {};
    const i = Math.min(Math.max(0, index), items.length - 1);
    return { queue: items, currentId: items[i].id, positionMs: 0, durationMs: items[i].durationMs, state: 'loading', lyrics: [], subtitles: [], errorStreak: 0, lastError: undefined };
  }),

  playItem: (item) => get().playList([item], 0),

  jumpTo: (id) => {
    const { queue } = get();
    const idx = indexOfId(queue, id);
    if (idx < 0) return;
    set({ currentId: id, positionMs: 0, durationMs: queue[idx].durationMs, state: 'loading', lyrics: [], subtitles: [], errorStreak: 0, lastError: undefined });
  },

  next: (auto) => {
    const { queue, currentId, loopMode } = get();
    const idx = indexOfId(queue, currentId);
    const n = pickNextIndex(queue.length, idx, loopMode, auto);
    if (n < 0) return;
    set({ currentId: queue[n].id, positionMs: 0, durationMs: queue[n].durationMs, state: 'loading', lyrics: [], subtitles: [], lastError: undefined });
  },

  prev: () => {
    const { queue, currentId, positionMs } = get();
    if (positionMs > 3000) {
      // FR-7：真实 seek(0) —— 只 setPosition 会被下一次 timeupdate 覆盖回去
      get().setPosition(0);
      engine.seek(0);
      return;
    }
    const idx = indexOfId(queue, currentId);
    const n = pickPrevIndex(queue.length, idx);
    if (n < 0) return;
    set({ currentId: queue[n].id, positionMs: 0, durationMs: queue[n].durationMs, state: 'loading', lyrics: [], subtitles: [], lastError: undefined });
  },

  remove: (id) => set((s) => {
    const idx = indexOfId(s.queue, id);
    if (idx < 0) return {};
    const cur = indexOfId(s.queue, s.currentId);
    const nextIdx = pickAfterRemove(s.queue.length, idx, cur);
    const queue = s.queue.filter((x) => x.id !== id);
    if (idx !== cur) return { queue };
    if (nextIdx < 0) return { queue: [], currentId: undefined, state: 'idle', positionMs: 0, durationMs: 0, lyrics: [], subtitles: [] };
    const item = queue[nextIdx];
    return { queue, currentId: item.id, positionMs: 0, durationMs: item.durationMs, state: 'loading', lyrics: [], subtitles: [] };
  }),

  move: (from, to) => set((s) => ({ queue: moved(s.queue, from, to) })),

  playNext: (item) => set((s) => {
    if (!s.queue.length) return { queue: [item], currentId: item.id, state: 'loading', positionMs: 0, durationMs: item.durationMs, lyrics: [], subtitles: [] };
    const cur = indexOfId(s.queue, s.currentId);
    const at = cur + 1;
    if (cur >= 0 && (s.queue[cur].id === item.id || s.queue[at]?.id === item.id)) return {};
    const queue = [...s.queue];
    queue.splice(Math.max(0, at), 0, item);
    return { queue };
  }),

  append: (item) => set((s) => s.queue.length ? { queue: [...s.queue, item] } : { queue: [item], currentId: item.id, state: 'loading', positionMs: 0, durationMs: item.durationMs, lyrics: [], subtitles: [] }),

  clearQueue: () => set({ queue: [], currentId: undefined, state: 'idle', positionMs: 0, durationMs: 0, lyrics: [], subtitles: [] }),

  setEngineState: (state) => set((s) => (state === 'playing' ? { state, errorStreak: 0 } : { state })),
  setPosition: (ms) => set({ positionMs: ms }),
  setDuration: (ms) => set({ durationMs: ms }),
  setSeeking: (b) => set({ seeking: b }),
  setVolume: (v) => set((s) => ({ volume: Math.min(1, Math.max(0, v)), muted: v > 0 ? false : s.muted })),
  toggleMute: () => set((s) => ({ muted: !s.muted })),
  setLoopMode: (loopMode) => set({ loopMode }),
  setRate: (rate) => set({ rate }),
  setLyrics: (lyrics) => set({ lyrics }),
  setSubtitles: (subtitles) => set({ subtitles }),

  reportError: (message) => {
    const { queue, errorStreak } = get();
    const streak = errorStreak + 1;
    const skip = queue.length > 1 && streak <= queue.length && streak <= MAX_ERROR_STREAK;
    set({ lastError: message, state: 'error', errorStreak: streak });
    return { skip };
  },

  adoptRestored: (items, index, positionMs) => set({
    queue: items, currentId: items[index]?.id, positionMs, durationMs: items[index]?.durationMs ?? 0, state: 'idle', lyrics: [], subtitles: [],
  }),
}));


export const selectCurrent = (s: PlayerStore): MediaItem | undefined => s.queue.find((x) => x.id === s.currentId);

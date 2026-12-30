// 媒体库仓库：全部条目 + 当前分类 + 搜索；所有数据经 IPC 来自主进程的 yc_kv
import { create } from 'zustand';
import type { MediaItem } from '@shared/types';

export type LibraryTab = 'all' | 'audio' | 'video' | 'favorite' | 'history';

interface LibraryStore {
  items: MediaItem[];
  tab: LibraryTab;
  keyword: string;
  scanning: boolean;
  scanProgress: string;
  setTab(tab: LibraryTab): void;
  setKeyword(k: string): void;
  refresh(): Promise<void>;
  importPaths(paths: string[]): Promise<void>;
  toggleFavorite(id: string): Promise<boolean>;
  removeMissing(): Promise<number>;
  clear(): Promise<void>;
  onScanProgress(p: { done: number; phase: 'scanning' | 'reading-tags' | 'done' }): void;
}

export const useLibrary = create<LibraryStore>((set, get) => ({
  items: [],
  tab: 'all',
  keyword: '',
  scanning: false,
  scanProgress: '',

  setTab: (tab) => set({ tab }),
  setKeyword: (keyword) => set({ keyword }),

  refresh: async () => {
    set({ items: await window.api.listMedia() });
  },

  importPaths: async (paths) => {
    if (!paths.length) return;
    set({ scanning: true, scanProgress: '准备扫描…' });
    try {
      await window.api.importPaths(paths);
    } finally {
      set({ scanning: false, scanProgress: '' });
      await get().refresh();
    }
  },

  toggleFavorite: async (id) => {
    const fav = await window.api.toggleFavorite(id);
    set((s) => ({ items: s.items.map((m) => (m.id === id ? { ...m, favorite: fav } : m)) }));
    return fav;
  },

  removeMissing: async () => {
    const n = await window.api.removeMissing();
    await get().refresh();
    return n;
  },

  clear: async () => {
    await window.api.clearLibrary();
    await get().refresh();
  },

  onScanProgress: (p) => {
    const text = p.phase === 'scanning' ? `已发现 ${p.done} 个文件…` : p.phase === 'reading-tags' ? `正在读取标签 ${p.done}…` : '';
    set({ scanProgress: text });
  },
}));

/** 当前分类 + 搜索关键字下应显示的列表 */
export function filterItems(items: MediaItem[], tab: LibraryTab, keyword: string): MediaItem[] {
  const kw = keyword.trim().toLowerCase();
  return items
    .filter((m) => {
      switch (tab) {
        case 'audio':    if (m.type !== 'audio') return false; break;
        case 'video':    if (m.type !== 'video') return false; break;
        case 'favorite': if (!m.favorite) return false; break;
        case 'history':  if (!m.lastPlayedAt) return false; break;
        default: break;
      }
      if (!kw) return true;
      return [m.title, m.artist ?? '', m.album ?? ''].some((f) => f.toLowerCase().includes(kw));
    })
    .sort((a, b) => {
      if (tab === 'history') return (b.lastPlayedAt ?? 0) - (a.lastPlayedAt ?? 0);
      return b.addedAt - a.addedAt;
    });
}

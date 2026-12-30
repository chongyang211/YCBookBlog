// 媒体库页：分类 Tab + 搜索 + 导入 + 虚拟列表 + 右键菜单
import { useEffect, useMemo, useRef, useState } from 'react';
import type { MediaItem } from '@shared/types';
import { filterItems, useLibrary, type LibraryTab } from '../store/useLibrary';
import { usePlayer } from '../store/usePlayer';
import { useToast } from '../store/useToast';
import { coverUrl, placeholderStyle, timeStr } from '../lib/format';

const TABS: { id: LibraryTab; label: string }[] = [
  { id: 'all', label: '全部' }, { id: 'audio', label: '音频' }, { id: 'video', label: '视频' },
  { id: 'favorite', label: '我喜欢' }, { id: 'history', label: '最近播放' },
];

const ROW_H = 56;
const OVERSCAN = 6;

export function LibraryPage({ searchRef }: { searchRef: React.RefObject<HTMLInputElement | null> }) {
  const items = useLibrary((s) => s.items);
  const tab = useLibrary((s) => s.tab);
  const keyword = useLibrary((s) => s.keyword);
  const scanning = useLibrary((s) => s.scanning);
  const scanProgress = useLibrary((s) => s.scanProgress);
  const setTab = useLibrary((s) => s.setTab);
  const setKeyword = useLibrary((s) => s.setKeyword);
  const refresh = useLibrary((s) => s.refresh);
  const importPaths = useLibrary((s) => s.importPaths);
  const toggleFavorite = useLibrary((s) => s.toggleFavorite);
  const removeMissing = useLibrary((s) => s.removeMissing);
  const playList = usePlayer((s) => s.playList);
  const playNext = usePlayer((s) => s.playNext);
  const append = usePlayer((s) => s.append);
  const currentId = usePlayer((s) => s.currentId);
  const show = useToast((s) => s.show);

  const [menu, setMenu] = useState<{ x: number; y: number; item: MediaItem } | null>(null);
  const listRef = useRef<HTMLDivElement>(null);
  const [scrollTop, setScrollTop] = useState(0);
  const [viewportH, setViewportH] = useState(600);

  const visible = useMemo(() => filterItems(items, tab, keyword), [items, tab, keyword]);
  const missingCount = useMemo(() => items.filter((m) => !m.exists).length, [items]);

  useEffect(() => { void refresh(); }, [refresh]);
  useEffect(() => window.api.onScanProgress((p) => useLibrary.getState().onScanProgress(p)), []);
  useEffect(() => {
    const el = listRef.current;
    if (!el) return;
    const ro = new ResizeObserver(() => setViewportH(el.clientHeight));
    ro.observe(el);
    return () => ro.disconnect();
  }, []);

  const start = Math.max(0, Math.floor(scrollTop / ROW_H) - OVERSCAN);
  const end = Math.min(visible.length, Math.ceil((scrollTop + viewportH) / ROW_H) + OVERSCAN);
  const slice = visible.slice(start, end);

  const playAt = (item: MediaItem) => playList(visible, visible.findIndex((x) => x.id === item.id));

  const onImportDir = async () => {
    const dir = await window.api.pickDirectory();
    if (dir) {
      await importPaths([dir]);
      show(`已导入 ${dir}`, 'success');
    }
  };
  const onImportFiles = async () => {
    const files = await window.api.pickFiles();
    if (files.length) {
      await importPaths(files);
      show(`已导入 ${files.length} 个文件`, 'success');
    }
  };
  const onCleanMissing = async () => {
    const n = await removeMissing();
    show(n ? `已清理 ${n} 个失效条目` : '没有失效条目', n ? 'success' : 'info');
  };

  const emptyHint = !items.length
    ? '媒体库为空 · 导入目录、拖入文件，或在系统里"用 MiniPlayer 打开"'
    : missingCount && !visible.length ? '当前分类下没有可播放的条目' : `没有匹配"${keyword}"的结果`;

  return (
    <section className="page library-page">
      <header className="toolbar">
        <h1 className="page-title">媒体库</h1>
        <input
          ref={searchRef}
          className="search"
          type="search"
          placeholder="搜索标题 / 艺人 / 专辑…  (Ctrl/⌘+F)"
          aria-label="搜索媒体库"
          value={keyword}
          onChange={(e) => setKeyword(e.target.value)}
        />
        <button type="button" className="btn" onClick={onImportDir}>📁 导入目录</button>
        <button type="button" className="btn" onClick={onImportFiles}>导入文件</button>
        {missingCount > 0 && (
          <button type="button" className="btn btn-ghost" onClick={onCleanMissing} title="移除文件已不存在的条目">清理失效 ({missingCount})</button>
        )}
      </header>

      <div className="tabs" role="tablist">
        {TABS.map((t) => (
          <button key={t.id} type="button" role="tab" aria-selected={tab === t.id}
            className={`tab${tab === t.id ? ' active' : ''}`} onClick={() => setTab(t.id)}>{t.label}</button>
        ))}
      </div>

      <div className="list-head" aria-hidden="true">
        <span>标题</span><span>时长</span>
      </div>

      <div className="media-list" ref={listRef} onScroll={(e) => setScrollTop(e.currentTarget.scrollTop)} role="listbox" aria-label="媒体列表">
        {visible.length === 0 ? (
          <div className="empty-state">{emptyHint}</div>
        ) : (
          <div style={{ height: visible.length * ROW_H, position: 'relative' }}>
            <div style={{ transform: `translateY(${start * ROW_H}px)` }}>
              {slice.map((m) => {
                const playing = m.id === currentId;
                const cover = coverUrl(m);
                return (
                  <div
                    key={m.id}
                    role="option"
                    aria-selected={playing}
                    tabIndex={0}
                    className={`media-row${playing ? ' playing' : ''}${m.exists ? '' : ' missing'}`}
                    style={{ height: ROW_H }}
                    onDoubleClick={() => m.exists && playAt(m)}
                    onKeyDown={(e) => { if (e.key === 'Enter' && m.exists) playAt(m); }}
                    onContextMenu={(e) => { e.preventDefault(); setMenu({ x: e.clientX, y: e.clientY, item: m }); }}
                    title={m.path}
                  >
                    <div className="row-cover" style={cover ? undefined : placeholderStyle(m.id)}>
                      {cover ? <img src={cover} alt="" draggable={false} /> : <span aria-hidden="true">{m.type === 'video' ? '▸' : '♪'}</span>}
                    </div>
                    <div className="row-text">
                      <div className="row-title">{m.title}{!m.exists && <span className="badge">文件不存在</span>}</div>
                      <div className="row-sub">{[m.artist, m.album].filter(Boolean).join(' · ') || '未知'}</div>
                    </div>
                    <button type="button" className={`icon-btn fav${m.favorite ? ' on' : ''}`} aria-label={m.favorite ? '取消喜欢' : '喜欢'}
                      onClick={(e) => { e.stopPropagation(); void toggleFavorite(m.id); }}>{m.favorite ? '♥' : '♡'}</button>
                    <span className="row-time">{m.durationMs ? timeStr(m.durationMs) : '--:--'}</span>
                  </div>
                );
              })}
            </div>
          </div>
        )}
      </div>

      <footer className="status-bar">
        <span>{scanning ? scanProgress || '扫描中…' : `共 ${visible.length} 项`}</span>
        <span className="hint">双击播放 · 右键更多操作 · 可拖入文件或文件夹</span>
      </footer>

      {menu && (
        <ContextMenu x={menu.x} y={menu.y} item={menu.item} onClose={() => setMenu(null)}
          onAction={(a) => {
            const it = menu.item;
            setMenu(null);
            if (a === 'favorite') void toggleFavorite(it.id);
            else if (a === 'next') { playNext(it); show(`将在下一首播放「${it.title}」`); }
            else if (a === 'append') { append(it); show('已加入队列末尾'); }
            else if (a === 'folder') void window.api.showItemInFolder(it.path);
          }} />
      )}
    </section>
  );
}

function ContextMenu({ x, y, item, onClose, onAction }: {
  x: number; y: number; item: MediaItem; onClose: () => void; onAction: (a: 'favorite' | 'next' | 'append' | 'folder') => void;
}) {
  useEffect(() => {
    const h = () => onClose();
    window.addEventListener('click', h);
    window.addEventListener('keydown', h);
    return () => { window.removeEventListener('click', h); window.removeEventListener('keydown', h); };
  }, [onClose]);
  const rows: [string, 'favorite' | 'next' | 'append' | 'folder', string][] = [
    [item.favorite ? '取消喜欢' : '喜欢', 'favorite', '❤'],
    ['下一首播放', 'next', '⏭'],
    ['加入队列末尾', 'append', '＋'],
    ['打开所在文件夹', 'folder', '📂'],
  ];
  return (
    <div className="context-menu" style={{ left: x, top: y }} role="menu" onClick={(e) => e.stopPropagation()}>
      {rows.map(([label, a, icon]) => (
        <button key={a} type="button" role="menuitem" className="menu-item" onClick={() => onAction(a)}>
          <span aria-hidden="true">{icon}</span>{label}
        </button>
      ))}
    </div>
  );
}

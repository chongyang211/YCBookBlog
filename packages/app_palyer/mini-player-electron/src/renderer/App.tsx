// src/renderer/App.tsx —— 应用外壳：侧栏 + 页面栈 + 底部控制条 + 队列面板 + Toast + 播放引擎
//
// 启动流程：读取设置（音量 / 播放模式 / 倍速 / 主题）→ 按设置恢复上次会话（队列、当前曲、进度，不自动播放）
// → 订阅系统"打开方式"传入的文件 → 订阅拖拽导入。

import { useCallback, useEffect, useRef, useState } from 'react';
import type { MediaItem } from '@shared/types';
import { engine } from './store/engineBridge';
import { usePlayer } from './store/usePlayer';
import { useLibrary } from './store/useLibrary';
import { useToast } from './store/useToast';
import { PlayerEngine, primeResume, saveSessionNow } from './components/PlayerEngine';
import { ToastHost } from './components/ToastHost';
import { Sidebar, type Page } from './components/Sidebar';
import { LibraryPage } from './components/LibraryPage';
import { PlayingPage } from './components/PlayingPage';
import { SettingsPage } from './components/SettingsPage';
import { PlayerBar } from './components/PlayerBar';
import { QueuePanel } from './components/QueuePanel';

export default function App() {
  const [page, setPage] = useState<Page>('library');
  const [queueOpen, setQueueOpen] = useState(false);
  const [dragOver, setDragOver] = useState(false);
  const searchRef = useRef<HTMLInputElement>(null);
  const show = useToast((s) => s.show);

  // ---- 设置 → 仓库 ----
  useEffect(() => {
    (async () => {
      const s = usePlayer.getState();
      s.setVolume(await window.api.getSetting('volume'));
      s.setLoopMode(await window.api.getSetting('loopMode'));
      s.setRate(await window.api.getSetting('rate'));
      document.documentElement.dataset.theme = await window.api.getSetting('theme');
      void useLibrary.getState().refresh();
    })();
  }, []);

  // ---- 恢复上次会话 ----
  useEffect(() => {
    (async () => {
      if (!(await window.api.getSetting('restoreOnStart'))) return;
      const r = await window.api.loadSession();
      if (!r) return;
      primeResume(r.positionMs);
      usePlayer.getState().adoptRestored(r.items, r.index, r.positionMs);
      show('已恢复上次播放队列', 'info', 1500);
    })();
  }, [show]);

  // ---- 队列 / 当前曲变化 → 持久化 ----
  const queue = usePlayer((s) => s.queue);
  const currentId = usePlayer((s) => s.currentId);
  useEffect(() => { void saveSessionNow(); }, [queue, currentId]);

  // ---- 系统"打开方式" / 第二实例传入的文件 ----
  useEffect(() => window.api.onOpenFiles((paths) => { void playExternal(paths); }), []);   // eslint-disable-line react-hooks/exhaustive-deps

  const playExternal = useCallback(async (paths: string[]) => {
    const lib = useLibrary.getState();
    await lib.importPaths(paths);
    const items = await window.api.listMedia();
    const wanted = new Set(paths);
    const picked = items.filter((m: MediaItem) => wanted.has(m.path));
    if (!picked.length) { show('没有可导入的音频/视频文件', 'warn'); return; }
    usePlayer.getState().playList(picked, 0);
  }, [show]);

  // ---- 拖拽导入 ----
  useEffect(() => {
    let depth = 0;
    const pathsFromEvent = (e: DragEvent): string[] => Array.from(e.dataTransfer?.files ?? []).map((f) => window.api.pathForFile(f)).filter(Boolean);
    const onEnter = (e: DragEvent) => { if (e.dataTransfer?.types.includes('Files')) { ++depth; setDragOver(true); } };
    const onLeave = () => { if (--depth <= 0) { depth = 0; setDragOver(false); } };
    const onOver = (e: DragEvent) => { if (e.dataTransfer?.types.includes('Files')) e.preventDefault(); };
    const onDrop = (e: DragEvent) => {
      if (!e.dataTransfer?.types.includes('Files')) return;
      e.preventDefault();
      depth = 0;
      setDragOver(false);
      const paths = pathsFromEvent(e);
      if (paths.length) void playExternal(paths);
    };
    window.addEventListener('dragenter', onEnter);
    window.addEventListener('dragleave', onLeave);
    window.addEventListener('dragover', onOver);
    window.addEventListener('drop', onDrop);
    return () => {
      window.removeEventListener('dragenter', onEnter);
      window.removeEventListener('dragleave', onLeave);
      window.removeEventListener('dragover', onOver);
      window.removeEventListener('drop', onDrop);
    };
  }, [playExternal]);

  // ---- 快捷键 ----
  useEffect(() => {
    const onKey = (e: KeyboardEvent) => {
      const t = e.target as HTMLElement | null;
      const typing = t && (t.tagName === 'INPUT' && (t as HTMLInputElement).type !== 'range' || t.tagName === 'TEXTAREA' || t.isContentEditable);
      const mod = e.ctrlKey || e.metaKey;
      if (mod && e.key.toLowerCase() === 'f') {
        e.preventDefault();
        setPage('library');
        searchRef.current?.focus();
        searchRef.current?.select();
        return;
      }
      if (typing) return;
      const p = usePlayer.getState();
      switch (e.key) {
        case ' ': case 'Spacebar': e.preventDefault(); engine.toggle(); break;
        case 'ArrowLeft':  engine.seek(p.positionMs - 5000); break;
        case 'ArrowRight': engine.seek(p.positionMs + 5000); break;
        case 'ArrowUp':   e.preventDefault(); p.setVolume(p.volume + 0.05); break;
        case 'ArrowDown': e.preventDefault(); p.setVolume(p.volume - 0.05); break;
        case 'm': case 'M': p.toggleMute(); break;
        case 'n': case 'N': p.next(false); break;
        case 'p': case 'P': p.prev(); break;
        case 'f': case 'F': {
          const host = document.querySelector<HTMLElement>('.video-stage');
          if (host) { if (document.fullscreenElement) void document.exitFullscreen(); else void host.requestFullscreen(); }
          break;
        }
        default: break;
      }
    };
    window.addEventListener('keydown', onKey);
    return () => window.removeEventListener('keydown', onKey);
  }, []);


  return (
    <div className="app" aria-label="MiniPlayer">
      <div className="app-main">
        <Sidebar page={page} onNavigate={setPage} />
        <main className="content">
          {page === 'library' && <LibraryPage searchRef={searchRef} />}
          {page === 'playing' && <PlayingPage />}
          {page === 'settings' && <SettingsPage />}
        </main>
        {queueOpen && <QueuePanel onClose={() => setQueueOpen(false)} />}
      </div>
      <PlayerBar onGoPlaying={() => setPage('playing')} queueOpen={queueOpen} onToggleQueue={() => setQueueOpen((v) => !v)} />
      <ToastHost />
      {dragOver && <div className="drop-overlay" aria-hidden="true"><div>松开以导入到媒体库并播放</div></div>}
      <PlayerEngine />
    </div>
  );
}

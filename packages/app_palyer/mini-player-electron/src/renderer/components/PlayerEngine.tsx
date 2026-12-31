// PlayerEngine：持有唯一的 <audio>/<video> 元素，把 store 的状态翻译成元素操作、把元素事件翻译回 store。
//
// 约定：切歌由 currentId 变化驱动；播放/暂停/seek 经 engineBridge 命令式下发；
// 播放失败统一 reportError → Toast，队列多于 1 首时自动跳下一首，整队失败后停下。

import { createContext, useContext, useEffect, useRef } from 'react';
import { createPortal } from 'react-dom';
import { toMediaUrl } from '@shared/mediaUrl';
import { engine } from '../store/engineBridge';
import { selectCurrent, usePlayer } from '../store/usePlayer';
import { useToast } from '../store/useToast';

/** 视频元素要显示在"正在播放"页的画面区；宿主节点由 PlayingPage 提供 */
export const MediaHostContext = createContext<HTMLElement | null>(null);

// 下一次切歌是否自动播放、从何处开始（启动恢复会话时用）
const pendingAutoplay = { value: true };
const pendingResumeMs = { value: 0 };

/** 供 App 启动恢复用：下一次装载不自动播放，并从指定进度开始 */
export function primeResume(positionMs: number): void {
  pendingAutoplay.value = false;
  pendingResumeMs.value = positionMs > 0 ? positionMs : 0;
}

export async function saveSessionNow(positionMs?: number): Promise<void> {
  const s = usePlayer.getState();
  const idx = s.queue.findIndex((x) => x.id === s.currentId);
  if (idx < 0) return;
  await window.api.saveSession({ ids: s.queue.map((x) => x.id), index: idx, positionMs: positionMs ?? s.positionMs });
}

export function PlayerEngine() {
  const current = usePlayer(selectCurrent);
  const state = usePlayer((s) => s.state);
  const lastError = usePlayer((s) => s.lastError);
  const volume = usePlayer((s) => s.volume);
  const muted = usePlayer((s) => s.muted);
  const rate = usePlayer((s) => s.rate);
  const setEngineState = usePlayer((s) => s.setEngineState);
  const setPosition = usePlayer((s) => s.setPosition);
  const setDuration = usePlayer((s) => s.setDuration);
  const reportError = usePlayer((s) => s.reportError);
  const next = usePlayer((s) => s.next);
  const show = useToast((s) => s.show);
  const videoHost = useContext(MediaHostContext);
  const elRef = useRef<HTMLMediaElement | null>(null);
  const lastSaveRef = useRef(0);

  // 对外暴露命令实现
  useEffect(() => {
    engine.bind({
      play: () => { void elRef.current?.play().catch(() => setEngineState('paused')); },
      pause: () => elRef.current?.pause(),
      seek: (ms) => {
        const el = elRef.current;
        if (!el) return;
        el.currentTime = ms / 1000;
        setPosition(ms);
      },
    });
    return () => engine.bind(null);
  }, [setEngineState, setPosition]);

  // 切歌：设置 src 并按需自动播放
  useEffect(() => {
    const el = elRef.current;
    if (!el) return;
    if (!current) {
      el.removeAttribute('src');
      el.load();
      return;
    }
    if (!current.exists) {
      // FR-6：文件已失效时清空旧元素（与 !current 分支同款清理，防错误态下旧音频继续出声）
      el.removeAttribute('src');
      el.load();
      const { skip } = reportError(`文件已不存在：${current.path}`);
      if (skip) window.setTimeout(() => next(true), 400);
      return;
    }
    el.src = toMediaUrl(current.path);
    el.load();
    setEngineState('loading');
    if (pendingAutoplay.value) void el.play().catch(() => setEngineState('paused'));
    else setEngineState('paused');
    pendingAutoplay.value = true;
    // eslint-disable-next-line react-hooks/exhaustive-deps
  }, [current?.id, current?.exists]);

  // 音量 / 静音 / 倍速
  useEffect(() => { const el = elRef.current; if (el) el.volume = volume; }, [volume]);
  useEffect(() => { const el = elRef.current; if (el) el.muted = muted; }, [muted]);
  useEffect(() => { const el = elRef.current; if (el) el.playbackRate = rate; }, [rate]);

  // 播放态 → 系统媒体控制面板
  useEffect(() => {
    if (!('mediaSession' in navigator)) return;
    const ms = navigator.mediaSession;
    ms.playbackState = state === 'playing' ? 'playing' : state === 'loading' ? 'playing' : 'paused';
  }, [state]);

  // 元数据 → 系统媒体控制面板
  useEffect(() => {
    if (!('mediaSession' in navigator) || !current) return;
    navigator.mediaSession.metadata = new MediaMetadata({
      title: current.title,
      artist: current.artist || '未知艺人',
      album: current.album || '未知专辑',
      artwork: current.coverPath ? [{ src: toMediaUrl(current.coverPath), sizes: '512x512' }] : [],
    });
  }, [current?.id, current?.title, current?.coverPath]);   // eslint-disable-line react-hooks/exhaustive-deps

  // 系统媒体控制面板的按钮
  useEffect(() => {
    if (!('mediaSession' in navigator)) return;
    const ms = navigator.mediaSession;
    const p = usePlayer.getState;
    ms.setActionHandler('play', () => engine.play());
    ms.setActionHandler('pause', () => engine.pause());
    ms.setActionHandler('previoustrack', () => p().prev());
    ms.setActionHandler('nexttrack', () => p().next(false));
    ms.setActionHandler('seekto', (d) => { if (d.seekTime != null) engine.seek(d.seekTime * 1000); });
    ms.setActionHandler('seekbackward', () => engine.seek(p().positionMs - 10_000));
    ms.setActionHandler('seekforward', () => engine.seek(p().positionMs + 30_000));
    return () => (['play', 'pause', 'previoustrack', 'nexttrack', 'seekto', 'seekbackward', 'seekforward'] as MediaSessionAction[]).forEach((a) => ms.setActionHandler(a, null));
  }, []);

  // 失败提示：统一走 Toast（整队都失败时不再追加"已跳过"文案）
  useEffect(() => {
    if (!lastError) return;
    const skip = usePlayer.getState().queue.length > 1 && usePlayer.getState().errorStreak <= usePlayer.getState().queue.length;
    show(skip ? `${lastError}，已自动跳到下一首` : lastError, 'error', 3600);
  }, [lastError, show]);

  const onLoadedMetadata = () => {
    const el = elRef.current;
    if (!el) return;
    if (Number.isFinite(el.duration)) setDuration(Math.round(el.duration * 1000));
    const resume = pendingResumeMs.value;
    if (resume > 0 && Number.isFinite(el.duration) && resume < el.duration * 1000) el.currentTime = resume / 1000;
    pendingResumeMs.value = 0;
  };

  const onTimeUpdate = () => {
    const el = elRef.current;
    if (!el || usePlayer.getState().seeking) return;
    const ms = Math.round(el.currentTime * 1000);
    setPosition(ms);
    const now = Date.now();
    if (now - lastSaveRef.current > 5000) {
      lastSaveRef.current = now;
      if (current) void window.api.recordPlay(current.id, ms);
      void saveSessionNow(ms);
    }
  };

  const onError = () => {
    if (!current) return;
    const { skip } = reportError(`无法播放「${current.title}」（格式不支持或文件损坏）`);
    if (skip) window.setTimeout(() => next(true), 400);
  };

  const isVideo = current?.type === 'video';
  const mediaEl = isVideo ? (
    <video key="video" ref={elRef as React.RefObject<HTMLVideoElement>} className="video-element" playsInline
      onLoadedMetadata={onLoadedMetadata} onTimeUpdate={onTimeUpdate} onEnded={() => next(true)} onError={onError}
      onPlay={() => setEngineState('playing')} onPause={() => { if (usePlayer.getState().state !== 'ended') setEngineState('paused'); }} />
  ) : (
    <audio key="audio" ref={elRef as React.RefObject<HTMLAudioElement>}
      onLoadedMetadata={onLoadedMetadata} onTimeUpdate={onTimeUpdate} onEnded={() => next(true)} onError={onError}
      onPlay={() => setEngineState('playing')} onPause={() => setEngineState('paused')} />
  );

  // 视频渲染进宿主节点；宿主尚未挂载时先隐藏渲染，避免启动瞬间闪一个空 video
  return isVideo && videoHost ? createPortal(mediaEl, videoHost) : <div className="media-hidden">{mediaEl}</div>;
}

// 底部控制条：封面/标题 | 播放模式 / 上一首 / 播放 / 下一首 / 倍速 | 进度 | 喜欢 / 队列 / 静音 / 音量
import { useEffect, useRef, useState } from 'react';
import { engine } from '../store/engineBridge';
import { selectCurrent, usePlayer } from '../store/usePlayer';
import { useLibrary } from '../store/useLibrary';
import { useToast } from '../store/useToast';
import { LOOP_ICON, LOOP_LABEL, RATE_PRESETS, coverUrl, placeholderStyle, timeStr } from '../lib/format';

const LOOP_ORDER = ['sequence', 'single', 'shuffle'] as const;

export function PlayerBar({ onGoPlaying, queueOpen, onToggleQueue }: {
  onGoPlaying(): void; queueOpen: boolean; onToggleQueue(): void;
}) {
  const current = usePlayer(selectCurrent);
  const state = usePlayer((s) => s.state);
  const positionMs = usePlayer((s) => s.positionMs);
  const durationMs = usePlayer((s) => s.durationMs);
  const loopMode = usePlayer((s) => s.loopMode);
  const setLoopMode = usePlayer((s) => s.setLoopMode);
  const rate = usePlayer((s) => s.rate);
  const setRate = usePlayer((s) => s.setRate);
  const volume = usePlayer((s) => s.volume);
  const setVolume = usePlayer((s) => s.setVolume);
  const muted = usePlayer((s) => s.muted);
  const toggleMute = usePlayer((s) => s.toggleMute);
  const prev = usePlayer((s) => s.prev);
  const next = usePlayer((s) => s.next);
  const toggleFavorite = useLibrary((s) => s.toggleFavorite);
  const refresh = useLibrary((s) => s.refresh);
  const show = useToast((s) => s.show);
  const currentFavorite = useLibrary((s) => (current ? !!s.items.find((m) => m.id === current.id)?.favorite : false));

  const [hoverMs, setHoverMs] = useState<number | null>(null);
  const [dragging, setDragging] = useState(false);
  const barRef = useRef<HTMLDivElement>(null);

  const cover = coverUrl(current);
  const playing = state === 'playing' || state === 'loading';
  const pct = durationMs > 0 ? Math.min(100, (positionMs / durationMs) * 100) : 0;

  // 设置项持久化
  useEffect(() => { void window.api.setSetting('loopMode', loopMode); }, [loopMode]);
  useEffect(() => { void window.api.setSetting('rate', rate); }, [rate]);
  useEffect(() => { void window.api.setSetting('volume', volume); }, [volume]);

  const cycleLoop = () => {
    const i = LOOP_ORDER.indexOf(loopMode);
    const m = LOOP_ORDER[(i + 1) % LOOP_ORDER.length];
    setLoopMode(m);
    show(`播放模式：${LOOP_LABEL[m]}`, 'info', 1200);
  };

  const onFav = async () => {
    if (!current) return;
    const fav = await toggleFavorite(current.id);
    void refresh();
    show(fav ? '已加入我喜欢' : '已从我喜欢移除', 'success', 1200);
  };

  // 进度条：拖动期间只改本地显示，松手才 seek
  const msFromEvent = (e: React.PointerEvent | React.MouseEvent) => {
    const el = barRef.current;
    if (!el || durationMs <= 0) return 0;
    const r = el.getBoundingClientRect();
    return Math.round(Math.min(1, Math.max(0, (e.clientX - r.left) / r.width)) * durationMs);
  };
  const onPointerDown = (e: React.PointerEvent<HTMLDivElement>) => {
    if (e.button !== 0) return;
    e.currentTarget.setPointerCapture(e.pointerId);
    setDragging(true);
    usePlayer.getState().setSeeking(true);
  };
  const onPointerMove = (e: React.PointerEvent<HTMLDivElement>) => {
    const ms = msFromEvent(e);
    setHoverMs(ms);
    if (dragging) usePlayer.getState().setPosition(ms);
  };
  const onPointerUp = (e: React.PointerEvent<HTMLDivElement>) => {
    if (!dragging) return;
    setDragging(false);
    usePlayer.getState().setSeeking(false);
    engine.seek(msFromEvent(e));
  };

  return (
    <footer className="player-bar">
      <div className="pb-left">
        <button type="button" className="pb-cover" style={cover ? undefined : placeholderStyle(current?.id ?? 'x')}
          onClick={onGoPlaying} aria-label="打开正在播放页" title="正在播放">
          {cover && <img src={cover} alt="" draggable={false} />}
        </button>
        <div className="pb-meta">
          <div className="pb-title">{current?.title ?? '未选择曲目'}</div>
          <div className="pb-artist">{current?.artist ?? '从媒体库选一首歌开始播放'}</div>
        </div>
      </div>

      <div className="pb-center">
        <div className="pb-buttons">
          <button type="button" className="icon-btn" onClick={cycleLoop} title={LOOP_LABEL[loopMode]} aria-label={`播放模式：${LOOP_LABEL[loopMode]}`}>{LOOP_ICON[loopMode]}</button>
          <button type="button" className="icon-btn" onClick={prev} title="上一首 (P)" aria-label="上一首">⏮</button>
          <button type="button" className="play-main" onClick={() => engine.toggle()} title={playing ? '暂停 (空格)' : '播放 (空格)'}
            aria-label={playing ? '暂停' : '播放'}>{playing ? '⏸' : '▶'}</button>
          <button type="button" className="icon-btn" onClick={() => next(false)} title="下一首 (N)" aria-label="下一首">⏭</button>
          <div className="rate-wrap">
            <button type="button" className="icon-btn rate-btn" title="播放倍速" aria-label={`倍速 ${rate}×`}>{rate}×</button>
            <div className="rate-menu" role="menu" aria-label="倍速">
              {RATE_PRESETS.map((r) => (
                <button key={r} type="button" role="menuitem" className={`menu-item${r === rate ? ' active' : ''}`} onClick={() => setRate(r)}>{r}×</button>
              ))}
            </div>
          </div>
        </div>
        <div className="pb-progress">
          <span className="time">{timeStr(positionMs)}</span>
          <div
            ref={barRef}
            className="progress"
            role="slider" tabIndex={0} aria-label="播放进度" aria-valuemin={0} aria-valuemax={durationMs} aria-valuenow={positionMs}
            onPointerDown={onPointerDown} onPointerMove={onPointerMove} onPointerUp={onPointerUp}
            onPointerLeave={() => { if (!dragging) setHoverMs(null); }}
            onKeyDown={(e) => {
              if (e.key === 'ArrowLeft') engine.seek(positionMs - 5000);
              if (e.key === 'ArrowRight') engine.seek(positionMs + 5000);
            }}
          >
            <div className="progress-fill" style={{ width: `${pct}%` }} />
            {hoverMs !== null && <div className="progress-tip" style={{ left: `${durationMs ? (hoverMs / durationMs) * 100 : 0}%` }}>{timeStr(hoverMs)}</div>}
          </div>
          <span className="time">{timeStr(durationMs)}</span>
        </div>
      </div>

      <div className="pb-right">
        <button type="button" className={`icon-btn${currentFavorite ? ' on' : ''}`}
          onClick={onFav} disabled={!current} title="喜欢当前曲目" aria-label="喜欢当前曲目">♥</button>
        <button type="button" className={`icon-btn${queueOpen ? ' on' : ''}`} onClick={onToggleQueue} title="播放队列" aria-label="播放队列" aria-pressed={queueOpen}>☰</button>
        <button type="button" className="icon-btn" onClick={toggleMute} title="静音 (M)" aria-label={muted ? '取消静音' : '静音'}>{muted ? '🔇' : '🔊'}</button>
        <input type="range" className="volume" min={0} max={100} value={Math.round((muted ? 0 : volume) * 100)}
          aria-label="音量" onChange={(e) => { if (muted) toggleMute(); setVolume(Number(e.target.value) / 100); }} />
      </div>
    </footer>
  );
}

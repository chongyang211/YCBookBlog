// 正在播放页：音频 = 封面 + 元信息 + 歌词；视频 = 画面 + 外挂字幕 + 全屏
import { useEffect, useRef, useState } from 'react';
import { findCueIndex, findLineIndex, parseSubtitle } from '@shared/lyrics';
import { parseLrc } from '@contract/lyricsParser';
import { MediaHostContext } from './PlayerEngine';
import { engine } from '../store/engineBridge';
import { selectCurrent, usePlayer } from '../store/usePlayer';
import { coverUrl, placeholderStyle, timeStr } from '../lib/format';
import { useToast } from '../store/useToast';

export function PlayingPage() {
  const current = usePlayer(selectCurrent);
  const positionMs = usePlayer((s) => s.positionMs);
  const durationMs = usePlayer((s) => s.durationMs);
  const lyrics = usePlayer((s) => s.lyrics);
  const setLyrics = usePlayer((s) => s.setLyrics);
  const setSubtitles = usePlayer((s) => s.setSubtitles);
  // 歌词解析走共享契约包（同步本地）；offset 不烘进行时间，对比位置时扣除
  const [lyricsOffset, setLyricsOffset] = useState(0);
  const subtitles = usePlayer((s) => s.subtitles);
  const show = useToast((s) => s.show);

  const videoHostRef = useRef<HTMLDivElement>(null);
  const [videoHost, setVideoHost] = useState<HTMLDivElement | null>(null);
  const [lrcFile, setLrcFile] = useState<string | null>(null);
  const lyricsRef = useRef<HTMLDivElement>(null);

  useEffect(() => { setVideoHost(videoHostRef.current); }, []);
  useEffect(() => { videoHostRef.current?.focus(); }, [current?.id]);

  // 切歌：自动匹配同名 .lrc / 内嵌歌词、同名 .srt / .vtt 字幕
  useEffect(() => {
    let cancelled = false;
    setLyrics([]);
    setSubtitles([]);
    setLrcFile(null);
    setLyricsOffset(0);
    if (!current?.exists) return;
    void window.api.getLyrics(current.path).then((text) => {
      if (cancelled || !text) return;
      const doc = parseLrc(text);
      setLyrics(doc.lines);
      setLyricsOffset(doc.offset);
    });
    void window.api.getSubtitles(current.path).then((text) => {
      if (!cancelled && text) setSubtitles(parseSubtitle(text));
    });
    return () => { cancelled = true; };
  }, [current?.id, current?.exists, setLyrics, setSubtitles]);
  // 手动指定 .lrc：getLyrics 以传入路径的 basename 找同名文件，对 .lrc 自身同样命中

  const activeIdx = lyrics.length ? findLineIndex(lyrics, positionMs - lyricsOffset) : -1;
  const cueIdx = subtitles.length ? findCueIndex(subtitles, positionMs) : -1;
  const isVideo = current?.type === 'video';
  const cover = coverUrl(current);

  // 当前歌词行滚动到中央
  useEffect(() => {
    const el = lyricsRef.current?.querySelector<HTMLElement>(`[data-idx="${activeIdx}"]`);
    if (el && lyricsRef.current) {
      const box = lyricsRef.current.getBoundingClientRect();
      const r = el.getBoundingClientRect();
      lyricsRef.current.scrollTo({ top: lyricsRef.current.scrollTop + (r.top - box.top) - box.height / 2 + r.height / 2, behavior: 'smooth' });
    }
  }, [activeIdx]);

  const toggleFullscreen = () => {
    const host = videoHostRef.current;
    if (!host) return;
    if (document.fullscreenElement) void document.exitFullscreen();
    else void host.requestFullscreen();
  };

  const pickLrc = async () => {
    const files = await window.api.pickFiles();
    if (!files.length || !current) return;
    const text = await window.api.getLyrics(files[0]).catch(() => null);
    if (text) {
      const doc = parseLrc(text);
      setLyrics(doc.lines);
      setLyricsOffset(doc.offset);
      setLrcFile(files[0]);
    } else show('无法读取该歌词文件', 'warn');
  };

  return (
    <section className="page playing-page">
      <MediaHostContext.Provider value={videoHost}>
        <div className={`stage${isVideo ? ' stage-video' : ''}`}>
          {isVideo ? (
            <div ref={videoHostRef} className="video-stage" tabIndex={-1} onDoubleClick={toggleFullscreen} role="region" aria-label="视频画面">
              <div className="video-slot" />
              {cueIdx >= 0 && <div className="subtitle-overlay" aria-live="off">{subtitles[cueIdx].text}</div>}
              <button type="button" className="btn fullscreen-btn" onClick={toggleFullscreen} aria-label="视频全屏">⛶ 全屏</button>
            </div>
          ) : (
            <div className="cover-side">
              <div className="cover-big" style={cover ? undefined : placeholderStyle(current?.id ?? 'x')}>
                {cover && <img src={cover} alt="封面" draggable={false} />}
              </div>
              <h2 className="now-title">{current?.title ?? '未选择曲目'}</h2>
              <div className="now-sub">{[current?.artist, current?.album].filter(Boolean).join(' · ') || (current ? '未知艺人' : '从媒体库选一首歌开始播放')}</div>
              <div className="now-time">{timeStr(positionMs)} / {timeStr(durationMs)}</div>
            </div>
          )}

          <div className="lyrics-side">
            <div className="lyrics-toolbar">
              <button type="button" className="btn btn-ghost btn-sm" onClick={pickLrc}>📄 手动加载 LRC</button>
              {lrcFile && <span className="hint" title={lrcFile}>已加载手动指定的歌词</span>}
              {!lrcFile && lyrics.length > 0 && <span className="hint">已自动匹配歌词</span>}
            </div>
            <div className="lyrics" ref={lyricsRef} role="list" aria-label="歌词">
              {lyrics.length === 0 ? (
                <div className="empty-state">暂无歌词 · 可把同名 .lrc 放在媒体文件旁边，或手动加载</div>
              ) : (
                lyrics.map((l, i) => (
                  <div
                    key={i}
                    role="listitem"
                    data-idx={i}
                    className={`lyric-line${i === activeIdx ? ' active' : ''}${i < activeIdx ? ' past' : ''}`}
                    onClick={() => engine.seek(l.timeMs)}
                  >
                    <span>{l.text || '♪'}</span>
                    {l.translation && <span className="lyric-translation">{l.translation}</span>}
                  </div>
                ))
              )}
            </div>
          </div>
        </div>
      </MediaHostContext.Provider>
    </section>
  );
}


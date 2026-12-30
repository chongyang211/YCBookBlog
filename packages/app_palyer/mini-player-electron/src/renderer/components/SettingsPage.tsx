// 设置页：主题 / 默认音量 / 启动恢复 / 清除数据 / 关于
import { useEffect, useState } from 'react';
import type { Settings } from '@shared/types';
import { useLibrary } from '../store/useLibrary';
import { usePlayer } from '../store/usePlayer';
import { useToast } from '../store/useToast';

type ThemeMode = Settings['theme'];

export function SettingsPage() {
  const [theme, setTheme] = useState<ThemeMode>('auto');
  const [restore, setRestore] = useState(true);
  const volume = usePlayer((s) => s.volume);
  const setVolume = usePlayer((s) => s.setVolume);
  const [ver, setVer] = useState('');
  const [count, setCount] = useState(0);
  const show = useToast((s) => s.show);
  const items = useLibrary((s) => s.items);
  const clear = useLibrary((s) => s.clear);

  useEffect(() => {
    void window.api.getSetting('theme').then(setTheme);
    void window.api.getSetting('restoreOnStart').then(setRestore);
    void window.api.getVersion().then((v) => setVer(`App ${v.app} · Electron ${v.electron} · ${v.native}`));
  }, []);
  useEffect(() => setCount(items.length), [items]);

  const applyTheme = (t: ThemeMode) => {
    setTheme(t);
    void window.api.setSetting('theme', t);
    document.documentElement.dataset.theme = t;
  };
  const applyRestore = (v: boolean) => { setRestore(v); void window.api.setSetting('restoreOnStart', v); };

  const onClear = () => {
    if (!window.confirm('确定要清空整个媒体库吗？\n（曲库 / 收藏 / 历史 / 队列 / 设置都会删除，不会删除磁盘上的媒体文件）')) return;
    usePlayer.getState().clearQueue();
    void clear().then(() => show('媒体库已清空', 'success'));
  };

  return (
    <section className="page settings-page">
      <h1 className="page-title">设置</h1>

      <div className="card">
        <h3>外观</h3>
        <div className="segmented" role="radiogroup" aria-label="主题">
          {([['auto', '🖥 跟随系统'], ['light', '☀ 浅色'], ['dark', '🌙 深色']] as [ThemeMode, string][]).map(([id, label]) => (
            <button key={id} type="button" role="radio" aria-checked={theme === id}
              className={`seg${theme === id ? ' active' : ''}`} onClick={() => applyTheme(id)}>{label}</button>
          ))}
        </div>
      </div>

      <div className="card">
        <h3>播放</h3>
        <label className="setting-row">
          <span>默认音量</span>
          <input type="range" min={0} max={100} value={Math.round(volume * 100)} aria-label="默认音量"
            onChange={(e) => setVolume(Number(e.target.value) / 100)} />
          <span className="num">{Math.round(volume * 100)}%</span>
        </label>
        <label className="setting-row">
          <span>启动时恢复上次播放队列与进度</span>
          <input type="checkbox" checked={restore} onChange={(e) => applyRestore(e.target.checked)} />
        </label>
      </div>

      <div className="card">
        <h3>媒体库</h3>
        <div className="setting-row">
          <span>曲目 {count} · 数据保存在 <code>userData/library</code>（yc_kv）</span>
          <button type="button" className="btn btn-danger" onClick={onClear}>清空媒体库</button>
        </div>
      </div>

      <div className="card">
        <h3>关于</h3>
        <div className="about-line">MiniPlayer · Electron 桌面端</div>
        <div className="about-line hint">{ver}</div>
        <div className="about-line hint">媒体由 Chromium 播放，标签 / 歌词 / 持久化 / 日志由 yc_common 提供</div>
      </div>
    </section>
  );
}

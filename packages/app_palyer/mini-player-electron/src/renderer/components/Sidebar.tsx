// 左侧导航：媒体库 / 正在播放 / 设置
import { useEffect, useState } from 'react';

export type Page = 'library' | 'playing' | 'settings';

const NAV: { id: Page; icon: string; label: string }[] = [
  { id: 'library', icon: '♪', label: '媒体库' },
  { id: 'playing', icon: '▶', label: '正在播放' },
  { id: 'settings', icon: '⚙', label: '设置' },
];

export function Sidebar({ page, onNavigate }: { page: Page; onNavigate: (p: Page) => void }) {
  const [ver, setVer] = useState('');
  useEffect(() => {
    window.api.getVersion().then((v) => setVer(`${v.native}`)).catch(() => setVer('native unavailable'));
  }, []);
  return (
    <nav className="sidebar" aria-label="主导航">
      <div className="logo">● MiniPlayer</div>
      {NAV.map((n) => (
        <button
          key={n.id}
          type="button"
          className={`nav-item${page === n.id ? ' selected' : ''}`}
          aria-current={page === n.id ? 'page' : undefined}
          onClick={() => onNavigate(n.id)}
        >
          <span className="nav-icon" aria-hidden="true">{n.icon}</span>{n.label}
        </button>
      ))}
      <div className="sidebar-spacer" />
      <div className="sidebar-foot" title={ver}>{ver}</div>
    </nav>
  );
}

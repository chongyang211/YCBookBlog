// 播放队列面板：查看 / 跳播 / 拖动排序 / 移除 / 清空
import { useState } from 'react';
import { usePlayer } from '../store/usePlayer';
import { engine } from '../store/engineBridge';

export function QueuePanel({ onClose }: { onClose: () => void }) {
  const queue = usePlayer((s) => s.queue);
  const currentId = usePlayer((s) => s.currentId);
  const jumpTo = usePlayer((s) => s.jumpTo);
  const remove = usePlayer((s) => s.remove);
  const move = usePlayer((s) => s.move);
  const clearQueue = usePlayer((s) => s.clearQueue);
  const [dragIdx, setDragIdx] = useState<number | null>(null);

  const onDrop = (to: number) => {
    if (dragIdx === null || dragIdx === to) { setDragIdx(null); return; }
    move(dragIdx, to);
    setDragIdx(null);
  };

  return (
    <aside className="queue-panel" aria-label="播放队列">
      <header className="queue-head">
        <span>播放队列 · {queue.length} 首</span>
        <div>
          <button type="button" className="btn btn-sm btn-ghost" onClick={clearQueue} disabled={!queue.length}>清空</button>
          <button type="button" className="btn btn-sm btn-ghost" onClick={onClose} aria-label="关闭队列面板">✕</button>
        </div>
      </header>
      <div className="queue-list" role="list">
        {queue.length === 0 && <div className="empty-state">队列为空</div>}
        {queue.map((m, i) => (
          <div
            key={m.id}
            role="listitem"
            className={`queue-row${m.id === currentId ? ' current' : ''}`}
            draggable
            onDragStart={() => setDragIdx(i)}
            onDragOver={(e) => e.preventDefault()}
            onDrop={() => onDrop(i)}
            onDoubleClick={() => { jumpTo(m.id); engine.play(); }}
            title={m.path}
          >
            <span className="queue-no">{m.id === currentId ? '▶' : i + 1}</span>
            <span className="queue-title">{m.title}</span>
            <button type="button" className="icon-btn" onClick={() => remove(m.id)} aria-label={`移除 ${m.title}`}>✕</button>
          </div>
        ))}
      </div>
    </aside>
  );
}


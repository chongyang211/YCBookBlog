// 全局 Toast：顶部中央，自动消失
import { useToast } from '../store/useToast';

export function ToastHost() {
  const toasts = useToast((s) => s.toasts);
  return (
    <div className="toast-host" role="status" aria-live="polite">
      {toasts.map((t) => (
        <div key={t.id} className={`toast toast-${t.kind}`}>{t.text}</div>
      ))}
    </div>
  );
}

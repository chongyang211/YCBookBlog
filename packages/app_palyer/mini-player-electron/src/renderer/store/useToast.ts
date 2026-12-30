// 全局 Toast：统一反馈（文件不存在、格式不支持、导入结果、权限失败…）
import { create } from 'zustand';

export type ToastKind = 'info' | 'success' | 'warn' | 'error';
export interface Toast { id: number; text: string; kind: ToastKind }

interface ToastStore {
  toasts: Toast[];
  show(text: string, kind?: ToastKind, ms?: number): void;
  dismiss(id: number): void;
}

let seq = 0;

export const useToast = create<ToastStore>((set, get) => ({
  toasts: [],
  show: (text, kind = 'info', ms = 2800) => {
    const id = ++seq;
    set((s) => ({ toasts: [...s.toasts.slice(-3), { id, text, kind }] }));
    window.setTimeout(() => get().dismiss(id), ms);
  },
  dismiss: (id) => set((s) => ({ toasts: s.toasts.filter((t) => t.id !== id) })),
}));

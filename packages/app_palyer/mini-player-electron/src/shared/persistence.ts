// 会话（队列 + 当前曲 + 进度）的序列化与还原，纯函数便于测试
import type { Session } from './types';

export interface SessionLike {
  ids: string[];
  index: number;
  positionMs: number;
}

const MAX_QUEUE = 5000;

/** 规整会话：去重 id、剔除非法下标、进度钳到非负。无法还原返回 null */
export function normalizeSession(raw: unknown): Session | null {
  if (!raw || typeof raw !== 'object') return null;
  const r = raw as Partial<SessionLike>;
  if (!Array.isArray(r.ids)) return null;
  const seen = new Set<string>();
  const ids: string[] = [];
  for (const v of r.ids) {
    if (typeof v !== 'string' || !v || seen.has(v)) continue;
    seen.add(v);
    ids.push(v);
    if (ids.length >= MAX_QUEUE) break;
  }
  if (ids.length === 0) return null;
  let index = typeof r.index === 'number' && Number.isInteger(r.index) ? r.index : 0;
  if (index < 0) index = 0;
  if (index >= ids.length) index = ids.length - 1;
  const positionMs = typeof r.positionMs === 'number' && r.positionMs > 0 ? Math.floor(r.positionMs) : 0;
  return { ids, index, positionMs };
}

/** 还原时跳过已不存在的条目，并同步修正当前曲下标。全部失效返回 null */
export function restoreSession(session: Session, exists: (id: string) => boolean): { ids: string[]; index: number; positionMs: number } | null {
  const ids: string[] = [];
  let index = session.index;
  for (let i = 0; i < session.ids.length; ++i) {
    if (exists(session.ids[i])) {
      ids.push(session.ids[i]);
      continue;
    }
    if (i < index) --index;
  }
  if (ids.length === 0) return null;
  index = Math.min(index, ids.length - 1);
  return { ids, index, positionMs: session.positionMs };
}

export function serializeSession(session: Session): string {
  return JSON.stringify(session);
}

export function parseSession(text: string | null | undefined): Session | null {
  if (!text) return null;
  try {
    return normalizeSession(JSON.parse(text));
  } catch {
    return null;
  }
}

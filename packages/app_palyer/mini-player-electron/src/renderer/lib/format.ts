// 渲染层小工具：时间格式化、封面地址、按 id 生成稳定的占位色

import type { MediaItem } from '@shared/types';
import { toMediaUrl } from '@shared/mediaUrl';

export function timeStr(ms: number): string {
  if (!Number.isFinite(ms) || ms < 0) ms = 0;
  const s = Math.floor(ms / 1000);
  const h = Math.floor(s / 3600);
  const m = Math.floor((s % 3600) / 60);
  const sec = s % 60;
  const two = (n: number) => String(n).padStart(2, '0');
  return h > 0 ? `${h}:${two(m)}:${two(sec)}` : `${m}:${two(sec)}`;
}

/** 封面地址：有缓存封面走 media://，否则 null（由占位色块兜底） */
export function coverUrl(item: MediaItem | undefined): string | null {
  return item?.coverPath ? toMediaUrl(item.coverPath) : null;
}

/** 由 id 生成稳定的 HSL 色相，用于无封面时的渐变占位 */
export function hueOf(id: string): number {
  let h = 0;
  for (let i = 0; i < id.length; ++i) h = (h * 31 + id.charCodeAt(i)) >>> 0;
  return h % 360;
}

export function placeholderStyle(id: string): React.CSSProperties {
  const h = hueOf(id);
  return { background: `linear-gradient(135deg, hsl(${h} 70% 55%), hsl(${(h + 40) % 360} 70% 40%))` };
}

export const RATE_PRESETS = [0.5, 0.75, 1, 1.25, 1.5, 2] as const;

export const LOOP_LABEL: Record<string, string> = { sequence: '顺序循环', single: '单曲循环', shuffle: '随机播放' };
export const LOOP_ICON: Record<string, string> = { sequence: '🔁', single: '🔂', shuffle: '🔀' };

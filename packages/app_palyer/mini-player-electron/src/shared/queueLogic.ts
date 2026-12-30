// 队列推进的纯函数（与 Web 的 queueLogic.ts、Qt 的 QueueLogic 同构）
import type { LoopMode } from './types';

/** 决定"下一首"的下标；返回 -1 表示队列非法 */
export function pickNextIndex(size: number, currentIndex: number, mode: LoopMode, autoAdvance: boolean): number {
  if (size <= 0 || currentIndex < 0 || currentIndex >= size) return -1;
  if (autoAdvance && mode === 'single') return currentIndex;
  if (mode === 'shuffle') {
    if (size === 1) return 0;
    const r = Math.floor(Math.random() * (size - 1));
    return r >= currentIndex ? r + 1 : r;
  }
  return (currentIndex + 1) % size;
}

export function pickPrevIndex(size: number, currentIndex: number): number {
  if (size <= 0 || currentIndex < 0 || currentIndex >= size) return -1;
  return (currentIndex - 1 + size) % size;
}

/** 移除 removed 后当前曲应落到哪里；返回 -1 表示队列已空 */
export function pickAfterRemove(sizeBefore: number, removedIndex: number, currentIndex: number): number {
  if (sizeBefore <= 1) return -1;
  if (removedIndex < currentIndex) return currentIndex - 1;
  if (removedIndex > currentIndex) return currentIndex;
  const sizeAfter = sizeBefore - 1;
  return removedIndex < sizeAfter ? removedIndex : sizeAfter - 1;
}

/** 把 from 移到 to（按移动后的位置计）；越界或原地移动返回原数组 */
export function moved<T>(queue: readonly T[], from: number, to: number): T[] {
  if (from < 0 || to < 0 || from >= queue.length || to >= queue.length || from === to) return [...queue];
  const out = [...queue];
  out.splice(to, 0, ...out.splice(from, 1));
  return out;
}

/** 按稳定 id 找下标 */
export function indexOfId<T extends { id: string }>(queue: readonly T[], id: string | undefined): number {
  if (!id) return -1;
  return queue.findIndex((x) => x.id === id);
}

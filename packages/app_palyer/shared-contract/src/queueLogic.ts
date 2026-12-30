// 队列推进的纯决策逻辑：以 Electron 版（5 函数、pickAfterRemove 3 参）为基础统一，
// pickNextIndex 追加可选 rand 注入（Web 现有能力，便于测试）。不依赖 DOM / Node。
//
// 口径约定（2026-12-30 Phase 0 拍板）：
//   - 非法下标（空队列 / currentIndex 越界）一律返回 -1（原 Web 版返回 0，已统一为多数派语义；
//     调用方拿到 -1 应视为"无有效下一首"直接忽略，不得用作数组下标）

import type { LoopMode } from './types';

/**
 * "下一首"的下标。
 *   - 自动续播（一曲播完）且单曲循环：重放当前
 *   - 随机：取一个不同于当前的下标（队列只有一项时就是它自己）；
 *     在 [0, length-1) 取值后跳过当前下标，保证每个其他项概率相同
 *   - 其余（顺序 / 手动切歌）：下一个，到尾回到开头
 * 队列为空或 currentIndex 越界返回 -1。rand 可注入以便测试（返回 [0, 1)）。
 */
export function pickNextIndex(
  length: number,
  currentIndex: number,
  mode: LoopMode,
  auto: boolean,
  rand: () => number = Math.random,
): number {
  if (length <= 0) return -1;
  if (currentIndex < 0 || currentIndex >= length) return -1;
  if (auto && mode === 'single') return currentIndex;
  if (mode === 'random') {
    if (length === 1) return 0;
    const r = Math.floor(rand() * (length - 1));
    return r >= currentIndex ? r + 1 : r;
  }
  return (currentIndex + 1) % length;
}

/** "上一首"的下标（按列表顺序倒退，到头回到末尾）。队列为空或越界返回 -1 */
export function pickPrevIndex(length: number, currentIndex: number): number {
  if (length <= 0 || currentIndex < 0 || currentIndex >= length) return -1;
  return (currentIndex - 1 + length) % length;
}

/**
 * 从队列移除 removedIndex 后，接替播放的下标。
 *   - 移除的是当前曲之前的项：当前下标前移一位
 *   - 移除的是当前曲之后的项：当前下标不变
 *   - 移除的恰是当前曲：落到原位置上的下一首，已是末尾则落到新的末尾
 * 队列空了返回 -1。
 */
export function pickAfterRemove(lengthBefore: number, removedIndex: number, currentIndex: number): number {
  if (lengthBefore <= 1) return -1;
  if (removedIndex < currentIndex) return currentIndex - 1;
  if (removedIndex > currentIndex) return currentIndex;
  const lengthAfter = lengthBefore - 1;
  return removedIndex < lengthAfter ? removedIndex : lengthAfter - 1;
}

/** 把 from 移到 to（按移动后的位置计）；越界或原地移动返回原队列的浅拷贝 */
export function moved<T>(queue: readonly T[], from: number, to: number): T[] {
  if (from < 0 || to < 0 || from >= queue.length || to >= queue.length || from === to) return [...queue];
  const out = [...queue];
  out.splice(to, 0, ...out.splice(from, 1));
  return out;
}

/** 按稳定 id 找下标；id 为空或不存在返回 -1 */
export function indexOfId<T extends { id: string }>(queue: readonly T[], id: string | undefined): number {
  if (!id) return -1;
  return queue.findIndex((x) => x.id === id);
}

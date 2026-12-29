// 队列的纯决策逻辑：从 playerService 抽出，不依赖 DOM / Pinia，便于单测。
// 架构篇 §1.5 的上一首 / 下一首决策树在这里落地。

import type { LoopMode } from '@/types'

/**
 * 下一首的下标。
 *   - 自动续播（一曲播完）且单曲循环：重放当前
 *   - 随机：取一个不同于当前的下标（队列只有一项时就是它自己）
 *   - 其余（顺序 / 手动切歌）：下一个，到尾回到开头
 * 队列为空返回 -1；当前不在队列里返回 0。
 * rand 可注入以便测试（返回 [0, 1)）。
 */
export function pickNextIndex(
  length: number,
  currentIndex: number,
  mode: LoopMode,
  auto: boolean,
  rand: () => number = Math.random,
): number {
  if (length <= 0) return -1
  if (currentIndex < 0 || currentIndex >= length) return 0
  if (auto && mode === 'single') return currentIndex
  if (mode === 'random') {
    if (length === 1) return 0
    // 在 [0, length-1) 取值后跳过当前下标，保证每个其他项概率相同
    const r = Math.floor(rand() * (length - 1))
    return r >= currentIndex ? r + 1 : r
  }
  return (currentIndex + 1) % length
}

/** 上一首的下标（按列表顺序倒退，到头回到末尾）。队列为空返回 -1 */
export function pickPrevIndex(length: number, currentIndex: number): number {
  if (length <= 0) return -1
  if (currentIndex < 0 || currentIndex >= length) return 0
  return (currentIndex - 1 + length) % length
}

/**
 * 从队列移除 removedIndex 后，接替播放的下标。
 * 移除的是最后一项时回到新的末尾；队列空了返回 -1。
 */
export function pickAfterRemove(lengthBefore: number, removedIndex: number): number {
  const lengthAfter = lengthBefore - 1
  if (lengthAfter <= 0) return -1
  return Math.min(removedIndex, lengthAfter - 1)
}

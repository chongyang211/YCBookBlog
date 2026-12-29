import { describe, it, expect } from 'vitest'
import { pickNextIndex, pickPrevIndex, pickAfterRemove } from '@/service/queueLogic'

const always = (v: number) => () => v

describe('pickNextIndex', () => {
  it('顺序模式：到尾回到开头', () => {
    expect(pickNextIndex(3, 0, 'order', false)).toBe(0 + 1)
    expect(pickNextIndex(3, 2, 'order', false)).toBe(0)
  })

  it('顺序模式：自动续播与手动切歌行为一致', () => {
    expect(pickNextIndex(3, 1, 'order', true)).toBe(2)
  })

  it('单曲循环：只在自动续播时重放当前，手动切歌仍前进', () => {
    expect(pickNextIndex(3, 1, 'single', true)).toBe(1)
    expect(pickNextIndex(3, 1, 'single', false)).toBe(2)
  })

  it('随机模式：永远不返回当前下标', () => {
    for (let r = 0; r < 1; r += 0.05) {
      const idx = pickNextIndex(4, 1, 'random', false, always(r))
      expect(idx).not.toBe(1)
      expect(idx).toBeGreaterThanOrEqual(0)
      expect(idx).toBeLessThan(4)
    }
  })

  it('随机模式：队列只有一项时返回自己', () => {
    expect(pickNextIndex(1, 0, 'random', false, always(0.9))).toBe(0)
  })

  it('随机模式：每个非当前项都可能被选中', () => {
    const seen = new Set<number>()
    for (let i = 0; i < 50; i++) seen.add(pickNextIndex(3, 0, 'random', false, always(i / 50)))
    expect(seen).toEqual(new Set([1, 2]))
  })

  it('边界：空队列 -1，当前不在队列中返回 0', () => {
    expect(pickNextIndex(0, 0, 'order', false)).toBe(-1)
    expect(pickNextIndex(3, -1, 'order', false)).toBe(0)
    expect(pickNextIndex(3, 7, 'random', false)).toBe(0)
  })
})

describe('pickPrevIndex', () => {
  it('到头回到末尾', () => {
    expect(pickPrevIndex(3, 0)).toBe(2)
    expect(pickPrevIndex(3, 2)).toBe(1)
  })

  it('空队列 -1', () => {
    expect(pickPrevIndex(0, 0)).toBe(-1)
  })
})

describe('pickAfterRemove', () => {
  it('移除中间项：后一项补位', () => {
    expect(pickAfterRemove(3, 1)).toBe(1)
  })

  it('移除最后一项：回到新的末尾', () => {
    expect(pickAfterRemove(3, 2)).toBe(1)
  })

  it('移除唯一一项：队列空了', () => {
    expect(pickAfterRemove(1, 0)).toBe(-1)
  })
})

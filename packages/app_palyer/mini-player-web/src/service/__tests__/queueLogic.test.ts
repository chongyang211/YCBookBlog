// 回归冒烟：完整断言已随共享契约包（shared-contract/src/__tests__/queueLogic.test.ts），
// 这里只验证 @/service/queueLogic 的 re-export 通路与两端统一后的关键口径
// （2026-12-30 拍板：非法下标一律 -1；pickAfterRemove 3 参 Electron 口径）。
import { describe, it, expect } from 'vitest'
import { pickNextIndex, pickPrevIndex, pickAfterRemove, moved, indexOfId } from '@/service/queueLogic'

describe('queueLogic re-export 冒烟（共享契约包）', () => {
  it('顺序 / 单曲 / 随机基本行为', () => {
    expect(pickNextIndex(3, 0, 'order', false)).toBe(1)
    expect(pickNextIndex(3, 1, 'single', true)).toBe(1)
    expect(pickNextIndex(1, 0, 'random', false, () => 0.9)).toBe(0)
    expect(pickPrevIndex(3, 0)).toBe(2)
  })

  it('统一口径：非法下标 -1（原 Web 版越界返回 0，已统一）', () => {
    expect(pickNextIndex(3, 7, 'order', false)).toBe(-1)
    expect(pickNextIndex(3, -1, 'order', false)).toBe(-1)
    expect(pickNextIndex(0, 0, 'order', false)).toBe(-1)
    expect(pickPrevIndex(0, 0)).toBe(-1)
  })

  it('3 参 pickAfterRemove：移除当前曲落到下一首，队列空返回 -1', () => {
    expect(pickAfterRemove(3, 1, 1)).toBe(1)
    expect(pickAfterRemove(1, 0, 0)).toBe(-1)
  })

  it('moved / indexOfId 通路', () => {
    expect(moved(['a', 'b'], 0, 1)).toEqual(['b', 'a'])
    expect(indexOfId([{ id: 'x' }], 'x')).toBe(0)
  })
})

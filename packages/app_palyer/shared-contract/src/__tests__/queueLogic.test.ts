import { describe, expect, it } from 'vitest';
import { indexOfId, moved, pickAfterRemove, pickNextIndex, pickPrevIndex } from '../queueLogic';

describe('pickNextIndex', () => {
  it('顺序模式：到尾回到开头，自动续播与手动切歌行为一致', () => {
    expect(pickNextIndex(3, 0, 'order', false)).toBe(1);
    expect(pickNextIndex(3, 2, 'order', false)).toBe(0);
    expect(pickNextIndex(3, 1, 'order', true)).toBe(2);
  });

  it('单曲循环：只在自动续播时重放当前，手动切歌仍前进', () => {
    expect(pickNextIndex(3, 1, 'single', true)).toBe(1);
    expect(pickNextIndex(3, 1, 'single', false)).toBe(2);
  });

  it('随机模式：永远不返回当前下标，且 rand 注入生效', () => {
    const always = (v: number) => () => v;
    for (let r = 0; r < 1; r += 0.05) {
      const idx = pickNextIndex(4, 1, 'random', false, always(r));
      expect(idx).not.toBe(1);
      expect(idx).toBeGreaterThanOrEqual(0);
      expect(idx).toBeLessThan(4);
    }
    expect(pickNextIndex(1, 0, 'random', false, always(0.9))).toBe(0);
    const seen = new Set<number>();
    for (let i = 0; i < 50; i++) seen.add(pickNextIndex(3, 0, 'random', false, always(i / 50)));
    expect(seen).toEqual(new Set([1, 2]));
  });

  it('口径统一：非法下标一律 -1（原 Web 版返回 0，2026-12-30 拍板改为多数派 -1）', () => {
    expect(pickNextIndex(0, 0, 'order', false)).toBe(-1);
    expect(pickNextIndex(3, -1, 'order', false)).toBe(-1);
    expect(pickNextIndex(3, 3, 'order', false)).toBe(-1);
    expect(pickNextIndex(3, 7, 'random', false)).toBe(-1);
    expect(pickPrevIndex(3, -1)).toBe(-1);
    expect(pickPrevIndex(0, 0)).toBe(-1);
  });
});

describe('pickPrevIndex', () => {
  it('到头回到末尾', () => {
    expect(pickPrevIndex(3, 0)).toBe(2);
    expect(pickPrevIndex(3, 2)).toBe(1);
  });
});

describe('pickAfterRemove（3 参 Electron 口径）', () => {
  it('移除当前曲之前的条目：当前下标前移', () => {
    expect(pickAfterRemove(3, 0, 2)).toBe(1);
  });
  it('移除当前曲之后的条目：当前下标不变', () => {
    expect(pickAfterRemove(3, 2, 0)).toBe(0);
  });
  it('移除当前曲：落到原位置上的下一首，已是末尾则落到新的末尾', () => {
    expect(pickAfterRemove(3, 1, 1)).toBe(1);
    expect(pickAfterRemove(2, 1, 1)).toBe(0);
  });
  it('边界：队列仅剩 1 首再删返回 -1', () => {
    expect(pickAfterRemove(1, 0, 0)).toBe(-1);
  });
});

describe('moved / indexOfId', () => {
  it('moved 把 from 移到 to（按移动后位置计），越界与原地移动返回浅拷贝', () => {
    const q = ['a', 'b', 'c'];
    expect(moved(q, 0, 2)).toEqual(['b', 'c', 'a']);
    expect(moved(q, 1, 1)).toEqual(q);
    expect(moved(q, -1, 0)).toEqual(q);
    expect(moved(q, 0, 3)).toEqual(q);
    expect(moved(q, 0, 2)).not.toBe(q);
  });
  it('indexOfId 按稳定 id 找下标，空 id / 未命中返回 -1', () => {
    const q = [{ id: 'a' }, { id: 'b' }];
    expect(indexOfId(q, 'b')).toBe(1);
    expect(indexOfId(q, undefined)).toBe(-1);
    expect(indexOfId(q, 'z')).toBe(-1);
  });
});

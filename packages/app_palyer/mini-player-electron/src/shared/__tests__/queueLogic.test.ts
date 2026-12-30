import { describe, expect, it } from 'vitest';
import { indexOfId, moved, pickAfterRemove, pickNextIndex, pickPrevIndex } from '../queueLogic';

describe('pickNextIndex', () => {
  it('顺序模式到末尾回到开头，自动切歌也一样', () => {
    expect(pickNextIndex(3, 0, 'sequence', false)).toBe(1);
    expect(pickNextIndex(3, 2, 'sequence', false)).toBe(0);
    expect(pickNextIndex(3, 2, 'sequence', true)).toBe(0);
  });
  it('单曲循环只在自动切歌时停在原曲', () => {
    expect(pickNextIndex(3, 1, 'single', true)).toBe(1);
    expect(pickNextIndex(3, 1, 'single', false)).toBe(2);
  });
  it('随机模式不会抽到当前曲', () => {
    for (let i = 0; i < 50; ++i) expect(pickNextIndex(2, 0, 'shuffle', false)).toBe(1);
    expect(pickNextIndex(1, 0, 'shuffle', false)).toBe(0);
  });
  it('非法输入返回 -1', () => {
    expect(pickNextIndex(0, -1, 'sequence', false)).toBe(-1);
    expect(pickNextIndex(3, 3, 'sequence', false)).toBe(-1);
    expect(pickPrevIndex(3, -1)).toBe(-1);
  });
});

describe('pickPrevIndex', () => {
  it('到开头回到末尾', () => {
    expect(pickPrevIndex(3, 0)).toBe(2);
    expect(pickPrevIndex(3, 2)).toBe(1);
  });
});

describe('pickAfterRemove', () => {
  it('移除当前曲之前的条目：当前下标前移', () => {
    expect(pickAfterRemove(3, 0, 2)).toBe(1);
  });
  it('移除当前曲之后的条目：当前下标不变', () => {
    expect(pickAfterRemove(3, 2, 0)).toBe(0);
  });
  it('移除当前曲：落到原位置上的下一首，已是末尾则落到新的末尾；队列空了返回 -1', () => {
    expect(pickAfterRemove(3, 1, 1)).toBe(1);
    expect(pickAfterRemove(3, 2, 2)).toBe(1);
    expect(pickAfterRemove(1, 0, 0)).toBe(-1);
  });
});

describe('moved / indexOfId', () => {
  const q = [{ id: 'a' }, { id: 'b' }, { id: 'c' }];
  it('重排且不改原数组', () => {
    const r = moved(q, 2, 0);
    expect(r.map((x) => x.id)).toEqual(['c', 'a', 'b']);
    expect(q.map((x) => x.id)).toEqual(['a', 'b', 'c']);
    expect(moved(q, 0, 2).map((x) => x.id)).toEqual(['b', 'c', 'a']);
  });
  it('越界或原地移动返回副本', () => {
    expect(moved(q, 0, 9)).toEqual(q);
    expect(moved(q, 1, 1)).toEqual(q);
  });
  it('按 id 找下标', () => {
    expect(indexOfId(q, 'b')).toBe(1);
    expect(indexOfId(q, 'zz')).toBe(-1);
    expect(indexOfId(q, undefined)).toBe(-1);
  });
});

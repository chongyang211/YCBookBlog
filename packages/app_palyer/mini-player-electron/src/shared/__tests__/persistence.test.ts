import { describe, expect, it } from 'vitest';
import {
  normalizeLoopMode, normalizeSession, parseSession, restoreSession, serializeSession } from '../persistence';

describe('session 序列化', () => {
  it('round-trip 保持队列、下标与进度', () => {
    const s = { ids: ['a', 'b', 'c'], index: 2, positionMs: 42000 };
    expect(parseSession(serializeSession(s))).toEqual(s);
  });
  it('去重、剔除非字符串、钳制非法下标与非正进度', () => {
    expect(normalizeSession({ ids: ['a', 1, '', 'a', 'b'], index: 99, positionMs: -5 })).toEqual({ ids: ['a', 'b'], index: 1, positionMs: 0 });
    expect(normalizeSession({ ids: [], index: 0, positionMs: 0 })).toBeNull();
  });
  it('坏数据返回 null', () => {
    expect(parseSession('not json')).toBeNull();
    expect(parseSession(null)).toBeNull();
    expect(parseSession('{"ids":"x"}')).toBeNull();
  });
});

describe('restoreSession', () => {
  it('跳过不存在的条目并修正当前下标', () => {
    const r = restoreSession({ ids: ['gone', 'r1', 'r2'], index: 2, positionMs: 1000 }, (id) => id !== 'gone');
    expect(r).toEqual({ ids: ['r1', 'r2'], index: 1, positionMs: 1000 });
  });
  it('当前曲本身失效时落到最近的存活条目', () => {
    const r = restoreSession({ ids: ['r1', 'gone', 'r2'], index: 1, positionMs: 0 }, (id) => id !== 'gone');
    expect(r).toEqual({ ids: ['r1', 'r2'], index: 1, positionMs: 0 });
  });
  it('全部失效返回 null', () => {
    expect(restoreSession({ ids: ['x'], index: 0, positionMs: 0 }, () => false)).toBeNull();
  });
});

describe('normalizeLoopMode（LoopMode 旧持久化值兼容）', () => {
  it('旧 Electron 口径映射为新统一口径', () => {
    expect(normalizeLoopMode('sequence')).toBe('order');
    expect(normalizeLoopMode('shuffle')).toBe('random');
  });
  it('新值与缺省原样通过', () => {
    expect(normalizeLoopMode('order')).toBe('order');
    expect(normalizeLoopMode('single')).toBe('single');
    expect(normalizeLoopMode('random')).toBe('random');
    expect(normalizeLoopMode('garbage')).toBe('garbage');
  });
});

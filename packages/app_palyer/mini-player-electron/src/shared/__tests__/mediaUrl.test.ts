import { describe, expect, it } from 'vitest';
import { fromMediaUrl, parseRange, toMediaUrl } from '../mediaUrl';

describe('media:// URL', () => {
  it('中文、空格、# 、% 等路径 round-trip 不变', () => {
    for (const p of ['/Users/x/我的 歌曲 #1.mp3', 'C:\\Music\\a%b (2).flac', '/tmp/a.mp3']) {
      expect(fromMediaUrl(toMediaUrl(p))).toBe(p);
    }
    expect(toMediaUrl('/tmp/a b.mp3')).toBe('media://file/%2Ftmp%2Fa%20b.mp3');
  });
  it('非本协议返回 null', () => {
    expect(fromMediaUrl('file:///tmp/a.mp3')).toBeNull();
    expect(fromMediaUrl('media://other/x')).toBeNull();
  });
});

describe('parseRange', () => {
  it('普通区间 / 开区间 / 后缀区间', () => {
    expect(parseRange('bytes=0-99', 1000)).toEqual([0, 99]);
    expect(parseRange('bytes=500-', 1000)).toEqual([500, 999]);
    expect(parseRange('bytes=-100', 1000)).toEqual([900, 999]);
    expect(parseRange('bytes=900-5000', 1000)).toEqual([900, 999]);
  });
  it('无 Range、畸形、起点越界返回 null', () => {
    expect(parseRange(null, 1000)).toBeNull();
    expect(parseRange('bytes=-', 1000)).toBeNull();
    expect(parseRange('bytes=1000-', 1000)).toBeNull();
    expect(parseRange('items=0-1', 1000)).toBeNull();
  });
});

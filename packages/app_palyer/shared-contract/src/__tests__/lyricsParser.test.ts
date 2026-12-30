import { describe, expect, it } from 'vitest';
import { findLineIndex, parseLrc } from '../lyricsParser';

describe('parseLrc 基础回归（迁移自 Web subtitleParser.test.ts）', () => {
  const lrc = parseLrc('[ti:歌名]\n[00:01.00]第一行\n[00:02.50][00:05.00]重复\n[00:03.00]第三行\n');

  it('解析元信息、多时间戳与毫秒（字段 timeMs）', () => {
    expect(lrc.meta.ti).toBe('歌名');
    expect(lrc.lines.map((l) => l.timeMs)).toEqual([1000, 2500, 3000, 5000]);
    expect(lrc.lines[1].text).toBe('重复');
  });

  it('findLineIndex 返回最后一行 timeMs <= 位置的行，之前返回 -1', () => {
    expect(findLineIndex(lrc.lines, 0)).toBe(-1);
    expect(findLineIndex(lrc.lines, 999)).toBe(-1);
    expect(findLineIndex(lrc.lines, 1000)).toBe(0);
    expect(findLineIndex(lrc.lines, 2600)).toBe(1);
    expect(findLineIndex(lrc.lines, 5001)).toBe(3);
  });
});

describe('双语歌词（对齐 native media/lrc.cpp 规则）', () => {
  it('同一时间戳的连续行合并为原文 + translation', () => {
    const doc = parseLrc('[00:01.00]Hello\n[00:01.00]你好\n[00:02.00]Bye\n');
    expect(doc.lines).toEqual([
      { timeMs: 1000, text: 'Hello', translation: '你好' },
      { timeMs: 2000, text: 'Bye' },
    ]);
  });

  it('三行同时间戳只取第一条非空译文；原文译文全空的组丢弃', () => {
    const doc = parseLrc('[00:01.00]A\n[00:01.00]B\n[00:01.00]C\n[00:02.00]\n');
    expect(doc.lines).toEqual([{ timeMs: 1000, text: 'A', translation: 'B' }]);
  });

  it('首行为空、次行有内容：保留为 translation（native 行为）', () => {
    const doc = parseLrc('[00:01.00]\n[00:01.00]你好\n');
    expect(doc.lines).toEqual([{ timeMs: 1000, text: '', translation: '你好' }]);
  });
});

describe('offset 与鲁棒性', () => {
  it('offset 进 doc 不烘进行时间；负值也支持', () => {
    const doc = parseLrc('[offset:+500]\n[00:01.00]A\n');
    expect(doc.offset).toBe(500);
    expect(doc.lines[0].timeMs).toBe(1000);
    const neg = parseLrc('[offset:-250]\n[00:01.00]A\n');
    expect(neg.offset).toBe(-250);
  });

  it('空文本 / 无时间戳行 / 空串输入被安全跳过', () => {
    expect(parseLrc('')).toEqual({ lines: [], meta: {}, offset: 0 });
    expect(parseLrc('\n\n[ti:x]\nnot a lyric\n').lines).toEqual([]);
  });
});

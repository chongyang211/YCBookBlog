import { describe, expect, it } from 'vitest';
import { decodeSidecar, findCueIndex, findLineIndex, findSidecar, isMediaFile, parseSubtitle, parseTimeStamp, sidecarBaseName } from '../lyrics';

describe('parseTimeStamp', () => {
  it('支持 SRT 的逗号毫秒与 VTT 的点毫秒、可选小时', () => {
    expect(parseTimeStamp('00:01:02,500')).toBe(62500);
    expect(parseTimeStamp('01:02.5')).toBe(62500);
    expect(parseTimeStamp('00:00:10.000')).toBe(10000);
    expect(parseTimeStamp('abc')).toBeNaN();
  });
});

describe('parseSubtitle', () => {
  it('解析 SRT：序号行被跳过，多行文本合并，标签被剔除', () => {
    const srt = '1\n00:00:01,000 --> 00:00:02,500\nHello <i>world</i>\nsecond line\n\n2\n00:00:03,000 --> 00:00:04,000\nBye\n';
    expect(parseSubtitle(srt)).toEqual([
      { startMs: 1000, endMs: 2500, text: 'Hello world\nsecond line' },
      { startMs: 3000, endMs: 4000, text: 'Bye' },
    ]);
  });
  it('解析 VTT：跳过 WEBVTT 头与 NOTE / STYLE 块，按开始时间排序', () => {
    const vtt = 'WEBVTT\n\nNOTE made by x\n\n00:00:05.000 --> 00:00:06.000\nlater\n\nSTYLE\n::cue { color: red }\n\n00:00:01.000 --> 00:00:02.000\nfirst\n';
    expect(parseSubtitle(vtt).map((c) => c.text)).toEqual(['first', 'later']);
  });
  it('非法时间轴与结束早于开始的块被丢弃', () => {
    expect(parseSubtitle('bad --> 00:00:01.000\nx\n\n00:00:05.000 --> 00:00:01.000\ny')).toEqual([]);
    expect(parseSubtitle('')).toEqual([]);
  });
});

describe('findCueIndex / findLineIndex', () => {
  const cues = [{ startMs: 1000, endMs: 2000, text: 'a' }, { startMs: 3000, endMs: 4000, text: 'b' }];
  it('只在 cue 的时间区间内命中', () => {
    expect(findCueIndex(cues, 999)).toBe(-1);
    expect(findCueIndex(cues, 1500)).toBe(0);
    expect(findCueIndex(cues, 2500)).toBe(-1);
    expect(findCueIndex(cues, 3999)).toBe(1);
  });
  it('歌词取最后一行 timeMs <= position 的行', () => {
    const lines = [{ timeMs: 1000, text: 'a', translation: null }, { timeMs: 3000, text: 'b', translation: null }];
    expect(findLineIndex(lines, 999)).toBe(-1);
    expect(findLineIndex(lines, 1000)).toBe(0);
    expect(findLineIndex(lines, 9999)).toBe(1);
  });
});

describe('findSidecar / sidecarBaseName', () => {
  it('按去扩展名的小写 basename 匹配，大小写不敏感，按扩展名优先级取第一个命中', () => {
    const dir = ['Song.MP3', 'song.LRC', 'Song.vtt', 'other.srt'];
    expect(sidecarBaseName('/music/中文 目录/Song.MP3')).toBe('song');
    expect(findSidecar(dir, '/music/Song.MP3', ['.lrc'])).toBe('song.LRC');
    expect(findSidecar(dir, '/music/Song.MP3', ['.srt', '.vtt'])).toBe('Song.vtt');
    expect(findSidecar(dir, '/music/Song.MP3', ['.srt'])).toBeNull();
  });
});

describe('decodeSidecar / isMediaFile', () => {
  it('UTF-8 去 BOM；GBK 退回解码', () => {
    expect(decodeSidecar(new TextEncoder().encode('\uFEFFhello'))).toBe('hello');
    const gbk = new Uint8Array([0xc4, 0xe3, 0xba, 0xc3]);   // "你好" 的 GBK 编码
    expect(decodeSidecar(gbk)).toBe('你好');
  });
  it('只认音频/视频扩展名', () => {
    expect(isMediaFile('a.MP3')).toBe(true);
    expect(isMediaFile('a.mkv')).toBe(true);
    expect(isMediaFile('a.lrc')).toBe(false);
    expect(isMediaFile('a.txt')).toBe(false);
  });
});

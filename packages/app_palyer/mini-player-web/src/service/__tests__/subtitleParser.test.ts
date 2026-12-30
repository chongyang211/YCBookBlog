import { describe, it, expect } from 'vitest'
import {
  parseTimeStamp, parseTimingLine, parseSrt, parseVtt, parseSubtitle, findCueIndex,
} from '@/service/subtitleParser'
import { parseLrc, findLineIndex } from '@/service/lyricsParser'

const SRT = `1
00:00:01,000 --> 00:00:02,500
你好

2
00:00:03,000 --> 00:00:04,000
第二行
多行文本
`

const VTT = `WEBVTT

NOTE 这是一段注释
可以被跳过

STYLE
::cue { color: red }

intro-cue
00:01.000 --> 00:02.500 align:start
<b>加粗</b> 标签被去掉

00:03.000 --> 00:04.000 line:0 position:50%
第二条
`

describe('时间戳', () => {
  it('支持 SRT 的逗号毫秒与 VTT 的点毫秒，以及省略小时', () => {
    expect(parseTimeStamp('00:00:20,000')).toBe(20000)
    expect(parseTimeStamp('00:00:20.5')).toBe(20500)
    expect(parseTimeStamp('01:02:03.456')).toBe(3723456)
    expect(parseTimeStamp('02:03.456')).toBe(123456)
  })

  it('格式不对返回 NaN', () => {
    expect(parseTimeStamp('abc')).toBeNaN()
    expect(parseTimeStamp('')).toBeNaN()
  })

  it('时间轴行返回 [start, end]，VTT 位置设置被忽略', () => {
    expect(parseTimingLine('00:00:01,000 --> 00:00:02,000')).toEqual([1000, 2000])
    expect(parseTimingLine('00:03.000 --> 00:04.000 line:0 position:50%')).toEqual([3000, 4000])
    expect(parseTimingLine('普通文本')).toBeNull()
  })
})

describe('parseSrt', () => {
  it('解析序号 / 时间轴 / 多行文本，按开始时间排序', () => {
    const cues = parseSrt(SRT)
    expect(cues).toHaveLength(2)
    expect(cues[0]).toEqual({ start: 1000, end: 2500, text: '你好' })
    expect(cues[1].text).toBe('第二行\n多行文本')
  })

  it('容忍 CRLF 与 BOM', () => {
    const cues = parseSrt('\uFEFF1\r\n00:00:01,000 --> 00:00:02,000\r\nA\r\n')
    expect(cues).toEqual([{ start: 1000, end: 2000, text: 'A' }])
  })

  it('没有文本的块被丢弃，空文本不产生字幕', () => {
    expect(parseSrt('1\n00:00:01,000 --> 00:00:02,000\n\n')).toEqual([])
    expect(parseSrt('')).toEqual([])
  })
})

describe('parseVtt', () => {
  it('跳过 NOTE / STYLE 块与条目 id，去掉行内标签', () => {
    const cues = parseVtt(VTT)
    expect(cues).toHaveLength(2)
    expect(cues[0]).toEqual({ start: 1000, end: 2500, text: '加粗 标签被去掉' })
    expect(cues[1]).toEqual({ start: 3000, end: 4000, text: '第二条' })
  })
})

describe('parseSubtitle 按文件名选择格式', () => {
  it('.srt 走 SRT 解析器', () => {
    expect(parseSubtitle(SRT, 'a.SRT')).toHaveLength(2)
  })

  it('.vtt 先按 VTT，解析不出再按 SRT 兜底', () => {
    expect(parseSubtitle(VTT, 'a.vtt')).toHaveLength(2)
    expect(parseSubtitle(SRT, 'a.vtt')).toHaveLength(2)
  })
})

describe('findCueIndex', () => {
  const cues = parseSrt(SRT)

  it('落在区间内返回该条', () => {
    expect(findCueIndex(cues, 1000)).toBe(0)
    expect(findCueIndex(cues, 2499)).toBe(0)
    expect(findCueIndex(cues, 3500)).toBe(1)
  })

  it('区间之间、之前、之后都返回 -1', () => {
    expect(findCueIndex(cues, 999)).toBe(-1)
    expect(findCueIndex(cues, 2600)).toBe(-1)
    expect(findCueIndex(cues, 9999)).toBe(-1)
    expect(findCueIndex([], 0)).toBe(-1)
  })
})

describe('parseLrc / findLineIndex（歌词解析回归）', () => {
  const lrc = parseLrc('[ti:歌名]\n[00:01.00]第一行\n[00:02.50][00:05.00]重复\n[00:03.00]第三行\n')

  it('解析元信息、多时间戳与毫秒', () => {
    expect(lrc.meta.ti).toBe('歌名')
    expect(lrc.lines.map(l => l.timeMs)).toEqual([1000, 2500, 3000, 5000])
    expect(lrc.lines[1].text).toBe('重复')
  })

  it('findLineIndex 返回最后一个 time <= 位置 的行', () => {
    expect(findLineIndex(lrc.lines, 0)).toBe(-1)
    expect(findLineIndex(lrc.lines, 999)).toBe(-1)
    expect(findLineIndex(lrc.lines, 1000)).toBe(0)
    expect(findLineIndex(lrc.lines, 2600)).toBe(1)
    expect(findLineIndex(lrc.lines, 5001)).toBe(3)
  })
})

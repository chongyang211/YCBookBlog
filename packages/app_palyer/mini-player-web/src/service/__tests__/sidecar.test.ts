import { describe, it, expect, beforeEach } from 'vitest'
import { splitSidecars, sidecarCache, sidecarKey, extOf } from '@/service/sidecar'

const mk = (name: string, content = 'x') => new File([content], name)

const isMedia = (f: File) => /\.(mp3|mp4)$/i.test(f.name)

describe('splitSidecars', () => {
  it('把音视频、歌词、字幕分开，其他文件丢弃', () => {
    const r = splitSidecars([mk('a.mp3'), mk('a.lrc'), mk('a.srt'), mk('readme.txt'), mk('b.mp4')], isMedia)
    expect(r.media.map(f => f.name)).toEqual(['a.mp3', 'b.mp4'])
    expect([...r.lyrics.keys()]).toEqual(['a'])
    expect([...r.subtitles.keys()]).toEqual(['a'])
  })

  it('配对键忽略大小写与扩展名', () => {
    const r = splitSidecars([mk('Song.MP3'), mk('song.LRC'), mk('SONG.vtt')], isMedia)
    expect(r.lyrics.has(sidecarKey('Song.MP3'))).toBe(true)
    expect(r.subtitles.has('song')).toBe(true)
    expect(sidecarKey('.hidden')).toBe('.hidden')
  })

  it('同名多份字幕时 .srt 排在 .vtt 前面，同名多份歌词取第一份', () => {
    const r = splitSidecars([mk('a.vtt'), mk('a.srt'), mk('a.lrc', 'one'), mk('a.lrc', 'two')], isMedia)
    expect(r.subtitles.get('a')?.map(f => f.name)).toEqual(['a.srt', 'a.vtt'])
    expect(r.lyrics.get('a')?.size).toBe(3)   // "one"
  })

  it('extOf / 无扩展名', () => {
    expect(extOf('A.MKV')).toBe('mkv')
    expect(extOf('noext')).toBe('')
  })
})

describe('sidecarCache', () => {
  beforeEach(() => sidecarCache.clear())

  it('注册后可按媒体文件名取到歌词文本与解析后的字幕', async () => {
    const files = [mk('a.mp3'), mk('a.lrc', '[00:01.00]hello'), mk('a.srt', '1\n00:00:01,000 --> 00:00:02,000\nhi\n')]
    const r = splitSidecars(files, isMedia)
    expect(await sidecarCache.register(r)).toEqual({ lyrics: 1, subtitles: 1 })
    expect(sidecarCache.lyricsFor({ filename: 'a.mp3' })).toBe('[00:01.00]hello')
    expect(sidecarCache.subtitlesFor({ filename: 'A.MP3' })).toEqual([{ start: 1000, end: 2000, text: 'hi' }])
    expect(sidecarCache.size).toBe(2)
  })

  it('没有配对到附件时返回 null / 空数组', () => {
    expect(sidecarCache.lyricsFor({ filename: 'none.mp3' })).toBeNull()
    expect(sidecarCache.subtitlesFor({ filename: 'none.mp3' })).toEqual([])
  })

  it('解析不出字幕的文件不注册；.srt 解析失败时回退到 .vtt', async () => {
    const r = splitSidecars([mk('a.srt', 'garbage'), mk('a.vtt', 'WEBVTT\n\n00:00:01.000 --> 00:00:02.000\nok\n')], isMedia)
    expect(await sidecarCache.register(r)).toEqual({ lyrics: 0, subtitles: 1 })
    expect(sidecarCache.subtitlesFor({ filename: 'a.mp3' })[0].text).toBe('ok')
  })
})

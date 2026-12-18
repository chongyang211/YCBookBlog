// 视频工坊引擎单测（DEV-16 批一）：上限/公式/校验/决策纯函数/胶片条时间戳/extract 目标解析/Worker 分派
// 不做真实编解码；mediabunny 经动态 import 冒烟（node 下能力探测应为空集）
import { afterEach, beforeEach, describe, expect, it } from 'vitest'
import {
  bitrateForTargetSize,
  containerMime,
  fmtDuration,
  frameMime,
  MAX_MERGE_SEGMENTS,
  qualityToName,
  videoOutputName,
  type CompressParams,
  type ConvertParams,
  type FrameParams,
  type MergeParams,
  type MuteParams,
  type TrimParams,
  type VideoFileMeta,
} from '../../src/workspaces/video-studio/engine/types'
import { decideConvertMode, probeVideoCaps, resetVideoCapsCache } from '../../src/workspaces/video-studio/engine/capabilities'
import { compressVideoOptions, audioOptionsFor } from '../../src/workspaces/video-studio/engine/media-engine'
import { checkFileLimits, mergeConsistencyDiffs, validateVideoParams, validateAgainstMeta, shouldRunInWorker } from '../../src/workspaces/video-studio/engine/operations'
import { filmstripTimestamps } from '../../src/workspaces/video-studio/engine/filmstrip'
import { resolveExtractTarget, resetAudioEncodeCapsCache } from '../../src/workspaces/audio-studio/engine/extract'

function meta(over: Partial<VideoFileMeta> = {}): VideoFileMeta {
  return {
    name: 'a.mp4',
    sizeBytes: 1024,
    container: 'mp4',
    videoCodec: 'avc',
    width: 1280,
    height: 720,
    durationSec: 60,
    fps: 30,
    hasAudio: true,
    audioCodec: 'aac',
    ...over,
  }
}

beforeEach(() => {
  resetVideoCapsCache()
  resetAudioEncodeCapsCache()
})

describe('video types 公式与工具', () => {
  it('bitrateForTargetSize 手算对拍', () => {
    // 100MB / 600s：总码率 = 100×8×1024×1024/600/1024 ≈ 1365.33 kbps；−128 音频预算 → 1237
    expect(bitrateForTargetSize(100, 600)).toBe(1237)
    // 时长 0 → 不可行
    expect(bitrateForTargetSize(100, 0)).toBeNull()
    // 低于下限 200 → 不可行
    expect(bitrateForTargetSize(1, 3600)).toBeNull()
  })

  it('qualityToName 四档映射', () => {
    expect(qualityToName(40)).toBe('low')
    expect(qualityToName(41)).toBe('medium')
    expect(qualityToName(70)).toBe('medium')
    expect(qualityToName(71)).toBe('high')
    expect(qualityToName(90)).toBe('high')
    expect(qualityToName(91)).toBe('veryhigh')
  })

  it('输出命名与 MIME', () => {
    expect(videoOutputName('clip.mp4', 'convert', 'webm')).toBe('clip-convert.webm')
    expect(containerMime('mp4')).toBe('video/mp4')
    expect(containerMime('webm')).toBe('video/webm')
    expect(containerMime('mkv')).toBe('video/x-matroska')
    expect(containerMime('mov')).toBe('video/quicktime')
    expect(frameMime('png')).toBe('image/png')
    expect(frameMime('jpeg')).toBe('image/jpeg')
    expect(frameMime('webp')).toBe('image/webp')
  })

  it('fmtDuration 格式', () => {
    expect(fmtDuration(null)).toBe('--:--')
    expect(fmtDuration(0)).toBe('00:00.00')
    expect(fmtDuration(65.4)).toBe('01:05.40')
    expect(fmtDuration(3661.5)).toBe('01:01:01.50')
  })
})

describe('video 参数校验', () => {
  it('convert：容器/音频/码率边界', () => {
    const ok: ConvertParams = { format: 'mp4', videoCodec: 'keep', audio: 'keep' }
    expect(validateVideoParams('convert', ok)).toBeNull()
    expect(validateVideoParams('convert', { ...ok, format: 'avi' as never })).toContain('容器')
    expect(validateVideoParams('convert', { ...ok, audio: 'flac' as never })).toContain('音频')
    expect(validateVideoParams('convert', { ...ok, videoCodec: 'vp9', videoBitrate: 100 })).toContain('码率')
  })

  it('trim：区间与模式', () => {
    const ok: TrimParams = { start: 0, end: 10, mode: 'fast', format: 'keep', videoCodec: 'keep', audio: 'keep' }
    expect(validateVideoParams('trim', ok)).toBeNull()
    expect(validateVideoParams('trim', { ...ok, start: -1 })).toContain('负')
    expect(validateVideoParams('trim', { ...ok, end: 0 })).toContain('大于')
    expect(validateVideoParams('trim', { ...ok, mode: 'x' as never })).toContain('模式')
  })

  it('merge：段数与统一重编码参数', () => {
    const ok: MergeParams = { unify: false }
    expect(validateVideoParams('merge', ok, 2)).toBeNull()
    expect(validateVideoParams('merge', ok, 1)).toContain('两个')
    expect(validateVideoParams('merge', ok, MAX_MERGE_SEGMENTS + 1)).toContain('超过')
    const unify: MergeParams = { unify: true, format: 'mp4', videoCodec: 'avc', audio: 'aac' }
    expect(validateVideoParams('merge', unify, 2)).toBeNull()
    expect(validateVideoParams('merge', { unify: true }, 2)).toContain('统一重编码')
  })

  it('compress：目标模式与范围', () => {
    const ok: CompressParams = { resolution: 720, fps: 30, videoCodec: 'avc', targetMode: 'quality', quality: 70, targetBitrate: 0, targetSizeMB: 0, audio: 'keep' }
    expect(validateVideoParams('compress', ok)).toBeNull()
    expect(validateVideoParams('compress', { ...ok, quality: 0 })).toContain('1–100')
    expect(validateVideoParams('compress', { ...ok, targetMode: 'bitrate', targetBitrate: 100 })).toContain('码率')
    expect(validateVideoParams('compress', { ...ok, targetMode: 'size', targetSizeMB: 0 })).toContain('大小')
    expect(validateVideoParams('compress', { ...ok, fps: 90 as never })).toContain('帧率')
  })

  it('frame / mute：格式与容器', () => {
    const f: FrameParams = { time: 1, format: 'png', jpegQuality: 90, scale: 'keep' }
    expect(validateVideoParams('frame', f)).toBeNull()
    expect(validateVideoParams('frame', { ...f, format: 'gif' as never })).toContain('PNG')
    expect(validateVideoParams('frame', { ...f, jpegQuality: 101 })).toContain('1–100')
    const m: MuteParams = { format: 'keep' }
    expect(validateVideoParams('mute', m)).toBeNull()
    expect(validateVideoParams('mute', { format: 'avi' as never })).toContain('容器')
  })

  it('validateAgainstMeta：裁剪/截帧越界', () => {
    const t: TrimParams = { start: 0, end: 61, mode: 'fast', format: 'keep', videoCodec: 'keep', audio: 'keep' }
    expect(validateAgainstMeta('trim', t, meta({ durationSec: 60 }))).toContain('超出')
    expect(validateAgainstMeta('trim', t, meta({ durationSec: null }))).toContain('时长')
    expect(validateAgainstMeta('trim', { ...t, end: 60 }, meta({ durationSec: 60 }))).toBeNull()
    expect(validateAgainstMeta('frame', { time: 61, format: 'png', jpegQuality: 90, scale: 'keep' }, meta({ durationSec: 60 }))).toContain('超出')
    expect(validateAgainstMeta('frame', { time: 59, format: 'png', jpegQuality: 90, scale: 'keep' }, meta({ durationSec: 60 }))).toBeNull()
  })

  it('checkFileLimits：1GB 上限', () => {
    const big = { name: 'big.mp4', size: 1024 ** 3 + 1 } as File
    const small = { name: 's.mp4', size: 1024 } as File
    expect(checkFileLimits([big])).toContain('1GB')
    expect(checkFileLimits([small])).toBeNull()
  })
})

describe('merge 一致性检查', () => {
  it('完全一致 → 无差异', () => {
    expect(mergeConsistencyDiffs([meta(), meta({ name: 'b.mp4' })])).toEqual([])
  })
  it('各维度差异逐条列出（第 N 段）', () => {
    const diffs = mergeConsistencyDiffs([
      meta(),
      meta({ name: 'b.mp4', videoCodec: 'vp9' }),
      meta({ name: 'c.mp4', width: 640, height: 360 }),
      meta({ name: 'd.mp4', fps: 24 }),
      meta({ name: 'e.mp4', hasAudio: false }),
      meta({ name: 'f.mp4', audioCodec: 'opus' }),
    ])
    expect(diffs.some((d) => d.includes('第 2 段视频编码'))).toBe(true)
    expect(diffs.some((d) => d.includes('第 3 段分辨率'))).toBe(true)
    expect(diffs.some((d) => d.includes('第 4 段帧率'))).toBe(true)
    expect(diffs.some((d) => d.includes('第 5 段有无音轨'))).toBe(true)
    expect(diffs.some((d) => d.includes('第 6 段音频编码'))).toBe(true)
  })
  it('帧率 ±1 容差不报差异', () => {
    expect(mergeConsistencyDiffs([meta({ fps: 29.97 }), meta({ name: 'b.mp4', fps: 30.5 })])).toEqual([])
  })
})

describe('convert 模式决策', () => {
  const fullCaps = { webCodecsVideo: true, encode: ['avc', 'vp9'] as never[] } as never
  const noCaps = { webCodecsVideo: false, encode: [] } as never
  it('源编码在目标容器白名单且不改编码 → remux', () => {
    expect(decideConvertMode('avc', 'mp4', false, fullCaps)).toBe('remux')
    expect(decideConvertMode('vp9', 'webm', false, fullCaps)).toBe('remux')
  })
  it('源编码不被目标容器支持 → encode', () => {
    expect(decideConvertMode('avc', 'webm', false, fullCaps)).toBe('encode')
  })
  it('无重编码能力：可 remux 则 remux，否则 unsupported', () => {
    expect(decideConvertMode('avc', 'mp4', false, noCaps)).toBe('remux')
    expect(decideConvertMode('avc', 'webm', false, noCaps)).toBe('unsupported')
  })
  it('用户主动改编码 → encode', () => {
    expect(decideConvertMode('avc', 'mp4', true, fullCaps)).toBe('encode')
  })
})

describe('compress / audio 选项换算', () => {
  it('compressVideoOptions：quality 档映射码率', () => {
    expect(compressVideoOptions({ resolution: 720, fps: 30, videoCodec: 'avc', targetMode: 'quality', quality: 80, targetBitrate: 0 }).bitrate).toBe(6_000_000)
    const o = compressVideoOptions({ resolution: 720, fps: 0, videoCodec: 'vp9', targetMode: 'bitrate', quality: 70, targetBitrate: 500, targetSizeMB: 0 })
    expect(o.height).toBe(720)
    expect(o.frameRate).toBeUndefined()
    expect(o.bitrate).toBe(500 * 1000)
    expect(o.codec).toBe('vp9')
  })
  it('size 模式换算与不可行抛错', () => {
    const o = compressVideoOptions({ resolution: 'keep', fps: 0, videoCodec: 'avc', targetMode: 'size', quality: 70, targetBitrate: 0, targetSizeMB: 100, bitrateForSize: 1237 })
    expect(o.bitrate).toBe(1237 * 1000)
    expect(() => compressVideoOptions({ resolution: 'keep', fps: 0, videoCodec: 'avc', targetMode: 'size', quality: 70, targetBitrate: 0, targetSizeMB: 1, bitrateForSize: null })).toThrow()
  })
  it('audioOptionsFor：keep/none/编码档', () => {
    expect(audioOptionsFor('keep')).toBeUndefined()
    expect(audioOptionsFor('none')).toEqual({ discard: true })
    expect(audioOptionsFor('aac')).toEqual({ codec: 'aac', bitrate: 128_000, forceTranscode: true })
    expect(audioOptionsFor('opus', 64)).toEqual({ codec: 'opus', bitrate: 64_000, forceTranscode: true })
  })
})

describe('胶片条时间戳', () => {
  it('均匀分布、不含 duration、严格递增', () => {
    const stamps = filmstripTimestamps(60, 10)
    expect(stamps.length).toBe(10)
    expect(stamps[0]).toBeGreaterThan(0)
    expect(stamps[stamps.length - 1]).toBeLessThan(60)
    for (let i = 1; i < stamps.length; i++) expect(stamps[i]).toBeGreaterThan(stamps[i - 1])
  })
  it('张数钳制 2–30；零时长只取 0', () => {
    expect(filmstripTimestamps(60, 100).length).toBe(30)
    expect(filmstripTimestamps(60, 1).length).toBe(2)
    expect(filmstripTimestamps(0, 10)).toEqual([0])
  })
})

describe('extract 目标解析（audio-studio 升级）', () => {
  const caps = { aac: true, opus: true }
  it('AAC 源 + M4A + 无片段 → remux（无损直通）', () => {
    expect(resolveExtractTarget('m4a', 'aac', false, caps)).toEqual({ kind: 'remux' })
  })
  it('M4A + 片段/AAC 编码可用 → transcode aac；不可用 → unsupported', () => {
    expect(resolveExtractTarget('m4a', 'aac', true, caps)).toEqual({ kind: 'transcode', codec: 'aac' })
    expect(resolveExtractTarget('m4a', 'opus', false, caps)).toEqual({ kind: 'transcode', codec: 'aac' })
    const r = resolveExtractTarget('m4a', 'aac', true, { aac: false, opus: false })
    expect(r.kind).toBe('unsupported')
  })
  it('OGG 取决于 Opus 探测；MP3 恒 transcode；WAV 恒 decode', () => {
    expect(resolveExtractTarget('ogg', 'aac', false, caps)).toEqual({ kind: 'transcode', codec: 'opus' })
    expect(resolveExtractTarget('ogg', 'aac', false, { aac: true, opus: false }).kind).toBe('unsupported')
    expect(resolveExtractTarget('mp3', 'aac', false, caps)).toEqual({ kind: 'transcode', codec: 'mp3' })
    expect(resolveExtractTarget('wav', 'aac', false, caps)).toEqual({ kind: 'decode' })
  })
})

describe('Worker 分派', () => {
  it('frame/mute 恒主线程', () => {
    expect(shouldRunInWorker('frame')).toBe(false)
    expect(shouldRunInWorker('mute')).toBe(false)
  })
  it('纯转封装（keep/keep、keep/none）主线程；改编码进 Worker', () => {
    expect(shouldRunInWorker('convert', { format: 'mov', videoCodec: 'keep', audio: 'keep' })).toBe(false)
    expect(shouldRunInWorker('convert', { format: 'mp4', videoCodec: 'keep', audio: 'none' })).toBe(false)
    expect(shouldRunInWorker('convert', { format: 'webm', videoCodec: 'vp9', audio: 'keep' })).toBe(true)
    expect(shouldRunInWorker('convert', { format: 'mp4', videoCodec: 'keep', audio: 'aac' })).toBe(true)
  })
  it('trim 极速主线程、精确进 Worker；compress/merge 恒 Worker', () => {
    expect(shouldRunInWorker('trim', { start: 0, end: 5, mode: 'fast', format: 'keep', videoCodec: 'keep', audio: 'keep' })).toBe(false)
    expect(shouldRunInWorker('trim', { start: 0, end: 5, mode: 'precise', format: 'keep', videoCodec: 'keep', audio: 'keep' })).toBe(true)
    const compress: CompressParams = { resolution: 720, fps: 30, videoCodec: 'avc', targetMode: 'quality', quality: 70, targetBitrate: 0, targetSizeMB: 0, audio: 'keep' }
    expect(shouldRunInWorker('compress', compress)).toBe(true)
    expect(shouldRunInWorker('merge')).toBe(true)
  })
  it('能力探测（node/jsdom 环境）——无 WebCodecs → 空编码集', async () => {
    const caps = await probeVideoCaps(false)
    expect(caps.webCodecsVideo).toBe(false)
    expect(caps.encode).toEqual([])
    expect(caps.workerReady).toBe(false)
  })
})

afterEach(() => {
  // 清理可能的热缓存
  resetVideoCapsCache()
  resetAudioEncodeCapsCache()
})

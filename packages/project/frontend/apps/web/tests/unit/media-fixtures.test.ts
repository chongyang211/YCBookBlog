// media-fixtures —— 黄金夹具与基线回归（DEV-22）
// ① 夹具文件与 manifest 一致（存在性 / 字节数 / sha256 / magic 与 expect.format 对应）
// ② TS 引擎黄金字节：encodeWavBytes 对固定 PCM 的快照
// ③ MediaErrorCode 映射
import { readFileSync } from 'node:fs'
import { createHash } from 'node:crypto'
import { join } from 'node:path'
import { describe, expect, it } from 'vitest'
import { encodeWavBytes } from '../../src/workspaces/audio-studio/engine/wav-writer'
import { createMediaError, MEDIA_ERROR_INFO, type MediaErrorCode } from '../../src/media/core/errors'

// tests/unit → tests → web → apps → frontend → packages/project（五级向上）
const FIXTURE_DIR = join(__dirname, '..', '..', '..', '..', '..', 'fixtures', 'media')

interface FixtureEntry {
  file: string
  bytes: number
  sha256: string
  negative?: boolean
  expect?: Record<string, unknown>
}
const manifest = JSON.parse(readFileSync(join(FIXTURE_DIR, 'manifest.json'), 'utf-8')) as {
  fixtures: FixtureEntry[]
}

/** 每种 format 的文件头 magic（与生成脚本口径一致） */
const MAGIC: Record<string, (b: Buffer) => boolean> = {
  png: (b) => b.subarray(0, 8).equals(Buffer.from([0x89, 0x50, 0x4e, 0x47, 0x0d, 0x0a, 0x1a, 0x0a])),
  jpeg: (b) => b[0] === 0xff && b[1] === 0xd8,
  gif: (b) => b.subarray(0, 6).toString('ascii') === 'GIF89a',
  bmp: (b) => b.subarray(0, 2).toString('ascii') === 'BM',
  webp: (b) => b.subarray(0, 4).toString('ascii') === 'RIFF' && b.subarray(8, 12).toString('ascii') === 'WEBP',
  avif: (b) => b.subarray(4, 8).toString('ascii') === 'ftyp',
  tiff: (b) => (b[0] === 0x49 && b[1] === 0x49) || (b[0] === 0x4d && b[1] === 0x4d),
}

describe('fixtures/media 黄金夹具', () => {
  it('manifest 非空且每个夹具文件存在、字节数与 sha256 一致', () => {
    expect(manifest.fixtures.length).toBeGreaterThanOrEqual(14)
    for (const f of manifest.fixtures) {
      const buf = readFileSync(join(FIXTURE_DIR, f.file))
      expect(buf.length, f.file).toBe(f.bytes)
      expect(createHash('sha256').update(buf).digest('hex'), f.file).toBe(f.sha256)
    }
  })

  it('正向夹具 magic 与 expect.format 对应；负向夹具均已登记', () => {
    for (const f of manifest.fixtures) {
      const buf = readFileSync(join(FIXTURE_DIR, f.file))
      if (f.negative) {
        expect(f.expect, `${f.file} 负向不应有 expect`).toBeUndefined()
        continue
      }
      const check = MAGIC[f.expect!.format as string]
      expect(check, `${f.file} 缺少 ${f.expect!.format} 的 magic 校验器`).toBeDefined()
      expect(check(buf), `${f.file} magic 与 format 不符`).toBe(true)
    }
  })
})

describe('encodeWavBytes 黄金字节（16/24-bit）', () => {
  // 1 秒 8Hz 单声道正弦的 4 样本确定性片段
  const pcm = [Float32Array.from([0, 0.5, 1, 0.5])]
  const head = (b: Uint8Array) => ({
    riff: Buffer.from(b.buffer, b.byteOffset, 4).toString('ascii'),
    wave: Buffer.from(b.buffer, b.byteOffset + 8, 4).toString('ascii'),
    fmt: Buffer.from(b.buffer, b.byteOffset + 12, 4).toString('ascii'),
    data: Buffer.from(b.buffer, b.byteOffset + 36, 4).toString('ascii'),
    dataLen: b[40] | (b[41] << 8) | (b[42] << 16) | (b[43] << 24),
  })

  it('16-bit：RIFF 头正确、长度 = 44 + 样本数×2', () => {
    const b = encodeWavBytes(pcm, 8000, 16)
    expect(b.length).toBe(44 + 4 * 2)
    const h = head(b)
    expect(h.riff).toBe('RIFF')
    expect(h.wave).toBe('WAVE')
    expect(h.fmt).toBe('fmt ')
    expect(h.dataLen).toBe(8)
    // 首样本 0 → 首个数据字节为 0
    expect(b[44]).toBe(0)
    // 第二样本 0.5 → int16 = 16384（小端）
    expect(b[46]).toBe(0x00)
    expect(b[47]).toBe(0x40)
  })

  it('24-bit：长度 = 44 + 样本数×3，第三样本 1.0 → 0xFFFFFF', () => {
    const b = encodeWavBytes(pcm, 8000, 24)
    expect(b.length).toBe(44 + 4 * 3)
    // 第三样本（1.0）位于 44 + 2*3 = 50 起，clamp 到 8388607
    const v = b[50] | (b[51] << 8) | (b[52] << 16)
    expect(v).toBe(0x7fffff)
  })
})

describe('media/core/errors MediaErrorCode', () => {
  it('12 码三件套齐全：文案 / 建议 / retryable', () => {
    const codes = Object.keys(MEDIA_ERROR_INFO) as MediaErrorCode[]
    expect(codes).toHaveLength(12)
    expect(new Set(codes).size).toBe(12)
    for (const c of codes) {
      expect(MEDIA_ERROR_INFO[c].message.length).toBeGreaterThan(0)
      expect(MEDIA_ERROR_INFO[c].advice.length).toBeGreaterThan(0)
      expect(typeof MEDIA_ERROR_INFO[c].retryable).toBe('boolean')
    }
  })

  it('createMediaError：已知码透传、detail 透传、未知码回落 INTERNAL', () => {
    const e = createMediaError('NO_AUDIO_TRACK', 'track=0')
    expect(e.code).toBe('NO_AUDIO_TRACK')
    expect(e.retryable).toBe(false)
    expect(e.detail).toBe('track=0')
    const unknown = createMediaError('SOMETHING_ELSE', 'boom')
    expect(unknown.code).toBe('INTERNAL')
    expect(unknown.message).toBe(MEDIA_ERROR_INFO.INTERNAL.message)
    expect(unknown.detail).toBe('SOMETHING_ELSE: boom')
    const noDetail = createMediaError('CANCELLED')
    expect(noDetail.detail).toBeUndefined()
  })
})

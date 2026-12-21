// media-sniff —— 统一格式嗅探单测（DEV-28 G1）
// 口径：magic bytes 正例逐格式 + 扩展名兜底 + 未知回落；内容优先于扩展名。
import { describe, expect, it } from 'vitest'
import { sniffBytes } from '../../src/media/core/sniff'

function head(bytes: number[]): Uint8Array {
  return new Uint8Array(bytes)
}

describe('sniffBytes 图片', () => {
  it('PNG 魔数', () => {
    expect(sniffBytes(head([0x89, 0x50, 0x4e, 0x47, 0x0d, 0x0a, 0x1a, 0x0a]))).toMatchObject({ kind: 'image', container: 'PNG' })
  })
  it('JPEG 魔数', () => {
    expect(sniffBytes(head([0xff, 0xd8, 0xff, 0xe0]))).toMatchObject({ kind: 'image', container: 'JPEG' })
  })
  it('GIF 魔数（GIF8 前缀）', () => {
    expect(sniffBytes(head([0x47, 0x49, 0x46, 0x38, 0x39, 0x61]))).toMatchObject({ kind: 'image', container: 'GIF' })
  })
  it('WebP（RIFF…WEBP）', () => {
    expect(sniffBytes(head([0x52, 0x49, 0x46, 0x46, 0x00, 0x00, 0x00, 0x00, 0x57, 0x45, 0x42, 0x50]))).toMatchObject({ kind: 'image', container: 'WebP' })
  })
  it('AVIF（ftyp brand avif）', () => {
    const brand = [...'avif'].map((c) => c.charCodeAt(0))
    expect(sniffBytes(head([0, 0, 0, 0x20, 0x66, 0x74, 0x79, 0x70, ...brand]))).toMatchObject({ kind: 'image', container: 'AVIF' })
  })
  it('BMP 魔数', () => {
    expect(sniffBytes(head([0x42, 0x4d, 0x00, 0x00]))).toMatchObject({ kind: 'image', container: 'BMP' })
  })
})

describe('sniffBytes 音频', () => {
  it('MP3（ID3v2 头）', () => {
    expect(sniffBytes(head([0x49, 0x44, 0x33, 0x03]))).toMatchObject({ kind: 'audio', container: 'MP3（ID3v2）' })
  })
  it('MP3（MPEG 帧同步，无 ID3）', () => {
    expect(sniffBytes(head([0xff, 0xfb, 0x90, 0x00]))).toMatchObject({ kind: 'audio', container: 'MP3' })
  })
  it('WAV（RIFF…WAVE）', () => {
    expect(sniffBytes(head([0x52, 0x49, 0x46, 0x46, 0x00, 0x00, 0x00, 0x00, 0x57, 0x41, 0x56, 0x45]))).toMatchObject({ kind: 'audio', container: 'WAV' })
  })
  it('RIFF 但非 WAVE 非 WEBP 不误判 WAV/WebP', () => {
    expect(sniffBytes(head([0x52, 0x49, 0x46, 0x46, 0, 0, 0, 0, 0x58, 0x58, 0x58, 0x58])).container).toBe('未知')
  })
  it('OGG 魔数', () => {
    expect(sniffBytes(head([0x4f, 0x67, 0x67, 0x53]))).toMatchObject({ kind: 'audio', container: 'OGG' })
  })
  it('FLAC 魔数', () => {
    expect(sniffBytes(head([0x66, 0x4c, 0x61, 0x43]))).toMatchObject({ kind: 'audio', container: 'FLAC' })
  })
  it('M4A（ftyp brand M4A ）', () => {
    const brand = [...'M4A mp42'].map((c) => c.charCodeAt(0))
    expect(sniffBytes(head([0, 0, 0, 0x20, 0x66, 0x74, 0x79, 0x70, ...brand]))).toMatchObject({ kind: 'audio', container: 'M4A（MP4 容器）' })
  })
})

describe('sniffBytes 视频与兜底', () => {
  it('MOV（ftyp brand qt）', () => {
    const brand = [...'qt  '].map((c) => c.charCodeAt(0))
    expect(sniffBytes(head([0, 0, 0, 0x20, 0x66, 0x74, 0x79, 0x70, ...brand]))).toMatchObject({ kind: 'video', container: 'MOV（QuickTime）' })
  })
  it('EBML（WebM 按扩展名区分）', () => {
    expect(sniffBytes(head([0x1a, 0x45, 0xdf, 0xa3]), 'a.webm')).toMatchObject({ kind: 'video', container: 'WebM' })
    expect(sniffBytes(head([0x1a, 0x45, 0xdf, 0xa3]), 'a.mkv')).toMatchObject({ kind: 'video', container: 'MKV（Matroska）' })
    expect(sniffBytes(head([0x1a, 0x45, 0xdf, 0xa3]))).toMatchObject({ kind: 'video', container: 'Matroska' })
  })
  it('无魔数命中时按扩展名兜底', () => {
    expect(sniffBytes(head([0x00, 0x01, 0x02]), 'clip.mp4')).toMatchObject({ kind: 'video', container: 'MP4' })
    expect(sniffBytes(head([0x00, 0x01, 0x02]), 'song.mp3')).toMatchObject({ kind: 'audio', container: 'MP3' })
  })
  it('完全未知回落 unknown', () => {
    expect(sniffBytes(head([0x00, 0x01, 0x02]), 'data.bin')).toMatchObject({ kind: 'unknown', container: '未知' })
  })
  it('内容优先于扩展名（扩展名伪装不生效）', () => {
    expect(sniffBytes(head([0x89, 0x50, 0x4e, 0x47]), 'fake.mp3')).toMatchObject({ kind: 'image', container: 'PNG' })
  })
})

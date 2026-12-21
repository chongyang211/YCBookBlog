// media/core/sniff —— 统一格式嗅探（DEV-28 G1）
// 口径：按文件头 magic bytes 判定（内容优先，扩展名仅兜底），供音频/视频信息工具与格式提示使用；
// 图片结构化解析仍走 C++ media.image.inspect（不在此重复）。

export type SniffKind = 'image' | 'audio' | 'video' | 'unknown'

export interface SniffResult {
  kind: SniffKind
  /** 中文容器/格式名（展示用） */
  container: string
  mime: string
}

function startsWith(b: Uint8Array, offset: number, sig: number[]): boolean {
  if (b.length < offset + sig.length) return false
  return sig.every((v, i) => b[offset + i] === v)
}

/** ISOBMFF/EBML 家族：offset 4 起的 brand/doctype 提取 */
function ftypBrand(b: Uint8Array): string | null {
  if (!startsWith(b, 4, [0x66, 0x74, 0x79, 0x70])) return null // 'ftyp'
  let brand = ''
  for (let i = 8; i < 12 && i < b.length; i++) {
    const c = b[i]
    if (c >= 0x20 && c <= 0x7e) brand += String.fromCharCode(c)
  }
  return brand
}

/**
 * 嗅探文件格式。head 建议传文件前 64 字节以上（ftyp brand 在 offset 8–12）。
 * 无法识别时回落扩展名；仍未知则 kind='unknown'。
 */
export function sniffBytes(head: Uint8Array, name = ''): SniffResult {
  const ext = (name.split('.').pop() ?? '').toLowerCase()

  // 图片
  if (startsWith(head, 0, [0x89, 0x50, 0x4e, 0x47])) return { kind: 'image', container: 'PNG', mime: 'image/png' }
  if (startsWith(head, 0, [0xff, 0xd8, 0xff])) return { kind: 'image', container: 'JPEG', mime: 'image/jpeg' }
  if (startsWith(head, 0, [0x47, 0x49, 0x46, 0x38])) return { kind: 'image', container: 'GIF', mime: 'image/gif' }
  if (startsWith(head, 0, [0x42, 0x4d])) return { kind: 'image', container: 'BMP', mime: 'image/bmp' }
  const brand = ftypBrand(head)
  if (brand && (brand.startsWith('avif') || brand.startsWith('avis'))) return { kind: 'image', container: 'AVIF', mime: 'image/avif' }
  if (startsWith(head, 0, [0x52, 0x49, 0x46, 0x46]) && startsWith(head, 8, [0x57, 0x45, 0x42, 0x50]))
    return { kind: 'image', container: 'WebP', mime: 'image/webp' }

  // 音频
  if (startsWith(head, 0, [0x49, 0x44, 0x33])) return { kind: 'audio', container: 'MP3（ID3v2）', mime: 'audio/mpeg' }
  if (head.length >= 2 && head[0] === 0xff && (head[1] & 0xe0) === 0xe0) return { kind: 'audio', container: 'MP3', mime: 'audio/mpeg' }
  if (startsWith(head, 0, [0x52, 0x49, 0x46, 0x46]) && startsWith(head, 8, [0x57, 0x41, 0x56, 0x45]))
    return { kind: 'audio', container: 'WAV', mime: 'audio/wav' }
  if (startsWith(head, 0, [0x4f, 0x67, 0x67, 0x53])) return { kind: 'audio', container: 'OGG', mime: 'audio/ogg' }
  if (startsWith(head, 0, [0x66, 0x4c, 0x61, 0x43])) return { kind: 'audio', container: 'FLAC', mime: 'audio/flac' }
  if (startsWith(head, 0, [0xff, 0xf1]) || startsWith(head, 0, [0xff, 0xf9]))
    return { kind: 'audio', container: 'AAC（ADTS）', mime: 'audio/aac' }

  // 视频/容器
  if (brand) {
    if (brand.startsWith('M4A') || brand.startsWith('M4B')) return { kind: 'audio', container: 'M4A（MP4 容器）', mime: 'audio/mp4' }
    if (brand.startsWith('qt')) return { kind: 'video', container: 'MOV（QuickTime）', mime: 'video/quicktime' }
    return { kind: 'video', container: `MP4（brand ${brand}）`, mime: 'video/mp4' }
  }
  if (startsWith(head, 0, [0x1a, 0x45, 0xdf, 0xa3])) {
    // EBML：WebM 与 MKV 共用头，按扩展名区分，均无扩展名时标 Matroska
    if (ext === 'webm') return { kind: 'video', container: 'WebM', mime: 'video/webm' }
    if (ext === 'mkv') return { kind: 'video', container: 'MKV（Matroska）', mime: 'video/x-matroska' }
    return { kind: 'video', container: 'Matroska', mime: 'video/x-matroska' }
  }

  // 回落：扩展名
  const byExt: Record<string, SniffResult> = {
    png: { kind: 'image', container: 'PNG', mime: 'image/png' },
    jpg: { kind: 'image', container: 'JPEG', mime: 'image/jpeg' },
    jpeg: { kind: 'image', container: 'JPEG', mime: 'image/jpeg' },
    webp: { kind: 'image', container: 'WebP', mime: 'image/webp' },
    gif: { kind: 'image', container: 'GIF', mime: 'image/gif' },
    bmp: { kind: 'image', container: 'BMP', mime: 'image/bmp' },
    avif: { kind: 'image', container: 'AVIF', mime: 'image/avif' },
    mp3: { kind: 'audio', container: 'MP3', mime: 'audio/mpeg' },
    wav: { kind: 'audio', container: 'WAV', mime: 'audio/wav' },
    m4a: { kind: 'audio', container: 'M4A（MP4 容器）', mime: 'audio/mp4' },
    ogg: { kind: 'audio', container: 'OGG', mime: 'audio/ogg' },
    oga: { kind: 'audio', container: 'OGG', mime: 'audio/ogg' },
    flac: { kind: 'audio', container: 'FLAC', mime: 'audio/flac' },
    aac: { kind: 'audio', container: 'AAC（ADTS）', mime: 'audio/aac' },
    mp4: { kind: 'video', container: 'MP4', mime: 'video/mp4' },
    mov: { kind: 'video', container: 'MOV（QuickTime）', mime: 'video/quicktime' },
    webm: { kind: 'video', container: 'WebM', mime: 'video/webm' },
    mkv: { kind: 'video', container: 'MKV（Matroska）', mime: 'video/x-matroska' },
  }
  return byExt[ext] ?? { kind: 'unknown', container: '未知', mime: 'application/octet-stream' }
}

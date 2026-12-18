// audio-studio/engine/id3 —— MP3 ID3v2 标签解析（DEV-17 批二，仅查看，Q3）
// 支持 v2.3 / v2.4：TIT2/TPE1/TALB/TYER/TDRC 文本帧 + APIC 封面；未知帧宽松跳过
// 自写解析器，不引重库；无标签/坏头明确报错

export interface Id3Cover {
  mime: string
  /** 图片字节（PNG/JPEG 原样） */
  data: Uint8Array
}

export interface Id3Info {
  /** '2.3' | '2.4'（其他版本按最近似处理并标注） */
  version: string
  title?: string
  artist?: string
  album?: string
  year?: string
  cover?: Id3Cover
}

/** ID3v2 头 10 字节校验 */
export function hasId3Header(bytes: Uint8Array): boolean {
  return bytes.length >= 10 && bytes[0] === 0x49 && bytes[1] === 0x44 && bytes[2] === 0x33
}

/** synchsafe 整数（4 字节，每字节仅低 7 位） */
export function readSynchsafe(bytes: Uint8Array, offset: number): number {
  return ((bytes[offset] & 0x7f) << 21) | ((bytes[offset + 1] & 0x7f) << 14) | ((bytes[offset + 2] & 0x7f) << 7) | (bytes[offset + 3] & 0x7f)
}

function readUint32(bytes: Uint8Array, offset: number): number {
  return (bytes[offset] << 24) | (bytes[offset + 1] << 16) | (bytes[offset + 2] << 8) | bytes[offset + 3]
}

/** 文本解码：0=ISO-8859-1 / 1=UTF-16(BOM) / 2=UTF-16BE / 3=UTF-8；去尾部 NUL */
function decodeText(encoding: number, raw: Uint8Array): string {
  let s = ''
  try {
    if (encoding === 0) {
      s = new TextDecoder('iso-8859-1').decode(raw)
    } else if (encoding === 3) {
      s = new TextDecoder('utf-8').decode(raw)
    } else {
      // UTF-16：按 BOM 决定端序，无 BOM 默认小端（v2.4 常见带 BOM）
      let be = encoding === 2
      let body = raw
      if (raw.length >= 2 && raw[0] === 0xff && raw[1] === 0xfe) {
        be = false
        body = raw.subarray(2)
      } else if (raw.length >= 2 && raw[0] === 0xfe && raw[1] === 0xff) {
        be = true
        body = raw.subarray(2)
      }
      s = new TextDecoder(be ? 'utf-16be' : 'utf-16le').decode(body)
    }
  } catch {
    s = ''
  }
  return s.replace(/\0+$/g, '').replace(/^\0+/g, '')
}

function findFrameEnd(bytes: Uint8Array, start: number, end: number, versionMajor: number): { size: number; headerLen: number } | null {
  // v2.2 三字节帧 ID 不支持（仅宽松跳过）；v2.3 普通 uint32，v2.4 synchsafe
  if (start + 10 > end) return null
  const size = versionMajor === 4 ? readSynchsafe(bytes, start + 4) : readUint32(bytes, start + 4)
  if (size <= 0 || start + 10 + size > end) return null
  return { size, headerLen: 10 }
}

/**
 * 解析 ID3v2 标签（传整个文件字节或仅头部块均可）
 * 无标签返回 null；解析中途损坏则返回已读到的部分（宽松口径）
 */
export function parseId3(bytes: Uint8Array): Id3Info | null {
  if (!hasId3Header(bytes)) return null
  const major = bytes[3]
  if (major < 2 || major > 4) return null
  const flags = bytes[5]
  const tagSize = readSynchsafe(bytes, 6)
  const tagEnd = Math.min(bytes.length, 10 + tagSize)
  let p = 10
  // 扩展头跳过（bit6）
  if (major >= 3 && (flags & 0x40) !== 0 && p + 4 <= tagEnd) {
    const extSize = major === 4 ? readSynchsafe(bytes, p) : readUint32(bytes, p)
    p += Math.max(4, extSize)
  }
  const info: Id3Info = { version: `2.${major}` }
  let sawAny = false
  while (p + 10 <= tagEnd) {
    // 帧_ID 全零 = padding 起点
    if (bytes[p] === 0 && bytes[p + 1] === 0 && bytes[p + 2] === 0 && bytes[p + 3] === 0) break
    const frame = findFrameEnd(bytes, p, tagEnd, major)
    if (!frame) break
    const id = String.fromCharCode(bytes[p], bytes[p + 1], bytes[p + 2], bytes[p + 3])
    const body = bytes.subarray(p + frame.headerLen, p + frame.headerLen + frame.size)
    sawAny = true
    if (id === 'TIT2') info.title = decodeText(body[0], body.subarray(1))
    else if (id === 'TPE1') info.artist = decodeText(body[0], body.subarray(1))
    else if (id === 'TALB') info.album = decodeText(body[0], body.subarray(1))
    else if (id === 'TYER' || id === 'TDRC') {
      const y = decodeText(body[0], body.subarray(1))
      if (y) info.year = info.year ?? y.slice(0, 4)
    } else if (id === 'APIC' && !info.cover) {
      // encoding(1) + mime(NUL 结尾) + picType(1) + description(NUL 结尾，编码相关) + data
      const encoding = body[0]
      let q = 1
      while (q < body.length && body[q] !== 0) q++
      const mimeEnd = q
      const mime = String.fromCharCode(...body.subarray(1, Math.min(mimeEnd, 64)))
      q++ // NUL
      q++ // picType
      if (encoding === 1 || encoding === 2) {
        // UTF-16 描述：双 NUL 结尾
        while (q + 1 < body.length && !(body[q] === 0 && body[q + 1] === 0)) q += 2
        q += 2
      } else {
        while (q < body.length && body[q] !== 0) q++
        q++
      }
      if (q < body.length) info.cover = { mime: mime.toLowerCase(), data: body.slice(q) }
    }
    // 其余帧跳过
    p += frame.headerLen + frame.size
  }
  return sawAny ? info : null
}

/** ID3 头大小（供调用方剥离标签后再解码） */
export function id3TotalSize(bytes: Uint8Array): number {
  if (!hasId3Header(bytes)) return 0
  const size = readSynchsafe(bytes, 6)
  const footer = (bytes[5] & 0x10) !== 0 ? 10 : 0
  return 10 + size + footer
}

/* ---- 写回（DEV-20）：仅四个文本帧；其余帧按原始字节原样保留 ---- */

export interface Id3Tags {
  title?: string
  artist?: string
  album?: string
  year?: string
}

export interface Id3FrameRaw {
  id: string
  /** 整帧原始字节（10 字节帧头 + 帧体） */
  bytes: Uint8Array
}

const TEXT_FRAME_IDS = new Set(['TIT2', 'TPE1', 'TALB', 'TYER', 'TDRC'])

/** 列出标签内全部帧的原始字节；无 ID3v2 标签或版本低于 2.3 返回 null */
export function listId3Frames(bytes: Uint8Array): { major: number; flags: number; frames: Id3FrameRaw[] } | null {
  if (!hasId3Header(bytes)) return null
  const major = bytes[3]
  if (major < 3 || major > 4) return null
  const flags = bytes[5]
  const tagEnd = Math.min(bytes.length, 10 + readSynchsafe(bytes, 6))
  let p = 10
  if ((flags & 0x40) !== 0 && p + 4 <= tagEnd) {
    const extSize = major === 4 ? readSynchsafe(bytes, p) : readUint32(bytes, p)
    p += Math.max(4, extSize)
  }
  const frames: Id3FrameRaw[] = []
  while (p + 10 <= tagEnd) {
    if (bytes[p] === 0 && bytes[p + 1] === 0 && bytes[p + 2] === 0 && bytes[p + 3] === 0) break
    const frame = findFrameEnd(bytes, p, tagEnd, major)
    if (!frame) break
    const id = String.fromCharCode(bytes[p], bytes[p + 1], bytes[p + 2], bytes[p + 3])
    frames.push({ id, bytes: bytes.slice(p, p + frame.headerLen + frame.size) })
    p += frame.headerLen + frame.size
  }
  return { major, flags, frames }
}

function writeSynchsafe(n: number): Uint8Array {
  return new Uint8Array([(n >> 21) & 0x7f, (n >> 14) & 0x7f, (n >> 7) & 0x7f, n & 0x7f])
}

/** UTF-16LE 带 BOM（ID3 编码字节 1）；TextEncoder 只出 UTF-8，故手工按码元小端编码 */
function encodeUtf16Le(text: string): Uint8Array {
  const out = new Uint8Array(2 + text.length * 2)
  out[0] = 0xff
  out[1] = 0xfe
  for (let i = 0; i < text.length; i++) {
    const code = text.charCodeAt(i)
    out[2 + i * 2] = code & 0xff
    out[3 + i * 2] = code >> 8
  }
  return out
}

function buildTextFrame(id: string, text: string, major: number): Uint8Array {
  // v2.4 用 UTF-8（编码 3），v2.3 用带 BOM 的 UTF-16（编码 1）
  const payload = major === 4 ? new Uint8Array([3, ...new TextEncoder().encode(text)]) : new Uint8Array([1, ...encodeUtf16Le(text)])
  const header = new Uint8Array(10)
  header.set([...id].map((c) => c.charCodeAt(0)), 0)
  header.set(major === 4 ? writeSynchsafe(payload.length) : new Uint8Array([payload.length >>> 24, (payload.length >>> 16) & 0xff, (payload.length >>> 8) & 0xff, payload.length & 0xff]), 4)
  const out = new Uint8Array(10 + payload.length)
  out.set(header, 0)
  out.set(payload, 10)
  return out
}

/**
 * 写回文本标签，返回新的文件字节（不修改入参）
 * - 空字符串 = 删除该帧；未给出的字段（undefined）= 删除（调用方应传当前值以保留）
 * - 四个文本帧以外的帧（封面等）按原始字节保留；标签的扩展头/页脚与反同步/压缩标志不保留
 * - 无标签的文件新建 ID3v2.3 标签；原有标签保持原版本
 */
export function writeId3Tag(bytes: Uint8Array, tags: Id3Tags): Uint8Array {
  const existing = listId3Frames(bytes)
  const major = existing ? existing.major : 3
  if (existing && existing.flags & 0x80) throw new Error('带反同步标志的 ID3 标签暂不支持写回')
  const kept = existing ? existing.frames.filter((f) => !TEXT_FRAME_IDS.has(f.id)) : []
  const fresh: Uint8Array[] = []
  const add = (id: string, value: string | undefined): void => {
    const text = (value ?? '').trim()
    if (text) fresh.push(buildTextFrame(id, text, major))
  }
  add('TIT2', tags.title)
  add('TPE1', tags.artist)
  add('TALB', tags.album)
  add(major === 4 ? 'TDRC' : 'TYER', tags.year)
  const all = [...kept, ...fresh.map((bytes) => ({ bytes }))]
  const bodyLength = all.reduce((acc, f) => acc + f.bytes.length, 0)
  if (bodyLength >= 2 ** 28) throw new Error('标签体积超过 ID3 上限')
  const out = new Uint8Array(10 + bodyLength + (bytes.length - id3TotalSize(bytes)))
  out.set([0x49, 0x44, 0x33, major, 0, 0], 0)
  out.set(writeSynchsafe(bodyLength), 6)
  let p = 10
  for (const f of all) {
    out.set(f.bytes, p)
    p += f.bytes.length
  }
  out.set(bytes.subarray(id3TotalSize(bytes)), p)
  return out
}

/** 是否 MP3 文件（按 MIME 或扩展名；写回只支持 MP3 的 ID3v2 标签） */
export function isMp3File(file: File): boolean {
  return file.type === 'audio/mpeg' || /\.mp3$/i.test(file.name)
}

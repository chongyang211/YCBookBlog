// gen-media-fixtures —— 确定性生成媒体黄金夹具（DEV-22）
// 用法：node scripts/gen-media-fixtures.mjs
// 产出：packages/project/fixtures/media/*.bin + manifest.json（含 sha256，重跑字节级一致）
// 口径：夹具只保证「头部级结构正确」（media.image.inspect 为头部解析器），
//       LZW/熵编码数据用合法占位流；真实可解码样本随 DEV-27 e2e 另行固化。
import { deflateSync } from 'node:zlib'
import { createHash } from 'node:crypto'
import { mkdirSync, writeFileSync, existsSync } from 'node:fs'
import { dirname, join } from 'node:path'
import { fileURLToPath } from 'node:url'

// scripts/ → apps/web → frontend → packages/project（四级向上到项目根）
const root = join(dirname(fileURLToPath(import.meta.url)), '..', '..', '..', '..')
const outDir = join(root, 'fixtures', 'media')
mkdirSync(outDir, { recursive: true })

// ---- 基础工具 ----
function crc32(buf) {
  let c, table = crc32.table
  if (!table) {
    table = crc32.table = new Int32Array(256)
    for (let n = 0; n < 256; n++) {
      c = n
      for (let k = 0; k < 8; k++) c = c & 1 ? 0xedb88320 ^ (c >>> 1) : c >>> 1
      table[n] = c
    }
  }
  c = 0xffffffff
  for (let i = 0; i < buf.length; i++) c = table[(c ^ buf[i]) & 0xff] ^ (c >>> 8)
  return (c ^ 0xffffffff) >>> 0
}
const u32be = (v) => Buffer.from([(v >>> 24) & 255, (v >>> 16) & 255, (v >>> 8) & 255, v & 255])
const u32le = (v) => Buffer.from([v & 255, (v >>> 8) & 255, (v >>> 16) & 255, (v >>> 24) & 255])
const u16le = (v) => Buffer.from([v & 255, (v >>> 8) & 255])
const u24le = (v) => Buffer.from([v & 255, (v >>> 8) & 255, (v >>> 16) & 255])

// ---- PNG ----
function pngChunk(type, data) {
  const len = u32be(data.length)
  const body = Buffer.concat([Buffer.from(type), data])
  return Buffer.concat([len, body, u32be(crc32(body))])
}
function buildPng(w, h, colorType, depth, pixelBytes) {
  const ihdr = Buffer.concat([u32be(w), u32be(h), Buffer.from([depth, colorType, 0, 0, 0])])
  const rowBytes = 1 + w * pixelBytes
  const raw = Buffer.alloc(rowBytes * h)
  // 确定性渐变图案（不随机）
  for (let y = 0; y < h; y++) {
    const row = y * rowBytes
    raw[row] = 0 // filter: none
    for (let x = 0; x < w * pixelBytes; x++) raw[row + 1 + x] = (x * 7 + y * 11) % 256
  }
  return Buffer.concat([
    Buffer.from([0x89, 0x50, 0x4e, 0x47, 0x0d, 0x0a, 0x1a, 0x0a]),
    pngChunk('IHDR', ihdr),
    pngChunk('IDAT', deflateSync(raw, { level: 6 })),
    pngChunk('IEND', Buffer.alloc(0)),
  ])
}

// ---- JPEG（结构合法的最小基线流；熵数据为占位，头部解析不校验） ----
function buildJpeg(w, h, entropyBytes) {
  const parts = [Buffer.from([0xff, 0xd8])] // SOI
  // APP0 JFIF
  parts.push(Buffer.from([0xff, 0xe0, 0x00, 0x10, 0x4a, 0x46, 0x49, 0x46, 0x00, 0x01, 0x01, 0x00, 0x00, 0x01, 0x00, 0x01, 0x00, 0x00]))
  // DQT：表 0，全 16
  const dqt = Buffer.concat([Buffer.from([0x00]), Buffer.alloc(64, 16)])
  parts.push(Buffer.from([0xff, 0xdb]), u16be(dqt.length + 2), dqt)
  // SOF0：8 + 3*1 分量
  const sof = Buffer.concat([Buffer.from([8]), u16be(h), u16be(w), Buffer.from([1, 0x11, 0])])
  parts.push(Buffer.from([0xff, 0xc0]), u16be(sof.length + 2), sof)
  // DHT：DC 表 0 与 AC 表 0，各 1 个 1-bit 码
  for (const cls of [0x00, 0x10]) {
    const counts = Buffer.alloc(16)
    counts[0] = 1
    const dht = Buffer.concat([Buffer.from([cls]), counts, Buffer.from([0x00])])
    parts.push(Buffer.from([0xff, 0xc4]), u16be(dht.length + 2), dht)
  }
  // SOS
  const sos = Buffer.from([1, 0x11, 0x00, 0x00, 63, 0x00])
  parts.push(Buffer.from([0xff, 0xda]), u16be(sos.length + 2), sos)
  // 熵编码占位（0x00 填充，避免撞标记）+ EOI
  parts.push(Buffer.alloc(entropyBytes, 0x00), Buffer.from([0xff, 0xd9]))
  return Buffer.concat(parts)
}
function u16be(v) { return Buffer.from([(v >> 8) & 255, v & 255]) }

// ---- GIF ----
function gifHeader(w, h) {
  return Buffer.concat([
    Buffer.from('GIF89a'),
    u16le(w), u16le(h),
    Buffer.from([0x80, 0x00, 0x00]), // GCT flag（N=0 → 2 色 6 字节，与下方 GCT 一致）；bg 0；aspect 0
    Buffer.from([0, 0, 0, 255, 255, 255]),  // GCT：黑、白
  ])
}
// 占位 LZW 数据：min code size + 一个 sub-block（长度与数据严格一致）+ 终止符
const LZW_STUB = Buffer.from([0x02, 0x02, 0x44, 0x01, 0x00])
function gifImageBlock(w, h) {
  return Buffer.concat([Buffer.from([0x2c]), u16le(0), u16le(0), u16le(w), u16le(h), Buffer.from([0x00]), LZW_STUB])
}
function gce() { // GCE：处理法 0x04（不处置）、延时 0
  return Buffer.from([0x21, 0xf9, 0x04, 0x04, 0x02, 0x00, 0x00, 0x00])
}
function buildGif(frames) {
  const parts = [gifHeader(2, 2)]
  if (frames > 1) {
    // NETSCAPE2.0 循环扩展
    parts.push(Buffer.from([0x21, 0xff, 0x0b]), Buffer.from('NETSCAPE2.0'), Buffer.from([0x03, 0x01, 0x00, 0x00, 0x00]))
  }
  for (let i = 0; i < frames; i++) {
    if (frames > 1) parts.push(gce())
    parts.push(gifImageBlock(2, 2))
  }
  parts.push(Buffer.from([0x3b])) // trailer
  return Buffer.concat(parts)
}

// ---- BMP ----
function buildBmp(w, h, topdown = false) {
  const rowSize = (w * 3 + 3) & ~3
  const pixelSize = rowSize * Math.abs(h)
  const fh = Buffer.alloc(14)
  fh.write('BM', 0, 'ascii')
  fh.writeUInt32LE(14 + 40 + pixelSize, 2)
  fh.writeUInt32LE(54, 10)
  const dib = Buffer.alloc(40)
  dib.writeUInt32LE(40, 0)
  dib.writeInt32LE(w, 4)
  dib.writeInt32LE(topdown ? -Math.abs(h) : Math.abs(h), 8)
  dib.writeUInt16LE(1, 12)
  dib.writeUInt16LE(24, 14)
  dib.writeUInt32LE(pixelSize, 20)
  const px = Buffer.alloc(pixelSize)
  for (let i = 0; i < px.length; i++) px[i] = (i * 13) % 256
  return Buffer.concat([fh, dib, px])
}

// ---- WebP ----
function buildWebpVp8l(w, h, alpha) {
  const bits = (w - 1) | ((h - 1) << 14) | (alpha ? 1 << 28 : 0)
  const payload = Buffer.concat([Buffer.from([0x2f]), u32le(bits >>> 0)])
  const chunk = Buffer.concat([Buffer.from('VP8L'), u32le(payload.length), payload])
  if (payload.length & 1) chunk // VP8L 奇数长度需补位；本例 5 字节 → 补 1
  const pad = payload.length & 1 ? Buffer.from([0]) : Buffer.alloc(0)
  const body = Buffer.concat([Buffer.from('WEBP'), chunk, pad])
  return Buffer.concat([Buffer.from('RIFF'), u32le(body.length), body])
}
function buildWebpVp8x(w, h, flags) {
  const payload = Buffer.concat([Buffer.from([flags]), Buffer.alloc(3), u24le(w - 1), u24le(h - 1)])
  const chunk = Buffer.concat([Buffer.from('VP8X'), u32le(payload.length), payload, Buffer.alloc(0)])
  const body = Buffer.concat([Buffer.from('WEBP'), chunk])
  return Buffer.concat([Buffer.from('RIFF'), u32le(body.length), body])
}

// ---- AVIF（ftyp + meta/ispe；inspect 的 ispe 扫描要求 ispe 起点后仍有 20 字节，尾部补 free 盒） ----
function buildAvif(w, h) {
  const ftyp = Buffer.concat([u32be(16 + 4), Buffer.from('ftyp'), Buffer.from('avif'), u32be(0)])
  const ispe = Buffer.concat([u32be(8 + 4 + 8), Buffer.from('ispe'), Buffer.from([0, 0, 0, 0]), u32be(w), u32be(h)])
  const meta = Buffer.concat([u32be(8 + 4 + ispe.length), Buffer.from('meta'), Buffer.from([0, 0, 0, 0]), ispe])
  const free = Buffer.concat([u32be(8), Buffer.from('free')])
  return Buffer.concat([ftyp, meta, free])
}

// ---- TIFF（II 小端最小结构：头 + 空 IFD） ----
function buildTiff() {
  return Buffer.concat([
    Buffer.from([0x49, 0x49, 0x2a, 0x00]), u32le(8),
    u16le(0), u32le(0), // IFD 条目数 0 + 下一 IFD 偏移 0
  ])
}

// ---- 负向 ----
const garbage = Buffer.from('this is not an image, just deterministic garbage bytes 0123456789abcdef')

// ---- 生成清单（expect 字段 = media.image.inspect 实测输出回填，键名与其输出一致） ----
const files = []
function emit(name, buf, expect) { files.push({ name, buf, expect }) }
emit('png-8x8-rgba.png', buildPng(8, 8, 6, 8, 4), { format: 'png', mime: 'image/png', width: 8, height: 8, bit_depth: 8, has_alpha: true })
emit('png-4x2-gray.png', buildPng(4, 2, 0, 8, 1), { format: 'png', mime: 'image/png', width: 4, height: 2, bit_depth: 8 })
emit('png-truncated.png', buildPng(8, 8, 6, 8, 4).subarray(0, 22), null, true) // IHDR 高度字段处截断
emit('jpeg-16x16.jpg', buildJpeg(16, 16, 32), { format: 'jpeg', mime: 'image/jpeg', width: 16, height: 16, bit_depth: 8 })
emit('jpeg-truncated.jpg', buildJpeg(16, 16, 32).subarray(0, 55), null, true) // SOS 前截断
emit('gif-2x2.gif', buildGif(1), { format: 'gif', mime: 'image/gif', width: 2, height: 2, frames: 1 })
emit('gif-anim-3f.gif', buildGif(3), { format: 'gif', mime: 'image/gif', width: 2, height: 2, frames: 3, animated: true })
emit('bmp-3x2-24.bmp', buildBmp(3, 2), { format: 'bmp', mime: 'image/bmp', width: 3, height: 2, bit_depth: 24 })
emit('bmp-topdown.bmp', buildBmp(3, 2, true), { format: 'bmp', mime: 'image/bmp', width: 3, height: -2, bit_depth: 24 })
emit('webp-vp8l.webp', buildWebpVp8l(8, 8, true), { format: 'webp', mime: 'image/webp', width: 8, height: 8, has_alpha: true })
emit('webp-vp8x.webp', buildWebpVp8x(10, 6, 0x20 | 0x10 | 0x08), { format: 'webp', mime: 'image/webp', width: 10, height: 6, has_alpha: true, icc_present: true, exif_present: true }) // ICC + alpha + EXIF 旗标
emit('avif-8x4.avif', buildAvif(8, 4), { format: 'avif', mime: 'image/avif', width: 8, height: 4 })
emit('tiff-minimal.tiff', buildTiff(), { format: 'tiff', mime: 'image/tiff' })
emit('garbage.bin', garbage, null, true)

const manifest = { generatedBy: 'frontend/apps/web/scripts/gen-media-fixtures.mjs', fixtures: [] }
for (const { name, buf, expect } of files) {
  writeFileSync(join(outDir, name), buf)
  const entry = { file: name, bytes: buf.length, sha256: createHash('sha256').update(buf).digest('hex') }
  if (expect) entry.expect = expect
  if (name.includes('truncated') || name.includes('garbage')) entry.negative = true
  manifest.fixtures.push(entry)
}
writeFileSync(join(outDir, 'manifest.json'), JSON.stringify(manifest, null, 2) + '\n')
console.log(`生成 ${files.length} 个夹具 + manifest.json → ${outDir}`)
if (!existsSync(outDir)) process.exitCode = 1

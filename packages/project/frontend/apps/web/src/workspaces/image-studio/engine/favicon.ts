// image-studio/engine/favicon —— 图标生成（DEV-17 批次一）
// 多尺寸 PNG（16/32/48/64/128/180/192/512）+ favicon.ico（PNG-in-ICO 自写封装，16/32/48/64 四档，Q6）
// 字节封装为纯函数，单测手算头对拍；位图绘制在调用方（Canvas）

import { outputName } from './types'

/** PNG 全尺寸档位（zip 内容） */
export const FAVICON_PNG_SIZES = [16, 32, 48, 64, 128, 180, 192, 512] as const

/** 进入 ICO 的档位（≤256 合法；Q6 拍板四档） */
export const FAVICON_ICO_SIZES = [16, 32, 48, 64] as const

/** ICO 文件头 6 字节：reserved=0、type=1（图标）、count */
export function icoHeader(count: number): Uint8Array {
  const h = new Uint8Array(6)
  const cnt = Math.min(0xffff, Math.max(1, count))
  h[0] = 0
  h[1] = 0
  h[2] = 1 // type: icon
  h[3] = 0
  h[4] = cnt & 0xff
  h[5] = (cnt >> 8) & 0xff
  return h
}

/** 目录项 16 字节：宽/高（256 记 0）/色板 0/保留 0/planes=1/bpp=32/数据长度/数据偏移（均小端） */
export function icoDirectoryEntry(size: number, byteLength: number, offset: number): Uint8Array {
  const e = new Uint8Array(16)
  const s = Math.min(256, Math.max(1, Math.round(size)))
  e[0] = s === 256 ? 0 : s // width
  e[1] = s === 256 ? 0 : s // height
  e[2] = 0 // palette
  e[3] = 0 // reserved
  e[4] = 1 // planes
  e[5] = 0
  e[6] = 32 // bpp
  e[7] = 0
  const dv = new DataView(e.buffer)
  dv.setUint32(8, byteLength, true)
  dv.setUint32(12, offset, true)
  return e
}

/** 拼 ICO：头 + 逐项目录 + PNG 数据依次接尾 */
export function buildIco(entries: Array<{ size: number; png: Uint8Array }>): Uint8Array {
  if (entries.length === 0) throw new Error('ICO 至少需要一个尺寸')
  const header = icoHeader(entries.length)
  const dirSize = 16 * entries.length
  let offset = header.length + dirSize
  const dir: Uint8Array[] = []
  const bodies: Uint8Array[] = []
  for (const it of entries) {
    dir.push(icoDirectoryEntry(it.size, it.png.length, offset))
    bodies.push(it.png)
    offset += it.png.length
  }
  const total = offset
  const out = new Uint8Array(total)
  out.set(header, 0)
  let p = header.length
  for (const d of dir) {
    out.set(d, p)
    p += 16
  }
  for (const b of bodies) {
    out.set(b, p)
    p += b.length
  }
  return out
}

/** ICO 文件名（输入名去掉扩展） */
export function icoName(input: string): string {
  return outputName(input, 'favicon', 'image/x-icon').replace(/-favicon\.bin$/, '.ico')
}

/** PNG 输出名：{base}-{size}.png */
export function pngName(input: string, size: number): string {
  const dot = input.lastIndexOf('.')
  const base = dot > 0 ? input.slice(0, dot) : input
  return `${base}-${size}.png`
}

/** 圆角与透明底选项（绘制口径，Q6） */
export interface FaviconStyle {
  /** 圆角半径比例 0..0.5（相对短边）；0=直角 */
  roundRatio: number
  /** false=透明底（PNG 保留 alpha），true=白底衬底（转 ICO 前展平） */
  opaque: boolean
}

// media/engine/l1/image —— 图片域 L1 类型化封装（DEV-26）
// 滤镜像素链 + 锐化（模糊走 CSS 不在 L1）；输入输出为 RGBA 字节（Uint8ClampedArray 内容口径）
import { createMediaError } from '../../core/errors'
import type { FilterParams } from '../../../workspaces/image-studio/engine/filters'
import type { L1Session } from './session'

function fail(rc: number, op: string): never {
  if (rc === -1) throw createMediaError('OUT_OF_MEMORY', `${op}: 输出缓冲不足`)
  throw createMediaError('PARAM_INVALID', `${op}: rc=${rc}`)
}

function paramsToF32(p: FilterParams): Float32Array {
  // 顺序：brightness/contrast/saturation/hue/temperature/grayscale/sepia/invert/blur/sharpen
  return Float32Array.from([
    p.brightness, p.contrast, p.saturation, p.hue,
    p.temperature, p.grayscale, p.sepia, p.invert, 0, 0,
  ])
}

/** 滤镜像素链（返回新数组；byteLen 必须为 4 倍数） */
export function l1Filter(session: L1Session, rgba: Uint8ClampedArray, p: FilterParams): Uint8ClampedArray {
  if (rgba.length % 4 !== 0) throw createMediaError('PARAM_INVALID', 'filter: RGBA 长度非 4 倍数')
  session.reset()
  const dataPtr = session.writeU8(new Uint8Array(rgba.buffer, rgba.byteOffset, rgba.length))
  const paramPtr = session.writeF32(paramsToF32(p))
  const rc = session.call('box_media_image_filter', dataPtr, rgba.length, paramPtr)
  if (rc < 0) fail(rc, 'filter')
  return new Uint8ClampedArray(session.readU8(dataPtr, rgba.length))
}

/** 锐化（返回新数组；对齐 applySharpen：先拷贝原缓冲保住 alpha，C 侧原地覆写 RGB 三通道） */
export function l1Sharpen(session: L1Session, rgba: Uint8ClampedArray, width: number, height: number, amount: number): Uint8ClampedArray {
  if (amount <= 0 || width < 1 || height < 1) return rgba
  session.reset()
  const srcPtr = session.writeU8(new Uint8Array(rgba.buffer, rgba.byteOffset, rgba.length))
  const outPtr = session.writeU8(new Uint8Array(rgba.buffer, rgba.byteOffset, rgba.length))
  const rc = session.call('box_media_image_sharpen', outPtr, srcPtr, width, height, amount)
  if (rc < 0) fail(rc, 'sharpen')
  return new Uint8ClampedArray(session.readU8(outPtr, rgba.length))
}

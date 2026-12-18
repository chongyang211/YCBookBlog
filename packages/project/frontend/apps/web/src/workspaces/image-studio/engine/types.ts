// image-studio/engine/types —— 图片工坊引擎类型（DEV-13 批次一，Canvas 快路径）

export interface ImageMeta {
  ok?: boolean
  format?: string
  mime?: string
  width?: number
  height?: number
  bit_depth?: number
  has_alpha?: boolean
  animated?: boolean
  frames?: number
  progressive?: boolean
  orientation?: number
  icc_present?: boolean
  exif?: {
    make?: string
    model?: string
    date_time?: string
    date_time_original?: string
    exposure?: number
    f_number?: number
    iso?: number
    focal_length?: number
    gps?: { present: boolean; lat?: number; lon?: number }
  }
  error?: string
}

export interface ImageResultItem {
  /** 输入文件名 */
  name: string
  /** 输出文件名（-{op}.{ext}） */
  outName: string
  blob: Blob
  mime: string
  inputBytes: number
  outputBytes: number
  width?: number
  height?: number
  elapsedMs: number
}

export interface ImageRunHooks {
  signal?: AbortSignal
  /** 每项开始：index/总数 */
  onItemStart?: (index: number, total: number, name: string) => void
  /** 每项完成 */
  onItemDone?: (index: number, item: ImageResultItem) => void
  /** 每项失败（不阻塞其余项） */
  onItemError?: (index: number, name: string, error: string) => void
}

export type ImageOp = 'compress' | 'convert' | 'adjust' | 'clearExif'

export interface CompressParams {
  quality: number // 1-100
  format: 'auto' | 'image/jpeg' | 'image/webp' | 'image/png'
}

export interface ConvertParams {
  format: 'image/png' | 'image/jpeg' | 'image/webp'
}

export type CropRatio = '' | '1:1' | '4:3' | '16:9' | '3:4' | '9:16' | 'custom'

/** 自由裁剪矩形（归一化 0-1，B2-T2） */
export interface CropRect {
  x: number
  y: number
  w: number
  h: number
}

export interface AdjustParams {
  resizeMode: 'none' | 'percent' | 'longEdge' | 'custom'
  percent: number
  longEdge: number
  width: number
  height: number
  allowUpscale: boolean
  cropRatio: CropRatio
  /** 自由裁剪矩形，cropRatio === 'custom' 时生效（与比例裁切互斥） */
  cropRect: CropRect | null
  rotate: 0 | 90 | 180 | 270
  flipH: boolean
  flipV: boolean
}

/** 画布编码能力（启动实测） */
export interface ImageCaps {
  available: boolean
  createImageBitmap: boolean
  encode: string[] // 实测可编码的 MIME
}

export function outputName(input: string, op: string, mime: string): string {
  const dot = input.lastIndexOf('.')
  const base = dot > 0 ? input.slice(0, dot) : input
  const ext =
    mime === 'image/png' ? 'png' : mime === 'image/webp' ? 'webp' : mime === 'image/jpeg' ? 'jpg' : 'bin'
  return `${base}-${op}.${ext}`
}

// video-studio/engine/transform —— 帧变换管线（DEV-18 批一）
// 裁剪/旋转/翻转/分辨率缩放/竖屏三模式/水印 逐帧 canvas 变换 → VideoSampleSource 重编码
// plan 纯函数（单测覆盖）；绘制与编排依赖 Canvas/mediabunny（真机路径）
// 音频轨：speedRate=1 时逐包拷贝（复用 DEV-16 merge 模式）；变速走 speed-video.ts（批二）

import type { VideoRunHooks, VideoContainer } from './types'
import { containerMime } from './types'
import { loadMediabunny, openInput, disposeMedia, createOutput } from './media-engine'

export type PadMode = 'blur' | 'solid' | 'cover'

export interface CropRectNorm {
  /** 归一化 0-1 */
  x: number
  y: number
  w: number
  h: number
}

export interface TransformParams {
  /** 归一化裁剪矩形（null=不裁剪） */
  crop: CropRectNorm | null
  rotate: 0 | 90 | 180 | 270
  flipH: boolean
  flipV: boolean
  /** 竖屏适配/缩放目标（null=保持源尺寸） */
  target: { width: number; height: number; pad: PadMode; bgColor: string } | null
}

export type CropRatio = 'free' | '16:9' | '9:16' | '1:1' | '4:3'

/** 纯函数：比例预设 → 源内最大居中裁剪矩形（自由=null 保持手填） */
export function ratioCropRect(srcW: number, srcH: number, ratio: CropRatio): CropRectNorm | null {
  if (ratio === 'free' || srcW <= 0 || srcH <= 0) return null
  const sep = ratio.indexOf(':')
  const rw = Number(ratio.slice(0, sep))
  const rh = Number(ratio.slice(sep + 1))
  if (!(rw > 0) || !(rh > 0)) return null
  const target = rw / rh
  let w = 1
  let h = 1
  if (srcW / srcH > target) w = (target * srcH) / srcW
  else h = srcW / target / srcH
  return { x: (1 - w) / 2, y: (1 - h) / 2, w, h }
}

/** 变换计划（纯数据，单测口径） */
export interface TransformPlan {
  outW: number
  outH: number
  /** 源裁剪像素矩形 */
  crop: { sx: number; sy: number; sw: number; sh: number }
  /** 源区域按旋转前方向绘制的尺寸（含缩放） */
  drawW: number
  drawH: number
  /** 背景模式（仅 target.pad=blur/solid 时非 null） */
  bg: 'blur' | 'solid' | null
  bgColor: string
}

/** 归一化裁剪 → 源像素矩形（越界钳制，与 image-studio normCropRect 同口径） */
export function normCrop(srcW: number, srcH: number, rect: CropRectNorm | null): { sx: number; sy: number; sw: number; sh: number } {
  if (!rect) return { sx: 0, sy: 0, sw: srcW, sh: srcH }
  const nx = Math.min(1, Math.max(0, rect.x))
  const ny = Math.min(1, Math.max(0, rect.y))
  const nw = Math.min(1 - nx, Math.max(0, rect.w))
  const nh = Math.min(1 - ny, Math.max(0, rect.h))
  if (nw <= 0 || nh <= 0 || srcW <= 0 || srcH <= 0) return { sx: 0, sy: 0, sw: srcW, sh: srcH }
  return {
    sx: Math.round(nx * srcW),
    sy: Math.round(ny * srcH),
    sw: Math.max(1, Math.round(nw * srcW)),
    sh: Math.max(1, Math.round(nh * srcH)),
  }
}

/** 变换计划：裁剪 → 旋转互换 → 目标缩放（contain/cover） */
export function planTransform(srcW: number, srcH: number, params: TransformParams): TransformPlan {
  const crop = normCrop(srcW, srcH, params.crop)
  const rotSwap = params.rotate === 90 || params.rotate === 270
  const rotW = rotSwap ? crop.sh : crop.sw
  const rotH = rotSwap ? crop.sw : crop.sh
  let drawW = rotW
  let drawH = rotH
  let outW = rotW
  let outH = rotH
  let bg: 'blur' | 'solid' | null = null
  let bgColor = '#000000'
  const t = params.target
  if (t && t.width > 0 && t.height > 0) {
    outW = Math.round(t.width)
    outH = Math.round(t.height)
    if (t.pad === 'cover') {
      const scale = Math.max(outW / rotW, outH / rotH)
      drawW = rotW * scale
      drawH = rotH * scale
    } else {
      const scale = Math.min(outW / rotW, outH / rotH)
      drawW = rotW * scale
      drawH = rotH * scale
      bg = t.pad
      bgColor = t.bgColor
    }
  }
  return { outW, outH, crop, drawW, drawH, bg, bgColor }
}

/** 按计划把一帧画到目标画布（画布尺寸须等于 plan.outW×outH） */
export function drawTransformed(
  ctx: CanvasRenderingContext2D,
  draw: CanvasImageSource,
  plan: TransformPlan,
  params: TransformParams,
): void {
  ctx.clearRect(0, 0, plan.outW, plan.outH)
  // 背景（横转竖 blur/solid 模式）
  if (plan.bg === 'solid') {
    ctx.fillStyle = plan.bgColor
    ctx.fillRect(0, 0, plan.outW, plan.outH)
  } else if (plan.bg === 'blur') {
    // 背景层：裁剪区域放大到 cover 并模糊
    const coverScale = Math.max(plan.outW / plan.crop.sw, plan.outH / plan.crop.sh)
    const bw = plan.crop.sw * coverScale
    const bh = plan.crop.sh * coverScale
    ctx.save()
    ctx.filter = `blur(${Math.max(8, Math.round(plan.outW / 40))}px)`
    ctx.drawImage(draw, plan.crop.sx, plan.crop.sy, plan.crop.sw, plan.crop.sh, (plan.outW - bw) / 2, (plan.outH - bh) / 2, bw, bh)
    ctx.restore()
  }
  // 前景层：旋转/翻转围绕画布中心
  ctx.save()
  ctx.imageSmoothingQuality = 'high'
  ctx.translate(plan.outW / 2, plan.outH / 2)
  ctx.rotate((params.rotate * Math.PI) / 180)
  ctx.scale(params.flipH ? -1 : 1, params.flipV ? -1 : 1)
  ctx.drawImage(draw, plan.crop.sx, plan.crop.sy, plan.crop.sw, plan.crop.sh, -plan.drawW / 2, -plan.drawH / 2, plan.drawW, plan.drawH)
  ctx.restore()
}

/* ---- 水印层：预渲染画布按九宫格/平铺画到帧上（复用 image-studio 纯函数） ---- */

export function drawWatermarkLayer(
  ctx: CanvasRenderingContext2D,
  wmCanvas: HTMLCanvasElement,
  common: import('../../image-studio/engine/watermark').WatermarkCommonParams,
): void {
  const { anchorPosition, tilePositions } = watermarkFns
  const positions =
    common.tileSpacing > 0
      ? tilePositions(ctx.canvas.width, ctx.canvas.height, wmCanvas.width, wmCanvas.height, common.tileSpacing, common.margin)
      : [anchorPosition(common.grid, ctx.canvas.width, ctx.canvas.height, wmCanvas.width, wmCanvas.height, common.offsetX, common.offsetY, common.margin)]
  ctx.save()
  ctx.globalAlpha = Math.min(1, Math.max(0, common.opacity / 100))
  for (const pos of positions) {
    if (common.rotation !== 0) {
      ctx.save()
      ctx.translate(pos.x + wmCanvas.width / 2, pos.y + wmCanvas.height / 2)
      ctx.rotate((common.rotation * Math.PI) / 180)
      ctx.drawImage(wmCanvas, -wmCanvas.width / 2, -wmCanvas.height / 2)
      ctx.restore()
    } else {
      ctx.drawImage(wmCanvas, pos.x, pos.y)
    }
  }
  ctx.restore()
}

// 惰性引用（避免顶层 await/循环依赖语义问题）
import * as watermarkFns from '../../image-studio/engine/watermark'

/* ---- 帧管线编排：解码 → 变换 → 重编码 ---- */

export interface TransformRunOptions {
  file: Blob
  params: TransformParams
  container: VideoContainer
  codec: 'avc' | 'vp9' | 'vp8' | 'av1'
  bitrateKbps: number
  /** 预渲染水印画布（与 common 成对提供） */
  watermarkCanvas?: HTMLCanvasElement | null
  watermark?: import('../../image-studio/engine/watermark').WatermarkCommonParams | null
  hooks?: VideoRunHooks
}

/** 帧管线执行（视频重编码 + 音频逐包拷贝；变速另走 speed-video.ts） */
export async function runVideoTransform(opts: TransformRunOptions): Promise<Blob> {
  const m = await loadMediabunny()
  const input = await openInput(opts.file)
  try {
    const vTrack = await input.getPrimaryVideoTrack()
    if (!vTrack) throw new Error('该文件没有视频轨')
    if (!(await vTrack.canDecode())) throw new Error('当前环境无法解码该视频编码（可尝试换端或换浏览器）')
    const aTrack = await input.getPrimaryAudioTrack()
    const srcW = await vTrack.getDisplayWidth()
    const srcH = await vTrack.getDisplayHeight()
    if (!srcW || !srcH) throw new Error('无法读取视频尺寸')
    const plan0 = planTransform(srcW, srcH, opts.params)

    const { output, target } = await createOutput(opts.container)
    const vSource = new m.VideoSampleSource({ codec: opts.codec, bitrate: opts.bitrateKbps * 1000 })
    output.addVideoTrack(vSource)

    // 音频轨逐包拷贝（变速不由本函数处理）
    let audioSource: InstanceType<typeof m.EncodedAudioPacketSource> | null = null
    if (aTrack) {
      const aCodec = await aTrack.getCodec()
      if (aCodec) audioSource = new m.EncodedAudioPacketSource(aCodec as never)
      if (audioSource) output.addAudioTrack(audioSource as never)
    }
    await output.start()

    const duration = (await input.getDurationFromMetadata()) ?? 0
    const sink = new m.VideoSampleSink(vTrack as never)
    const canvas = document.createElement('canvas')
    canvas.width = plan0.outW
    canvas.height = plan0.outH
    const ctx = canvas.getContext('2d')!
    let lastFrac = 0
    for await (const sample of sink.samples()) {
      opts.hooks?.signal?.throwIfAborted()
      // 首帧尺寸可能与轨道声明不同：重建计划与画布
      const w = sample.displayWidth || sample.codedWidth
      const h = sample.displayHeight || sample.codedHeight
      if (w !== srcW || h !== srcH) {
        const p = planTransform(w, h, opts.params)
        if (canvas.width !== p.outW || canvas.height !== p.outH) {
          canvas.width = p.outW
          canvas.height = p.outH
        }
        drawTransformed(ctx, sample.toCanvasImageSource() as CanvasImageSource, p, opts.params)
      } else {
        drawTransformed(ctx, sample.toCanvasImageSource() as CanvasImageSource, plan0, opts.params)
      }
      if (opts.watermarkCanvas && opts.watermark) drawWatermarkLayer(ctx, opts.watermarkCanvas, opts.watermark)
      const out = new m.VideoSample(canvas, { timestamp: sample.timestamp, duration: sample.duration })
      sample.close()
      await vSource.add(out)
      out.close()
      if (duration > 0) {
        const frac = 0.1 + Math.min(0.88, (sample.timestamp / duration) * 0.88)
        if (frac - lastFrac > 0.01) {
          lastFrac = frac
          opts.hooks?.onProgress?.(frac, '逐帧变换重编码中…')
        }
      }
    }

    // 音频逐包拷贝
    if (audioSource && aTrack) {
      const sinkA = new m.EncodedPacketSink(aTrack as never)
      const config = (aTrack as { decoderConfig?: unknown }).decoderConfig
      let first = true
      for await (const packet of sinkA.packets()) {
        opts.hooks?.signal?.throwIfAborted()
        if (first) {
          await audioSource.add(packet, { decoderConfig: config } as never)
          first = false
        } else {
          await audioSource.add(packet)
        }
      }
    }

    opts.hooks?.onProgress?.(0.98, '封装输出中…')
    await output.finalize()
    if (!target.buffer) throw new Error('输出为空')
    opts.hooks?.onProgress?.(1, '完成')
    return new Blob([target.buffer], { type: containerMime(opts.container) })
  } finally {
    disposeMedia(input)
  }
}

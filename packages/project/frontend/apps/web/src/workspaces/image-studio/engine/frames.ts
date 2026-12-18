// image-studio/engine/frames —— 动图拆帧 / 序列帧合成 GIF（DEV-20）
// 拆帧：浏览器原生 ImageDecoder 逐帧解码 GIF/APNG/WebP 动图（mediabunny 不支持动图解码，见 spec §8 Q4）
// 合成：多张图片按文件名自然排序 → gifenc 编码（复用 DEV-18 的依赖，不新增）
// 纯函数与需要浏览器 API 的编排函数分开放置，前者可直接单测

export const FRAME_LIMITS = { frames: 300, edge: 2048 } as const
export const ANIMATE_LIMITS = { fpsMin: 1, fpsMax: 25, widthMax: 800, framesMax: 300 } as const

/** 帧文件名：原名_001.png（三位补零，超过 999 自然进位） */
export function frameName(base: string, index: number): string {
  return `${base}_${String(index + 1).padStart(3, '0')}.png`
}

/** 上限检查：帧数 ≤300、单帧任一边 ≤2048；超限返回中文原因而非截断 */
export function checkFrameCap(frameCount: number, width: number, height: number): string | null {
  if (!(frameCount > 0)) return '该文件没有可解码的动画帧'
  if (frameCount > FRAME_LIMITS.frames) return `帧数 ${frameCount} 超过上限 ${FRAME_LIMITS.frames}，请先裁短或降低帧率`
  if (width > FRAME_LIMITS.edge || height > FRAME_LIMITS.edge) {
    return `单帧尺寸 ${width}×${height} 超过上限 ${FRAME_LIMITS.edge}px，请先缩小尺寸`
  }
  return null
}

/** 帧率 → GIF 帧延迟（毫秒）：对齐 10ms 栅格，最小 10ms（与 video-studio/engine/gif 同口径；不跨工坊引用该文件，避免把 mediabunny chunk 拉进图片工坊） */
export function gifDelayMs(fps: number): number {
  const f = Math.min(ANIMATE_LIMITS.fpsMax, Math.max(ANIMATE_LIMITS.fpsMin, fps))
  return Math.max(10, Math.round(1000 / f / 10) * 10)
}

/** 合成参数校验：帧数、帧率、宽度 */
export function checkAnimateParams(frameCount: number, fps: number, width: number): string | null {
  if (frameCount < 2) return '至少需要 2 张图片才能合成动图'
  if (frameCount > ANIMATE_LIMITS.framesMax) return `图片数量 ${frameCount} 超过上限 ${ANIMATE_LIMITS.framesMax}`
  if (!(fps >= ANIMATE_LIMITS.fpsMin && fps <= ANIMATE_LIMITS.fpsMax)) return `帧率需在 ${ANIMATE_LIMITS.fpsMin}–${ANIMATE_LIMITS.fpsMax} 之间`
  if (!(width > 0)) return '宽度需大于 0'
  return null
}

/** 文件名自然排序：name_2 排在 name_10 之前（按数字段整体比较） */
export function naturalSort(names: string[]): string[] {
  const key = (s: string): Array<string | number> => {
    const parts = s.match(/(\d+|\D+)/g) ?? []
    return parts.map((part) => (/^\d+$/.test(part) ? Number(part) : part.toLowerCase()))
  }
  const keys = new Map(names.map((n) => [n, key(n)]))
  const cmp = (a: Array<string | number>, b: Array<string | number>): number => {
    const len = Math.min(a.length, b.length)
    for (let i = 0; i < len; i++) {
      const x = a[i]
      const y = b[i]
      if (x === y) continue
      const bothNum = typeof x === 'number' && typeof y === 'number'
      if (bothNum) return (x as number) - (y as number)
      if (typeof x === 'number') return -1
      if (typeof y === 'number') return 1
      return String(x) < String(y) ? -1 : 1
    }
    return a.length - b.length
  }
  return [...names].sort((a, b) => cmp(keys.get(a)!, keys.get(b)!))
}

/* ---- 以下需要浏览器 API（ImageDecoder / DOM），在 jsdom 单测中不执行 ---- */

/** 当前环境是否能逐帧解码动图（Chrome/Edge 支持 ImageDecoder；Firefox 不支持） */
export function canDecodeAnimation(): boolean {
  return typeof ImageDecoder !== 'undefined'
}

/** 解码得到的一帧（VideoFrame 可直接 drawImage 到画布） */
export interface DecodedFrame {
  index: number
  /** 帧显示时长（毫秒；取不到按 100ms） */
  durationMs: number
  image: VideoFrame
}

export interface AnimationInfo {
  frameCount: number
  width: number
  height: number
}

/**
 * 逐帧解码动图；每解出一帧回调一次（调用方负责转 PNG），回调结束后关闭该帧
 * 上限由调用方在拿到 AnimationInfo 后先用 checkFrameCap 判定
 */
export async function decodeAnimation(data: ArrayBuffer, mime: string, onFrame: (frame: DecodedFrame) => Promise<void>): Promise<AnimationInfo> {
  if (!canDecodeAnimation()) throw new Error('当前浏览器不支持动图逐帧解码，请换用 Chrome / Edge')
  const decoder = new ImageDecoder({ data, type: mime })
  try {
    await decoder.tracks.ready
    const track = decoder.tracks.selectedTrack
    if (!track || !track.frameCount) throw new Error('该文件没有可解码的动画帧（可能是静态图片）')
    const tooMany = checkFrameCap(track.frameCount, 0, 0)
    if (tooMany) throw new Error(tooMany)
    const info: AnimationInfo = { frameCount: track.frameCount, width: 0, height: 0 }
    for (let i = 0; i < track.frameCount; i++) {
      const { image } = await decoder.decode({ frameIndex: i })
      try {
        if (!info.width) {
          info.width = image.displayWidth
          info.height = image.displayHeight
          const tooBig = checkFrameCap(1, info.width, info.height)
          if (tooBig) throw new Error(tooBig)
        }
        const durationMs = image.duration && image.duration > 0 ? image.duration / 1000 : 100
        await onFrame({ index: i, durationMs, image })
      } finally {
        image.close()
      }
    }
    if (!info.width || !info.height) throw new Error('无法读取动画帧尺寸')
    return info
  } finally {
    decoder.close()
  }
}

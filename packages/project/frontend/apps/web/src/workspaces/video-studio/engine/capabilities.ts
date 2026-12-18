// video-studio/engine/capabilities —— 富能力探测（DEV-16 批一）
// webCodecsVideo 存在性 + 各编码器 canEncodeVideo 实测 + 转封装决策依据
// 全部走 mediabunny 的 canEncodeVideo/canDecodeVideo（内部调 VideoEncoder.isConfigSupported）

export type EncodableCodec = 'avc' | 'vp9' | 'vp8' | 'av1'

export interface VideoCaps {
  /** VideoEncoder/VideoDecoder 是否存在 */
  webCodecsVideo: boolean
  /** 实测可编码的编码器（仅 webCodecsVideo=true 时探测） */
  encode: EncodableCodec[]
  /** 是否在 Worker 可用环境（typed worker 支持恒真，jsdom false） */
  workerReady: boolean
}

let cached: VideoCaps | null = null

/** 供单测重置缓存 */
export function resetVideoCapsCache(): void {
  cached = null
}

export function hasWebCodecsVideo(): boolean {
  return typeof VideoEncoder !== 'undefined' && typeof VideoDecoder !== 'undefined'
}

/** 探测可编码清单（结果缓存；异常编码器跳过不算失败） */
export async function probeVideoCaps(workerReady = typeof Worker !== 'undefined'): Promise<VideoCaps> {
  if (cached) return cached
  const webCodecsVideo = hasWebCodecsVideo()
  const encode: EncodableCodec[] = []
  if (webCodecsVideo) {
    const candidates: EncodableCodec[] = ['avc', 'vp9', 'vp8', 'av1']
    for (const codec of candidates) {
      try {
        // mediabunny 助手：内部 isConfigSupported；1080p30 档探测
        const { canEncodeVideo } = await import('mediabunny')
        if (await canEncodeVideo(codec, { width: 1920, height: 1080, bitrate: 5_000_000 })) encode.push(codec)
      } catch {
        // 探测失败按不支持处理
      }
    }
  }
  cached = { webCodecsVideo, encode, workerReady }
  return cached
}

/** 环境判定：无 VideoEncoder → 只允许转封装/去音轨/截帧/直通提取（spec §3.2 降级矩阵） */
export function canReEncode(caps: Pick<VideoCaps, 'webCodecsVideo' | 'encode'>): boolean {
  return caps.webCodecsVideo && caps.encode.length > 0
}

/** 重编码默认档（spec §8.1 Q9：avc 优先，回退 vp9 → vp8；av1 不做默认） */
export function defaultEncodeCodec(caps: VideoCaps): EncodableCodec | null {
  const order: EncodableCodec[] = ['avc', 'vp9', 'vp8']
  return order.find((c) => caps.encode.includes(c)) ?? null
}

/**
 * 转封装决策（纯函数，单测覆盖点）：
 * 源视频编码在目标容器支持表内且用户未改编码 → remux；否则需要重编码。
 * 无重编码能力时：能 remux 则 remux，否则 UNSUPPORTED。
 */
export function decideConvertMode(
  sourceVideoCodec: string | null,
  targetContainer: 'mp4' | 'mov' | 'webm' | 'mkv',
  wantsReEncode: boolean,
  caps: Pick<VideoCaps, 'webCodecsVideo' | 'encode'>,
): 'remux' | 'encode' | 'unsupported' {
  const remuxable = !!sourceVideoCodec && CONTAINER_CODEC_SUPPORT[targetContainer].includes(sourceVideoCodec)
  if (!wantsReEncode && remuxable) return 'remux'
  if (canReEncode(caps)) return 'encode'
  return remuxable ? 'remux' : 'unsupported'
}

/** 各容器支持的源编码（转封装白名单；与 mediabunny OutputFormat.getSupportedVideoCodecs 口径一致） */
export const CONTAINER_CODEC_SUPPORT: Record<'mp4' | 'mov' | 'webm' | 'mkv', string[]> = {
  mp4: ['avc', 'hevc', 'vp9', 'av1', 'vp8'],
  mov: ['avc', 'hevc', 'vp9', 'av1', 'vp8'],
  webm: ['vp9', 'vp8', 'av1'],
  mkv: ['avc', 'hevc', 'vp9', 'av1', 'vp8'],
}

/** 目标容器支持的输出视频编码（重编码档校验） */
export function containerEncodeSupport(container: 'mp4' | 'mov' | 'webm' | 'mkv'): string[] {
  return CONTAINER_CODEC_SUPPORT[container]
}

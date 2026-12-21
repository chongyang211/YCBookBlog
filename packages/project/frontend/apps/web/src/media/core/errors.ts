// media/core/errors —— 统一媒体错误码（DEV-22 清单初稿；DEV-27 全路径接入）
// 口径：plan/05 §4.5——每个码三件套：默认中文文案、可行动建议、是否可重试。

export type MediaErrorCode =
  | 'INPUT_TOO_LARGE'
  | 'UNSUPPORTED_FORMAT'
  | 'DECODE_FAILED'
  | 'ENCODE_FAILED'
  | 'NO_AUDIO_TRACK'
  | 'NO_VIDEO_TRACK'
  | 'NEEDS_REENCODE'
  | 'PARAM_INVALID'
  | 'OUT_OF_MEMORY'
  | 'CANCELLED'
  | 'WORKER_FAILED'
  | 'INTERNAL'

export interface MediaError {
  code: MediaErrorCode
  /** 默认中文文案（展示层可直接使用） */
  message: string
  /** 可行动建议（告诉用户下一步做什么） */
  advice: string
  /** 是否值得原参数重试 */
  retryable: boolean
  /** 原始细节（日志/调试用，不直接展示） */
  detail?: string
}

interface ErrorInfo {
  message: string
  advice: string
  retryable: boolean
}

export const MEDIA_ERROR_INFO: Record<MediaErrorCode, ErrorInfo> = {
  INPUT_TOO_LARGE: {
    message: '文件超出大小上限',
    advice: '请换更小的文件，或先在对应工坊压缩后再处理',
    retryable: false,
  },
  UNSUPPORTED_FORMAT: {
    message: '不支持的文件格式',
    advice: '请查看工具说明里支持的格式列表',
    retryable: false,
  },
  DECODE_FAILED: {
    message: '文件解码失败',
    advice: '文件可能损坏或编码不完整，可尝试重新导出原文件',
    retryable: false,
  },
  ENCODE_FAILED: {
    message: '结果编码失败',
    advice: '请尝试调整输出参数（如降低分辨率/码率）后重试',
    retryable: true,
  },
  NO_AUDIO_TRACK: {
    message: '文件中没有音轨',
    advice: '该文件不包含音频，请换含音轨的文件',
    retryable: false,
  },
  NO_VIDEO_TRACK: {
    message: '文件中没有视频轨',
    advice: '该文件不包含视频画面，请换视频文件',
    retryable: false,
  },
  NEEDS_REENCODE: {
    message: '当前环境不支持此操作所需的编解码能力',
    advice: '可在支持该能力的桌面端完成，或改用无需重编码的模式',
    retryable: false,
  },
  PARAM_INVALID: {
    message: '参数无效',
    advice: '请检查参数取值范围后重试',
    retryable: true,
  },
  OUT_OF_MEMORY: {
    message: '内存不足，处理中断',
    advice: '请换更小的文件或分段处理',
    retryable: false,
  },
  CANCELLED: {
    message: '已取消',
    advice: '任务已按要求取消，未产生结果',
    retryable: true,
  },
  WORKER_FAILED: {
    message: '后台处理进程异常退出',
    advice: '请重试；若反复出现请缩小任务规模',
    retryable: true,
  },
  INTERNAL: {
    message: '处理过程中发生内部错误',
    advice: '请重试；若反复出现请反馈该文件与操作步骤',
    retryable: true,
  },
}

/** 工厂：未知 code 回落 INTERNAL（保留原始码于 detail） */
export function createMediaError(code: string, detail?: string): MediaError {
  const known = (MEDIA_ERROR_INFO as Record<string, ErrorInfo | undefined>)[code]
  if (known) return { code: code as MediaErrorCode, ...known, ...(detail !== undefined ? { detail } : {}) }
  return { code: 'INTERNAL', ...MEDIA_ERROR_INFO.INTERNAL, detail: detail ? `${code}: ${detail}` : code }
}

/** 判定：抛出物已是完整 MediaError 形态（含四键）则直通，不重复归一 */
function isMediaError(e: unknown): e is MediaError {
  return (
    typeof e === 'object' && e !== null &&
    'code' in e && 'message' in e && 'advice' in e && 'retryable' in e &&
    typeof (e as MediaError).code === 'string' &&
    (e as MediaError).code in MEDIA_ERROR_INFO
  )
}

/**
 * 存量 Error message → 错误码关键词映射（DEV-27 全路径接入）。
 * 顺序即优先级：先特异（音视频轨/能力不支持/取消/内存/单文件上限），后宽泛（解码/编码/参数）。
 * 存量引擎文案本轮不批量重写，由本表承接；口径详见 specs/DEV-27 §2.2。
 */
const CODE_PATTERNS: ReadonlyArray<readonly [RegExp, MediaErrorCode]> = [
  [/没有音轨|无音频|没有音频/, 'NO_AUDIO_TRACK'],
  [/没有视频轨/, 'NO_VIDEO_TRACK'],
  [/不支持.*(编码|解码)|无法解码该视频编码/, 'NEEDS_REENCODE'],
  [/取消|已中止|abort/i, 'CANCELLED'],
  [/内存|memory|allocat/i, 'OUT_OF_MEMORY'],
  [/单文件上限/, 'INPUT_TOO_LARGE'],
  [/不支持/, 'UNSUPPORTED_FORMAT'],
  [/解码|无法识别|无法读取|读取失败|视频帧|demux/i, 'DECODE_FAILED'],
  [/编码|输出为空|封装|导出失败|mux/i, 'ENCODE_FAILED'],
  [/必须为|须在|不能超过|不一致|无效|至少需要|超过.*上限|码率过低|dBFS/, 'PARAM_INVALID'],
  [/worker/i, 'WORKER_FAILED'],
]

/** 归一器：任意抛出物 → MediaError（已归一直通；否则按关键词映射，兜底 INTERNAL，原 message 进 detail） */
export function toMediaError(e: unknown): MediaError {
  if (isMediaError(e)) return e
  const raw = e instanceof Error ? e.message : String(e)
  for (const [pattern, code] of CODE_PATTERNS) {
    if (pattern.test(raw)) return createMediaError(code, raw)
  }
  return createMediaError('INTERNAL', raw)
}

/** 展示格式化：主文案 + 可行动建议，供 ErrorPanel 等 detail 文本位直接使用 */
export function formatMediaError(e: unknown): string {
  const me = toMediaError(e)
  return `${me.message}。${me.advice}`
}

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

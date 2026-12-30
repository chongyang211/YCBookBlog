/**
 * AUTO-GENERATED - DO NOT EDIT
 * Source: scripts/bindings/yc_common.yaml (error codes)
 * Regenerate: python3 scripts/bindings/generate_language_files.py
 */


export const YC_ERROR_CODES = {
    YC_OK: 0,  // 成功
    INVALID_ARG: -1,  // 参数非法：空指针、越界、struct_size 过小
    NOT_FOUND: -2,  // 键、任务、订阅、文件不存在
    IO: -3,  // 文件读写失败
    NO_MEMORY: -4,  // 内存不足
    STATE: -5,  // 当前状态不允许：已关闭、已占用、正在执行
    UNSUPPORTED: -6,  // 当前构建未启用该能力
    TIMEOUT: -7,  // 超时
    CANCELLED: -8,  // 被取消
    BUSY: -9,  // 资源忙或队列已满
    BUFFER_TOO_SMALL: -10,  // 调用方缓冲区不足，所需长度经 out 参数返回
    FORMAT: -11,  // 数据格式错误：解析失败、文件损坏
    NETWORK: -12,  // 网络层失败：连接、DNS、TLS
    INTERNAL: -99,  // 内部错误
} as const;

export type YcErrorCode = (typeof YC_ERROR_CODES)[keyof typeof YC_ERROR_CODES];

// AUTO-GENERATED - DO NOT EDIT
// Source: scripts/bindings/yc_common.yaml (error codes)
// Regenerate: python3 scripts/bindings/generate_language_files.py


import Foundation

/// yc_common 错误码（数值与 C 头文件 yc_types.h 一致，只追加不改值）。
public enum YcCommonErrorCodes {
    public static let Ok: Int = 0  // 成功
    public static let InvalidArg: Int = -1  // 参数非法：空指针、越界、struct_size 过小
    public static let NotFound: Int = -2  // 键、任务、订阅、文件不存在
    public static let Io: Int = -3  // 文件读写失败
    public static let NoMemory: Int = -4  // 内存不足
    public static let State: Int = -5  // 当前状态不允许：已关闭、已占用、正在执行
    public static let Unsupported: Int = -6  // 当前构建未启用该能力
    public static let Timeout: Int = -7  // 超时
    public static let Cancelled: Int = -8  // 被取消
    public static let Busy: Int = -9  // 资源忙或队列已满
    public static let BufferTooSmall: Int = -10  // 调用方缓冲区不足，所需长度经 out 参数返回
    public static let Format: Int = -11  // 数据格式错误：解析失败、文件损坏
    public static let Network: Int = -12  // 网络层失败：连接、DNS、TLS
    public static let Internal: Int = -99  // 内部错误
}

// AUTO-GENERATED - DO NOT EDIT
// Source: scripts/bindings/yc_common.yaml (error codes)
// Regenerate: python3 scripts/bindings/generate_language_files.py


namespace Yc.Common
{
    /// <summary>yc_common 错误码（数值与 C 头文件 yc_types.h 一致，只追加不改值）。</summary>
    public static class YcCommonErrorCodes
    {
        public const long Ok = 0;  // 成功
        public const long InvalidArg = -1;  // 参数非法：空指针、越界、struct_size 过小
        public const long NotFound = -2;  // 键、任务、订阅、文件不存在
        public const long Io = -3;  // 文件读写失败
        public const long NoMemory = -4;  // 内存不足
        public const long State = -5;  // 当前状态不允许：已关闭、已占用、正在执行
        public const long Unsupported = -6;  // 当前构建未启用该能力
        public const long Timeout = -7;  // 超时
        public const long Cancelled = -8;  // 被取消
        public const long Busy = -9;  // 资源忙或队列已满
        public const long BufferTooSmall = -10;  // 调用方缓冲区不足，所需长度经 out 参数返回
        public const long Format = -11;  // 数据格式错误：解析失败、文件损坏
        public const long Network = -12;  // 网络层失败：连接、DNS、TLS
        public const long Internal = -99;  // 内部错误
    }
}

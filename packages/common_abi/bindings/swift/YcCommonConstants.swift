// AUTO-GENERATED - DO NOT EDIT
// Source: scripts/bindings/yc_common.yaml (constants)
// Regenerate: python3 scripts/bindings/generate_language_files.py


import Foundation

/// yc_common 语义常量（成员保留 C 头文件原名；size_t 语义值以 Int 承载，YC_NUL_TERMINATED 即 SIZE_MAX）。
public enum YcCommonConstants {
    public static let YC_CACHE_EVICT_CAPACITY: Int = 1  // 超出容量
    public static let YC_CACHE_EVICT_EXPIRED: Int = 2  // 过期
    public static let YC_CACHE_EVICT_REMOVED: Int = 3  // erase / clear
    public static let YC_CACHE_EVICT_REPLACED: Int = 4  // 被同键 put 覆盖
    public static let YC_EXECUTOR_SERIAL: Int = 0  // 串行：单后台线程严格 FIFO
    public static let YC_EXECUTOR_POOL: Int = 1  // 线程池并发
    public static let YC_EXECUTOR_MANUAL: Int = 2  // 宿主驱动：无线程，调 yc_executor_run_pending 执行
    public static let YC_HASH_CRC32: Int = 1  // CRC32（IEEE 802.3，4 字节）
    public static let YC_HASH_MD5: Int = 2  // MD5（16 字节，仅校验/兼容用）
    public static let YC_HASH_SHA1: Int = 3  // SHA-1（20 字节，仅校验/兼容用）
    public static let YC_HASH_SHA256: Int = 4  // SHA-256（32 字节）
    public static let YC_LOG_TRACE: Int = 0  // 追踪：最细粒度流程跟踪
    public static let YC_LOG_DEBUG: Int = 1  // 调试
    public static let YC_LOG_INFO: Int = 2  // 信息（默认级别）
    public static let YC_LOG_WARN: Int = 3  // 警告
    public static let YC_LOG_ERROR: Int = 4  // 错误
    public static let YC_LOG_OFF: Int = 5  // 作为设定级别时一条都不输出
    public static let YC_MEDIA_UNKNOWN: Int = 0  // 未知格式
    public static let YC_MEDIA_MP3: Int = 1  // MP3
    public static let YC_MEDIA_FLAC: Int = 2  // FLAC
    public static let YC_MEDIA_M4A: Int = 3  // M4A
    public static let YC_MEDIA_WAV: Int = 4  // WAV
    public static let YC_MEDIA_OGG: Int = 5  // Ogg Vorbis
    public static let YC_MEDIA_OPUS: Int = 6  // Ogg Opus
    public static let YC_MEDIA_AAC: Int = 7  // AAC（ADTS）
    public static let YC_MEDIA_MP4: Int = 8  // MP4
    public static let YC_MEDIA_MKV: Int = 9  // Matroska
    public static let YC_MEDIA_WEBM: Int = 10  // WebM
    public static let YC_MEDIA_MOV: Int = 11  // QuickTime MOV
    public static let YC_MEDIA_AVI: Int = 12  // AVI
    public static let YC_HTTP_GET: Int = 0  // GET（幂等，可重试）
    public static let YC_HTTP_POST: Int = 1  // POST（不重试）
    public static let YC_HTTP_PUT: Int = 2  // PUT（幂等）
    public static let YC_HTTP_DELETE: Int = 3  // DELETE（幂等）
    public static let YC_HTTP_PATCH: Int = 4  // PATCH（不重试）
    public static let YC_HTTP_HEAD: Int = 5  // HEAD（幂等）
    public static let YC_CACHE_TTL_DEFAULT: Int = -1  // put 使用 default_ttl_ms
    public static let YC_CACHE_TTL_NEVER: Int = 0  // 永不过期
    public static let YC_HASH_MAX_DIGEST: Int = 64  // 摘要长度上限（栈上缓冲用）
    public static let YC_NUL_TERMINATED: Int = -1  // 表示以 NUL 结尾的串长（即 SIZE_MAX）
}

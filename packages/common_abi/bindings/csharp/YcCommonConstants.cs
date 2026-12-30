// AUTO-GENERATED - DO NOT EDIT
// Source: scripts/bindings/yc_common.yaml (constants)
// Regenerate: python3 scripts/bindings/generate_language_files.py


namespace Yc.Common
{
    /// <summary>yc_common 语义常量（成员保留 C 头文件原名；size_t 语义值以 long 承载，YC_NUL_TERMINATED 即 SIZE_MAX）。</summary>
    public static class YcCommonConstants
    {
        public const long YC_CACHE_EVICT_CAPACITY = 1;  // 超出容量
        public const long YC_CACHE_EVICT_EXPIRED = 2;  // 过期
        public const long YC_CACHE_EVICT_REMOVED = 3;  // erase / clear
        public const long YC_CACHE_EVICT_REPLACED = 4;  // 被同键 put 覆盖
        public const long YC_EXECUTOR_SERIAL = 0;  // 串行：单后台线程严格 FIFO
        public const long YC_EXECUTOR_POOL = 1;  // 线程池并发
        public const long YC_EXECUTOR_MANUAL = 2;  // 宿主驱动：无线程，调 yc_executor_run_pending 执行
        public const long YC_HASH_CRC32 = 1;  // CRC32（IEEE 802.3，4 字节）
        public const long YC_HASH_MD5 = 2;  // MD5（16 字节，仅校验/兼容用）
        public const long YC_HASH_SHA1 = 3;  // SHA-1（20 字节，仅校验/兼容用）
        public const long YC_HASH_SHA256 = 4;  // SHA-256（32 字节）
        public const long YC_LOG_TRACE = 0;  // 追踪：最细粒度流程跟踪
        public const long YC_LOG_DEBUG = 1;  // 调试
        public const long YC_LOG_INFO = 2;  // 信息（默认级别）
        public const long YC_LOG_WARN = 3;  // 警告
        public const long YC_LOG_ERROR = 4;  // 错误
        public const long YC_LOG_OFF = 5;  // 作为设定级别时一条都不输出
        public const long YC_MEDIA_UNKNOWN = 0;  // 未知格式
        public const long YC_MEDIA_MP3 = 1;  // MP3
        public const long YC_MEDIA_FLAC = 2;  // FLAC
        public const long YC_MEDIA_M4A = 3;  // M4A
        public const long YC_MEDIA_WAV = 4;  // WAV
        public const long YC_MEDIA_OGG = 5;  // Ogg Vorbis
        public const long YC_MEDIA_OPUS = 6;  // Ogg Opus
        public const long YC_MEDIA_AAC = 7;  // AAC（ADTS）
        public const long YC_MEDIA_MP4 = 8;  // MP4
        public const long YC_MEDIA_MKV = 9;  // Matroska
        public const long YC_MEDIA_WEBM = 10;  // WebM
        public const long YC_MEDIA_MOV = 11;  // QuickTime MOV
        public const long YC_MEDIA_AVI = 12;  // AVI
        public const long YC_HTTP_GET = 0;  // GET（幂等，可重试）
        public const long YC_HTTP_POST = 1;  // POST（不重试）
        public const long YC_HTTP_PUT = 2;  // PUT（幂等）
        public const long YC_HTTP_DELETE = 3;  // DELETE（幂等）
        public const long YC_HTTP_PATCH = 4;  // PATCH（不重试）
        public const long YC_HTTP_HEAD = 5;  // HEAD（幂等）
        public const long YC_CACHE_TTL_DEFAULT = -1;  // put 使用 default_ttl_ms
        public const long YC_CACHE_TTL_NEVER = 0;  // 永不过期
        public const long YC_HASH_MAX_DIGEST = 64;  // 摘要长度上限（栈上缓冲用）
        public const long YC_NUL_TERMINATED = -1;  // 表示以 NUL 结尾的串长（即 SIZE_MAX）
    }
}

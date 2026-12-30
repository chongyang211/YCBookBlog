# AUTO-GENERATED - DO NOT EDIT
# Source: scripts/bindings/yc_common.yaml (constants)
# Regenerate: python3 scripts/bindings/generate_language_files.py


"""yc_common 语义常量（保留 C 头文件原名；size_t 语义值以 int 承载，YC_NUL_TERMINATED 即 SIZE_MAX）。"""

YC_CACHE_EVICT_CAPACITY: int = 1  # 超出容量
YC_CACHE_EVICT_EXPIRED: int = 2  # 过期
YC_CACHE_EVICT_REMOVED: int = 3  # erase / clear
YC_CACHE_EVICT_REPLACED: int = 4  # 被同键 put 覆盖
YC_EXECUTOR_SERIAL: int = 0  # 串行：单后台线程严格 FIFO
YC_EXECUTOR_POOL: int = 1  # 线程池并发
YC_EXECUTOR_MANUAL: int = 2  # 宿主驱动：无线程，调 yc_executor_run_pending 执行
YC_HASH_CRC32: int = 1  # CRC32（IEEE 802.3，4 字节）
YC_HASH_MD5: int = 2  # MD5（16 字节，仅校验/兼容用）
YC_HASH_SHA1: int = 3  # SHA-1（20 字节，仅校验/兼容用）
YC_HASH_SHA256: int = 4  # SHA-256（32 字节）
YC_LOG_TRACE: int = 0  # 追踪：最细粒度流程跟踪
YC_LOG_DEBUG: int = 1  # 调试
YC_LOG_INFO: int = 2  # 信息（默认级别）
YC_LOG_WARN: int = 3  # 警告
YC_LOG_ERROR: int = 4  # 错误
YC_LOG_OFF: int = 5  # 作为设定级别时一条都不输出
YC_MEDIA_UNKNOWN: int = 0  # 未知格式
YC_MEDIA_MP3: int = 1  # MP3
YC_MEDIA_FLAC: int = 2  # FLAC
YC_MEDIA_M4A: int = 3  # M4A
YC_MEDIA_WAV: int = 4  # WAV
YC_MEDIA_OGG: int = 5  # Ogg Vorbis
YC_MEDIA_OPUS: int = 6  # Ogg Opus
YC_MEDIA_AAC: int = 7  # AAC（ADTS）
YC_MEDIA_MP4: int = 8  # MP4
YC_MEDIA_MKV: int = 9  # Matroska
YC_MEDIA_WEBM: int = 10  # WebM
YC_MEDIA_MOV: int = 11  # QuickTime MOV
YC_MEDIA_AVI: int = 12  # AVI
YC_HTTP_GET: int = 0  # GET（幂等，可重试）
YC_HTTP_POST: int = 1  # POST（不重试）
YC_HTTP_PUT: int = 2  # PUT（幂等）
YC_HTTP_DELETE: int = 3  # DELETE（幂等）
YC_HTTP_PATCH: int = 4  # PATCH（不重试）
YC_HTTP_HEAD: int = 5  # HEAD（幂等）
YC_CACHE_TTL_DEFAULT: int = -1  # put 使用 default_ttl_ms
YC_CACHE_TTL_NEVER: int = 0  # 永不过期
YC_HASH_MAX_DIGEST: int = 64  # 摘要长度上限（栈上缓冲用）
YC_NUL_TERMINATED: int = -1  # 表示以 NUL 结尾的串长（即 SIZE_MAX）

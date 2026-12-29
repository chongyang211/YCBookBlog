/*
 * yc_log.h —— 进程级日志
 *
 * 能力：分级过滤、控制台（stderr）、文件按大小滚动、宿主 sink、异步落盘。
 *
 * 未调用 yc_log_init 前也可以直接写日志：此时级别为 INFO，同步输出到 stderr。
 * yc_log_init 可重复调用，按新配置重新配置（已注册的 sink 保留）。
 *
 * 线程：
 *   - 同步模式（async=0）：sink 在调用 yc_log_write 的线程上执行；
 *   - 异步模式（async=1）：sink 在日志后台线程上串行执行。
 *   sink 内可以再写日志；为避免无限递归，sink 内产生的日志只写控制台与文件，
 *   不再转发给 sink。sink 内不能调用 yc_log_init / yc_log_shutdown
 *   （返回 YC_E_STATE / 直接忽略）。
 *
 * 退出：异步模式下进程退出前请调用 yc_log_flush 或 yc_log_shutdown，
 * 否则尚在队列中的记录可能丢失。
 */
#ifndef YC_LOG_H
#define YC_LOG_H

#include "yc_types.h"

YC_EXTERN_C_BEGIN

enum {
  YC_LOG_TRACE = 0,
  YC_LOG_DEBUG = 1,
  YC_LOG_INFO = 2,
  YC_LOG_WARN = 3,
  YC_LOG_ERROR = 4,
  YC_LOG_OFF = 5
};

typedef struct yc_log_config {
  uint32_t struct_size;
  int32_t level;           /* 默认 YC_LOG_INFO */
  int32_t console;         /* 是否输出到 stderr，默认 1 */
  const char* file_path;   /* 日志文件路径，NULL 不写文件；父目录不存在时自动创建 */
  uint64_t max_file_bytes; /* 单文件上限，超过后滚动，默认 10MB；0 表示不滚动 */
  int32_t max_files;       /* 保留的历史文件数（path.1 … path.N），默认 5 */
  int32_t async;           /* 是否异步落盘，默认 1；无线程构建下自动按 0 处理 */
  int32_t queue_capacity;  /* 异步队列容量，默认 10000；队满丢弃新记录并在恢复后提示丢弃条数 */
} yc_log_config;

typedef struct yc_log_record {
  uint32_t struct_size;
  int32_t level;
  int64_t time_ms;     /* Unix 毫秒时间戳 */
  uint64_t thread_id;  /* 系统线程号 */
  const char* tag;     /* 可能为空串，不为 NULL */
  const char* file;    /* 源文件名（已去掉目录），可能为空串 */
  int32_t line;
  const char* message; /* 不含换行 */
} yc_log_record;

typedef void(YC_CALL* yc_log_sink_fn)(const yc_log_record* rec, void* user);

YC_API void YC_CALL yc_log_config_init(yc_log_config* cfg);

/* 应用配置。文件打不开返回 YC_E_IO（其余配置仍生效）。 */
YC_API int32_t YC_CALL yc_log_init(const yc_log_config* cfg);

/* 刷盘、停止后台线程、关闭文件、移除全部 sink，恢复到未初始化状态。 */
YC_API void YC_CALL yc_log_shutdown(void);

YC_API int32_t YC_CALL yc_log_set_level(int32_t level);
YC_API int32_t YC_CALL yc_log_get_level(void);

/* 注册 sink，out_id 用于移除。remove 返回后该 sink 不会再被调用
 * （在该 sink 自己的回调里移除自己除外：当前这次回调结束后生效）。 */
YC_API int32_t YC_CALL yc_log_add_sink(yc_log_sink_fn fn, void* user, uint64_t* out_id);
YC_API int32_t YC_CALL yc_log_remove_sink(uint64_t id);

/* 写一条日志。tag/file 可为 NULL。message 为完整文本（FFI 友好）。 */
YC_API void YC_CALL yc_log_write(int32_t level, const char* tag, const char* file, int32_t line,
                                 const char* message);

/* printf 风格写日志 */
YC_API void YC_CALL yc_log_writef(int32_t level, const char* tag, const char* file, int32_t line,
                                  const char* fmt, ...) YC_PRINTF_FMT(5, 6);

/* 等待此前写入的记录全部交给 console/文件/sink 并刷盘。
 * timeout_ms < 0 表示一直等；超时返回 YC_E_TIMEOUT。 */
YC_API int32_t YC_CALL yc_log_flush(int32_t timeout_ms);

/* 便捷宏：先判断级别，避免无谓的格式化 */
#define YC_LOG_AT(lvl, tag, ...)                                       \
  do {                                                                 \
    if ((lvl) >= yc_log_get_level())                                   \
      yc_log_writef((lvl), (tag), __FILE__, __LINE__, __VA_ARGS__);    \
  } while (0)
#define YC_LOGT(tag, ...) YC_LOG_AT(YC_LOG_TRACE, tag, __VA_ARGS__)
#define YC_LOGD(tag, ...) YC_LOG_AT(YC_LOG_DEBUG, tag, __VA_ARGS__)
#define YC_LOGI(tag, ...) YC_LOG_AT(YC_LOG_INFO, tag, __VA_ARGS__)
#define YC_LOGW(tag, ...) YC_LOG_AT(YC_LOG_WARN, tag, __VA_ARGS__)
#define YC_LOGE(tag, ...) YC_LOG_AT(YC_LOG_ERROR, tag, __VA_ARGS__)

YC_EXTERN_C_END

#endif /* YC_LOG_H */

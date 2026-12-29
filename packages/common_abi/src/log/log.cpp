// log.cpp —— 进程级日志（C ABI 薄转换）
//
// 引擎在 packages/common_core/log/log_engine（clog::LogEngine）：同步/异步落盘、
// 文件滚动、sink 分发、带超时 Flush、sink 内重入保护都在那里实现。
// 本文件负责：yc_log_config 版本协商 → LogEngineConfig；C 函数指针 sink 包装成
// clog::LogSink；Status → 错误码（详情补 "yc_log_*: " 前缀）。
// YC_LOG_* 与 clog::LogLevel 数值一一对应（TRACE=0 … OFF=5）。
#include <yc/yc_log.h>

#include <cstdarg>
#include <cstring>
#include <string>

#include "../internal/yc_internal.h"
#include "log/log_engine.h"

namespace {

using namespace yc;
using clog::LogEngine;
using clog::LogLevel;

bool level_valid(int32_t level) { return level >= YC_LOG_TRACE && level <= YC_LOG_OFF; }

// 可写入的级别（OFF 只能作为阈值，不能作为记录级别）
bool record_level_valid(int32_t level) { return level >= YC_LOG_TRACE && level < YC_LOG_OFF; }

}  // namespace

extern "C" {

YC_API void YC_CALL yc_log_config_init(yc_log_config* cfg) {
  if (!cfg) return;
  std::memset(cfg, 0, sizeof(*cfg));
  cfg->struct_size = sizeof(*cfg);
  cfg->level = YC_LOG_INFO;
  cfg->console = 1;
  cfg->file_path = nullptr;
  cfg->max_file_bytes = 10ull * 1024 * 1024;
  cfg->max_files = 5;
  cfg->async = 1;
  cfg->queue_capacity = 10000;
}

YC_API int32_t YC_CALL yc_log_init(const yc_log_config* in) {
  return guarded("yc_log_init", [&]() -> int32_t {
    yc_log_config cfg;
    yc_log_config_init(&cfg);
    const int32_t rc = read_config(in, &cfg, sizeof(yc_log_config), "yc_log_init");
    if (rc != YC_OK) return rc;
    if (!level_valid(cfg.level)) return set_error(YC_E_INVALID_ARG, "yc_log_init: invalid level %d", cfg.level);
    clog::LogEngineConfig ec;
    ec.level = static_cast<LogLevel>(cfg.level);
    ec.console = cfg.console != 0;
    ec.file_path = cfg.file_path ? cfg.file_path : "";
    ec.max_file_bytes = cfg.max_file_bytes;
    ec.max_files = cfg.max_files;
    ec.async = cfg.async != 0;
    ec.queue_capacity = cfg.queue_capacity;
    return from_status(LogEngine::Instance().Configure(ec), "yc_log_init");
  });
}

YC_API void YC_CALL yc_log_shutdown(void) {
  guarded_void("yc_log_shutdown", [] { (void)from_status(LogEngine::Instance().Shutdown(), "yc_log_shutdown"); });
}

YC_API int32_t YC_CALL yc_log_set_level(int32_t level) {
  if (!level_valid(level)) return set_error(YC_E_INVALID_ARG, "yc_log_set_level: invalid level %d", level);
  LogEngine::Instance().SetLevel(static_cast<LogLevel>(level));
  return YC_OK;
}

YC_API int32_t YC_CALL yc_log_get_level(void) { return static_cast<int32_t>(LogEngine::Instance().GetLevel()); }

YC_API int32_t YC_CALL yc_log_add_sink(yc_log_sink_fn fn, void* user, uint64_t* out_id) {
  return guarded("yc_log_add_sink", [&]() -> int32_t {
    if (!fn) return set_error(YC_E_INVALID_ARG, "yc_log_add_sink: fn is NULL");
    const uint64_t id = LogEngine::Instance().AddSink([fn, user](const clog::LogRecord& r) {
      yc_log_record rec{};
      rec.struct_size = sizeof(rec);
      rec.level = static_cast<int32_t>(r.level);
      rec.time_ms = r.time_ms;
      rec.thread_id = r.thread_id;
      rec.tag = r.tag.c_str();
      rec.file = r.file.c_str();
      rec.line = r.line;
      rec.message = r.message.c_str();
      fn(&rec, user);
    });
    if (out_id) *out_id = id;
    return YC_OK;
  });
}

YC_API int32_t YC_CALL yc_log_remove_sink(uint64_t id) {
  return guarded("yc_log_remove_sink",
                 [&]() -> int32_t { return from_status(LogEngine::Instance().RemoveSink(id), "yc_log_remove_sink"); });
}

YC_API void YC_CALL yc_log_write(int32_t level, const char* tag, const char* file, int32_t line,
                                 const char* message) {
  if (!record_level_valid(level)) return;
  LogEngine::Instance().Write(static_cast<LogLevel>(level), tag, file, line, message);
}

YC_API void YC_CALL yc_log_writef(int32_t level, const char* tag, const char* file, int32_t line,
                                  const char* fmt, ...) {
  if (!record_level_valid(level) || !fmt) return;
  va_list ap;
  va_start(ap, fmt);
  LogEngine::Instance().Writev(static_cast<LogLevel>(level), tag, file, line, fmt, ap);
  va_end(ap);
}

YC_API int32_t YC_CALL yc_log_flush(int32_t timeout_ms) {
  return guarded("yc_log_flush",
                 [&]() -> int32_t { return from_status(LogEngine::Instance().Flush(timeout_ms), "yc_log_flush"); });
}

}  // extern "C"

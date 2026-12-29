// ============================================================================
// log/log_engine.h — common::log 进程级结构化日志引擎
//
// 功能：分级过滤 + 控制台（stderr / Android logcat）+ 文件按大小滚动 +
//       宿主 sink 回调 + 同步/异步两种落盘模式 + 带超时的 Flush
// 使用场景：需要把日志转发给宿主（UI、上报、FFI 绑定）或需要可重配置、
//       可关停的日志时使用；新增模块（executor / scheduler / bus / kv）的内部
//       告警也写到这里。C ABI 层的 yc_log_* 是它的薄封装
// 关系：与 log/log.h 的 clog::Logger 互相独立、可同时使用——Logger 保持原有
//       行为（std::cout、"[I] [file:line]" 格式、Init 重复调用只刷新级别）不变
//
// 线程：
//   - 同步模式（async=false）：sink 在调用 Write 的线程上执行；
//   - 异步模式（async=true）：sink 在日志后台线程上串行执行。
//   sink 内可以再写日志；为避免无限递归，sink 内产生的日志只写控制台与文件，
//   不再转发给 sink。sink 内调用 Configure 返回 kState，调用 Shutdown 被忽略。
// 生命周期：实例永不析构（进程退出时不会因静态析构顺序或未 join 的线程
//   触发 std::terminate）；异步模式下退出前请调用 Flush 或 Shutdown。
// ============================================================================
#ifndef COMMON_LOG_LOG_ENGINE_H_
#define COMMON_LOG_LOG_ENGINE_H_

#include <cstdarg>
#include <cstdint>
#include <functional>
#include <string>

#include "base/status.h"
#include "log/log.h"  // 仅复用 clog::LogLevel；不依赖 clog::Logger 的实现

namespace clog {

// 交给 sink 的一条记录；只在回调期间有效
struct LogRecord {
  LogLevel level = LogLevel::Info;
  int64_t time_ms = 0;     // Unix 毫秒时间戳
  uint64_t thread_id = 0;  // 系统线程号
  std::string tag;         // 可能为空串
  std::string file;        // 源文件名（已去掉目录），可能为空串
  int line = 0;
  std::string message;     // 不含换行
};

using LogSink = std::function<void(const LogRecord&)>;

struct LogEngineConfig {
  LogLevel level = LogLevel::Info;
  bool console = true;                      // 是否输出到 stderr（Android 为 logcat）
  std::string file_path;                    // 空 = 不写文件；父目录不存在时自动创建
  uint64_t max_file_bytes = 10ull << 20;    // 单文件上限，超过后滚动；0 表示不滚动
  int max_files = 5;                        // 保留的历史文件数（path.1 … path.N）
  bool async = true;                        // 异步落盘；无线程构建下自动按 false 处理
  int queue_capacity = 10000;               // 异步队列容量；队满丢弃新记录并在恢复后提示丢弃条数
};

class LogEngine {
 public:
  // 未 Configure 前也可直接写：此时级别 Info，同步输出到 stderr
  static LogEngine& Instance();

  // 应用配置（可重复调用，已注册的 sink 保留）。
  // level 越界返回 kInvalidArg；sink 内调用返回 kState；文件打不开返回 kIo（其余配置仍生效）
  common::Status Configure(const LogEngineConfig& cfg);

  // 刷盘、停止后台线程、关闭文件、移除全部 sink，恢复到未配置状态。
  // sink 内调用返回 kState 且不做任何事
  common::Status Shutdown();

  void SetLevel(LogLevel level);
  LogLevel GetLevel() const;
  bool Enabled(LogLevel level) const;

  // 注册 sink，返回 id（从 1 起）；sink 为空返回 0
  uint64_t AddSink(LogSink sink);
  // 移除后该 sink 不会再被调用（在它自己的回调里移除自己除外：当前回调结束后生效）。
  // 不存在返回 kNotFound
  common::Status RemoveSink(uint64_t id);

  // 写一条日志。tag/file/message 可为 nullptr；多行消息折成一行
  void Write(LogLevel level, const char* tag, const char* file, int line, const char* message);
  void Writef(LogLevel level, const char* tag, const char* file, int line, const char* fmt, ...)
      COMMON_PRINTF_FMT(6, 7);
  void Writev(LogLevel level, const char* tag, const char* file, int line, const char* fmt, va_list ap);

  // 等待此前写入的记录全部交给 console/文件/sink 并刷盘。
  // timeout_ms < 0 表示一直等；超时返回 kTimeout
  common::Status Flush(int timeout_ms);

  LogEngine(const LogEngine&) = delete;
  LogEngine& operator=(const LogEngine&) = delete;

 private:
  LogEngine() = default;
  ~LogEngine() = default;
};

// 调用外部回调：吞掉回调抛出的任何异常，并写一条 ERROR（tag "yc"）
void ReportCallbackException(const char* where) noexcept;

template <typename F>
void InvokeCallback(const char* where, F&& f) noexcept {
  try {
    f();
  } catch (...) {
    ReportCallbackException(where);
  }
}

}  // namespace clog

#endif  // COMMON_LOG_LOG_ENGINE_H_

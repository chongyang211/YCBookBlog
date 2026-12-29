// log/log_engine.cpp — common::log 结构化日志引擎实现
//
// 结构：
//   写入方（任意线程）→ 组装 Record →
//     同步模式：直接 emit（控制台 / 文件 / sink）
//     异步模式：入队，后台线程批量 emit，每批结束 fflush 一次
//
// 关键点：
//   - 全局状态放在一个永不析构的堆对象里，进程退出时不会因静态析构顺序
//     或未 join 的线程触发 std::terminate；
//   - sink 回调在不持有全局锁的情况下调用，sink 内再写日志不会死锁；
//     sink 内产生的日志通过线程局部标记只写控制台/文件，避免无限递归；
//   - RemoveSink 通过每个 sink 自带的调用锁等待在途回调结束，保证返回后不再被调用；
//   - Flush 用“已提交序号 / 已处理序号”判断进度，不依赖队列是否为空，
//     因此不会出现队列刚被取空、记录还没写出就返回的竞态。
#include "log/log_engine.h"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstdarg>
#include <cstdio>
#include <deque>
#include <memory>
#include <mutex>
#include <vector>

#include "base/build_config.h"
#include "base/platform.h"

#if COMMON_HAS_THREADS
#include <thread>
#endif

#if defined(__ANDROID__)
#include <android/log.h>
#endif

namespace clog {

namespace {

namespace platform = common::platform;
using common::Errc;
using common::MakeError;
using common::Status;

struct Record {
  LogRecord rec;
  bool from_sink = false;  // 在 sink 回调里产生的记录，不再转发给 sink
};

struct Sink {
  uint64_t id = 0;
  LogSink fn;
  std::atomic<bool> removed{false};
  std::mutex call_mu;  // 调用期间持有，RemoveSink 借此等待在途回调结束
};

struct State {
  std::mutex mu;  // 保护队列与异步状态
  LogEngineConfig cfg;
  std::atomic<int32_t> level{static_cast<int32_t>(LogLevel::Info)};

  std::FILE* file = nullptr;
  uint64_t file_size = 0;

  std::mutex sinks_mu;
  std::vector<std::shared_ptr<Sink>> sinks;
  uint64_t next_sink_id = 1;

  // 异步（以下字段由 mu 保护）
  bool async = false;
  int32_t queue_cap = 10000;
  std::deque<Record> queue;
  uint64_t submitted = 0;  // 已入队序号
  uint64_t processed = 0;  // 已写出序号
  uint64_t dropped = 0;    // 队满丢弃数（待提示）
  std::condition_variable cv_work;
  std::condition_variable cv_done;
  // 工作线程代号：每次 stop 递增。旧代号的线程看到代号变化即退出；
  // 只有被 join 的那一代（draining_gen）会先写完队列再退出。
  uint64_t gen = 0;
  uint64_t draining_gen = 0;
#if COMMON_HAS_THREADS
  std::thread worker;
#endif

  std::mutex io_mu;    // 串行化控制台与文件写入；同时保护 cfg / file
  std::mutex init_mu;  // 串行化 Configure / Shutdown
};

LogEngineConfig UnconfiguredConfig() {
  LogEngineConfig c;
  c.async = false;
  return c;
}

State& st() {
  static State* s = [] {
    auto* p = new State();
    p->cfg = UnconfiguredConfig();
    return p;
  }();
  return *s;
}

thread_local const Sink* t_current_sink = nullptr;  // 当前线程正在执行的 sink

const char* LevelName(LogLevel level) {
  switch (level) {
    case LogLevel::Trace: return "TRACE";
    case LogLevel::Debug: return "DEBUG";
    case LogLevel::Info: return "INFO ";
    case LogLevel::Warn: return "WARN ";
    case LogLevel::Error: return "ERROR";
    default: return "?????";
  }
}

const char* BaseName(const char* path) {
  if (!path) return "";
  const char* b = path;
  for (const char* p = path; *p; ++p) {
    if (*p == '/' || *p == '\\') b = p + 1;
  }
  return b;
}

std::string FormatLine(const LogRecord& r) {
  char ts[32];
  platform::format_local_time(r.time_ms, ts, sizeof(ts));
  std::string out;
  out.reserve(r.message.size() + 64);
  out += ts;
  out += ' ';
  out += LevelName(r.level);
  out += ' ';
  char tid[24];
  std::snprintf(tid, sizeof(tid), "%llu", static_cast<unsigned long long>(r.thread_id));
  out += tid;
  if (!r.tag.empty()) {
    out += " [";
    out += r.tag;
    out += ']';
  }
  out += ' ';
  out += r.message;
  if (!r.file.empty()) {
    out += " (";
    out += r.file;
    out += ':';
    out += std::to_string(r.line);
    out += ')';
  }
  out += '\n';
  return out;
}

// 调用方持有 io_mu
void RotateLocked(State& s) {
  if (!s.file) return;
  std::fclose(s.file);
  s.file = nullptr;
  const std::string& path = s.cfg.file_path;
  const int keep = s.cfg.max_files > 0 ? s.cfg.max_files : 0;
  if (keep == 0) {
    platform::remove_file(path);
  } else {
    platform::remove_file(path + "." + std::to_string(keep));
    for (int i = keep - 1; i >= 1; --i) {
      const std::string from = path + "." + std::to_string(i);
      if (platform::file_exists(from)) platform::replace_file(from, path + "." + std::to_string(i + 1));
    }
    platform::replace_file(path, path + ".1");
  }
  s.file = platform::fopen_utf8(path, "ab");
  s.file_size = 0;
}

void WriteOutputs(State& s, const LogRecord& r) {
  const std::string line = FormatLine(r);
  std::lock_guard<std::mutex> io(s.io_mu);
  if (s.cfg.console) {
#if defined(__ANDROID__)
    static const int prio[] = {ANDROID_LOG_VERBOSE, ANDROID_LOG_DEBUG, ANDROID_LOG_INFO, ANDROID_LOG_WARN,
                               ANDROID_LOG_ERROR};
    const int lv = static_cast<int>(r.level);
    const int p = (lv >= 0 && lv <= 4) ? prio[lv] : ANDROID_LOG_INFO;
    __android_log_write(p, r.tag.empty() ? "yc" : r.tag.c_str(), r.message.c_str());
#else
    std::fputs(line.c_str(), stderr);
#endif
  }
  if (s.file) {
    const uint64_t max = s.cfg.max_file_bytes;
    if (max > 0 && s.file_size > 0 && s.file_size + line.size() > max) RotateLocked(s);
    if (s.file && std::fwrite(line.data(), 1, line.size(), s.file) == line.size()) s.file_size += line.size();
  }
}

void DispatchSinks(State& s, const Record& r) {
  if (r.from_sink) return;
  std::vector<std::shared_ptr<Sink>> snapshot;
  {
    std::lock_guard<std::mutex> g(s.sinks_mu);
    if (s.sinks.empty()) return;
    snapshot = s.sinks;
  }
  for (const auto& sk : snapshot) {
    if (sk->removed.load()) continue;
    std::lock_guard<std::mutex> call(sk->call_mu);
    if (sk->removed.load()) continue;
    const Sink* prev = t_current_sink;
    t_current_sink = sk.get();
    try {
      sk->fn(r.rec);
    } catch (...) {
      // sink 里的异常不能再写日志转发给 sink，这里直接写控制台
      std::lock_guard<std::mutex> io(s.io_mu);
      std::fputs("yc_log: exception thrown from log sink\n", stderr);
    }
    t_current_sink = prev;
  }
}

void Emit(State& s, const Record& r) {
  WriteOutputs(s, r.rec);
  DispatchSinks(s, r);
}

#if COMMON_HAS_THREADS
void WorkerLoop(State* s, uint64_t gen) {
  platform::set_current_thread_name("yc-log");
  std::unique_lock<std::mutex> lk(s->mu);
  for (;;) {
    s->cv_work.wait(lk, [s, gen] { return s->gen != gen || !s->queue.empty(); });
    if (s->gen != gen && (s->draining_gen != gen || s->queue.empty())) break;
    std::deque<Record> batch;
    batch.swap(s->queue);
    const uint64_t dropped = s->dropped;
    s->dropped = 0;
    lk.unlock();
    if (dropped > 0) {
      LogRecord warn;
      warn.level = LogLevel::Warn;
      warn.time_ms = platform::wall_ms();
      warn.tag = "yc";
      warn.message = "log queue full, dropped " + std::to_string(dropped) + " records";
      WriteOutputs(*s, warn);
    }
    for (const Record& r : batch) Emit(*s, r);
    {
      std::lock_guard<std::mutex> io(s->io_mu);
      if (s->file) std::fflush(s->file);
      if (s->cfg.console) std::fflush(stderr);
    }
    lk.lock();
    // 已被替换的旧代线程不再参与计数，避免干扰新一代的 Flush 进度
    if (s->gen == gen || s->draining_gen == gen) {
      s->processed += batch.size();
      s->cv_done.notify_all();
    }
  }
}
#endif

// 停止后台线程（调用方不持有 mu）。
// 正常情况：join 工作线程，由它写完队列剩余记录。
// 在 sink 回调里（即工作线程自身）调用：无法 join 自己，改为 detach，
// 剩余记录在当前线程只写控制台与文件（不再转发 sink，避免重入同一 sink 死锁）。
void StopWorker(State& s) {
#if COMMON_HAS_THREADS
  std::thread t;
  {
    std::lock_guard<std::mutex> g(s.mu);
    if (!s.async) return;
    const uint64_t old_gen = s.gen;
    ++s.gen;
    t = std::move(s.worker);
    s.draining_gen = (t.joinable() && t.get_id() != std::this_thread::get_id()) ? old_gen : 0;
    s.cv_work.notify_all();
  }
  std::deque<Record> rest;
  const bool on_worker = t.joinable() && t.get_id() == std::this_thread::get_id();
  if (t.joinable()) {
    if (on_worker) {
      t.detach();
    } else {
      t.join();
    }
  }
  {
    std::lock_guard<std::mutex> g(s.mu);
    rest.swap(s.queue);
    s.async = false;
    s.draining_gen = 0;
    s.processed = s.submitted;
    s.cv_done.notify_all();
  }
  for (const Record& r : rest) {
    if (on_worker) {
      WriteOutputs(s, r.rec);
    } else {
      Emit(s, r);
    }
  }
#else
  (void)s;
#endif
}

void Submit(Record&& r) {
  State& s = st();
  if (t_current_sink) r.from_sink = true;
  {
    std::unique_lock<std::mutex> lk(s.mu);
    if (s.async) {
      const int32_t cap = s.queue_cap > 0 ? s.queue_cap : 10000;
      if (static_cast<int64_t>(s.queue.size()) >= cap) {
        ++s.dropped;
        return;
      }
      s.queue.push_back(std::move(r));
      ++s.submitted;
      s.cv_work.notify_one();
      return;
    }
  }
  Emit(s, r);
}

bool LevelInRange(LogLevel level) {
  const int v = static_cast<int>(level);
  return v >= static_cast<int>(LogLevel::Trace) && v <= static_cast<int>(LogLevel::Off);
}

}  // namespace

LogEngine& LogEngine::Instance() {
  static LogEngine* inst = new LogEngine();  // 永不析构
  (void)st();
  return *inst;
}

Status LogEngine::Configure(const LogEngineConfig& in) {
  if (!LevelInRange(in.level)) return MakeError(Errc::kInvalidArg, "invalid level %d", static_cast<int>(in.level));
  if (t_current_sink) return MakeError(Errc::kState, "cannot be called inside a log sink");
  LogEngineConfig cfg = in;
#if !COMMON_HAS_THREADS
  cfg.async = false;
#endif
  State& s = st();
  std::lock_guard<std::mutex> init_guard(s.init_mu);
  StopWorker(s);  // join 时工作线程会写完队列

  Status result;
  {
    std::lock_guard<std::mutex> io(s.io_mu);
    if (s.file) {
      std::fclose(s.file);
      s.file = nullptr;
    }
    s.cfg = cfg;
    s.file_size = 0;
    if (!s.cfg.file_path.empty()) {
      platform::make_dirs(platform::parent_dir(s.cfg.file_path));
      s.file = platform::fopen_utf8(s.cfg.file_path, "ab");
      if (!s.file) {
        result = MakeError(Errc::kIo, "cannot open %s", s.cfg.file_path.c_str());
      } else {
        std::fseek(s.file, 0, SEEK_END);
        const long pos = std::ftell(s.file);
        s.file_size = pos > 0 ? static_cast<uint64_t>(pos) : 0;
      }
    }
  }
  s.level.store(static_cast<int32_t>(cfg.level));
#if COMMON_HAS_THREADS
  if (cfg.async) {
    std::lock_guard<std::mutex> g(s.mu);
    s.async = true;
    s.queue_cap = cfg.queue_capacity > 0 ? cfg.queue_capacity : 10000;
    s.worker = std::thread(WorkerLoop, &s, s.gen);
  }
#endif
  return result;
}

Status LogEngine::Shutdown() {
  if (t_current_sink) return MakeError(Errc::kState, "cannot be called inside a log sink");
  State& s = st();
  std::lock_guard<std::mutex> init_guard(s.init_mu);
  StopWorker(s);
  {
    std::lock_guard<std::mutex> io(s.io_mu);
    if (s.file) {
      std::fclose(s.file);
      s.file = nullptr;
    }
    s.cfg = UnconfiguredConfig();
  }
  s.level.store(static_cast<int32_t>(LogLevel::Info));
  std::vector<std::shared_ptr<Sink>> old;
  {
    std::lock_guard<std::mutex> g(s.sinks_mu);
    old.swap(s.sinks);
  }
  for (auto& sk : old) sk->removed.store(true);
  return Status::Ok();
}

void LogEngine::SetLevel(LogLevel level) {
  if (!LevelInRange(level)) return;
  st().level.store(static_cast<int32_t>(level));
}

LogLevel LogEngine::GetLevel() const { return static_cast<LogLevel>(st().level.load()); }

bool LogEngine::Enabled(LogLevel level) const {
  const int v = static_cast<int>(level);
  return v >= static_cast<int>(LogLevel::Trace) && v < static_cast<int>(LogLevel::Off) && v >= st().level.load();
}

uint64_t LogEngine::AddSink(LogSink fn) {
  if (!fn) return 0;
  State& s = st();
  auto sk = std::make_shared<Sink>();
  sk->fn = std::move(fn);
  std::lock_guard<std::mutex> g(s.sinks_mu);
  sk->id = s.next_sink_id++;
  s.sinks.push_back(sk);
  return sk->id;
}

Status LogEngine::RemoveSink(uint64_t id) {
  State& s = st();
  std::shared_ptr<Sink> target;
  {
    std::lock_guard<std::mutex> g(s.sinks_mu);
    auto it = std::find_if(s.sinks.begin(), s.sinks.end(), [id](const std::shared_ptr<Sink>& p) { return p->id == id; });
    if (it == s.sinks.end()) return MakeError(Errc::kNotFound, "id %llu", static_cast<unsigned long long>(id));
    target = *it;
    s.sinks.erase(it);
  }
  target->removed.store(true);
  if (t_current_sink != target.get()) {
    std::lock_guard<std::mutex> wait(target->call_mu);  // 等在途回调结束
  }
  return Status::Ok();
}

void LogEngine::Write(LogLevel level, const char* tag, const char* file, int line, const char* message) {
  if (!Enabled(level)) return;
  try {
    Record r;
    r.rec.level = level;
    r.rec.time_ms = platform::wall_ms();
    r.rec.thread_id = platform::current_thread_id();
    if (tag) r.rec.tag = tag;
    r.rec.file = BaseName(file);
    r.rec.line = line;
    if (message) r.rec.message = message;
    // 多行消息折成一行，保证每条记录在文件里占一行
    for (char& c : r.rec.message) {
      if (c == '\n' || c == '\r') c = ' ';
    }
    Submit(std::move(r));
  } catch (...) {
    // 写日志绝不能把异常抛给调用方（内存不足时静默丢弃这一条）
  }
}

void LogEngine::Writef(LogLevel level, const char* tag, const char* file, int line, const char* fmt, ...) {
  va_list ap;
  va_start(ap, fmt);
  Writev(level, tag, file, line, fmt, ap);
  va_end(ap);
}

void LogEngine::Writev(LogLevel level, const char* tag, const char* file, int line, const char* fmt, va_list ap) {
  if (!fmt || !Enabled(level)) return;
  char stack_buf[1024];
  va_list ap2;
  va_copy(ap2, ap);
  const int need = std::vsnprintf(stack_buf, sizeof(stack_buf), fmt, ap);
  if (need < 0) {
    va_end(ap2);
    Write(level, tag, file, line, "(log format error)");
    return;
  }
  if (static_cast<size_t>(need) < sizeof(stack_buf)) {
    va_end(ap2);
    Write(level, tag, file, line, stack_buf);
    return;
  }
  std::string big;
  try {
    big.resize(static_cast<size_t>(need) + 1);
    std::vsnprintf(&big[0], big.size(), fmt, ap2);
    big.resize(static_cast<size_t>(need));
  } catch (...) {
    big = "(log message too large)";
  }
  va_end(ap2);
  Write(level, tag, file, line, big.c_str());
}

Status LogEngine::Flush(int timeout_ms) {
  State& s = st();
  {
    std::unique_lock<std::mutex> lk(s.mu);
    if (s.async) {
#if COMMON_HAS_THREADS
      if (s.worker.get_id() == std::this_thread::get_id()) return Status::Ok();  // sink 内调用：不能等自己
#endif
      const uint64_t target = s.submitted;
      auto done = [&] { return s.processed >= target || !s.async; };
      if (timeout_ms < 0) {
        s.cv_done.wait(lk, done);
      } else if (!s.cv_done.wait_for(lk, std::chrono::milliseconds(timeout_ms), done)) {
        return MakeError(Errc::kTimeout, "timeout after %d ms", timeout_ms);
      }
    }
  }
  std::lock_guard<std::mutex> io(s.io_mu);
  if (s.file) platform::fsync_file(s.file);
  std::fflush(stderr);
  return Status::Ok();
}

void ReportCallbackException(const char* where) noexcept {
  LogEngine::Instance().Writef(LogLevel::Error, "yc", nullptr, 0, "exception thrown from host callback in %s",
                               where ? where : "?");
}

}  // namespace clog

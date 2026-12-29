// log.cpp —— 进程级日志实现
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
//   - remove_sink 通过每个 sink 自带的调用锁等待在途回调结束，保证返回后不再被调用；
//   - flush 用“已提交序号 / 已处理序号”判断进度，不依赖队列是否为空，
//     因此不会出现队列刚被取空、记录还没写出就返回的竞态。
#include <yc/yc_log.h>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <deque>
#include <memory>
#include <mutex>
#include <string>
#include <vector>

#if YC_HAS_THREADS
#include <thread>
#endif

#if defined(__ANDROID__)
#include <android/log.h>
#endif

#include "../internal/platform.h"
#include "../internal/yc_internal.h"

namespace {

using namespace yc;

struct Record {
  int32_t level = YC_LOG_INFO;
  int64_t time_ms = 0;
  uint64_t thread_id = 0;
  std::string tag;
  std::string file;
  int32_t line = 0;
  std::string message;
  bool from_sink = false;  // 在 sink 回调里产生的记录，不再转发给 sink
};

struct Sink {
  uint64_t id = 0;
  yc_log_sink_fn fn = nullptr;
  void* user = nullptr;
  std::atomic<bool> removed{false};
  std::mutex call_mu;  // 调用期间持有，remove 借此等待在途回调结束
};

struct State {
  std::mutex mu;  // 保护以下配置与队列
  yc_log_config cfg{};
  std::atomic<int32_t> level{YC_LOG_INFO};

  std::string file_path;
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
#if YC_HAS_THREADS
  std::thread worker;
#endif

  std::mutex io_mu;    // 串行化控制台与文件写入；同时保护 cfg / file*
  std::mutex init_mu;  // 串行化 init / shutdown
};

State& st() {
  static State* s = [] {
    auto* p = new State();
    yc_log_config_init(&p->cfg);
    p->cfg.async = 0;
    return p;
  }();
  return *s;
}

thread_local const Sink* t_current_sink = nullptr;  // 当前线程正在执行的 sink

const char* level_name(int32_t level) {
  switch (level) {
    case YC_LOG_TRACE: return "TRACE";
    case YC_LOG_DEBUG: return "DEBUG";
    case YC_LOG_INFO: return "INFO ";
    case YC_LOG_WARN: return "WARN ";
    case YC_LOG_ERROR: return "ERROR";
    default: return "?????";
  }
}

const char* base_name(const char* path) {
  if (!path) return "";
  const char* b = path;
  for (const char* p = path; *p; ++p) {
    if (*p == '/' || *p == '\\') b = p + 1;
  }
  return b;
}

std::string format_line(const Record& r) {
  char ts[32];
  platform::format_local_time(r.time_ms, ts, sizeof(ts));
  std::string out;
  out.reserve(r.message.size() + 64);
  out += ts;
  out += ' ';
  out += level_name(r.level);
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
void rotate_locked(State& s) {
  if (!s.file) return;
  std::fclose(s.file);
  s.file = nullptr;
  const int keep = s.cfg.max_files > 0 ? s.cfg.max_files : 0;
  if (keep == 0) {
    platform::remove_file(s.file_path);
  } else {
    platform::remove_file(s.file_path + "." + std::to_string(keep));
    for (int i = keep - 1; i >= 1; --i) {
      const std::string from = s.file_path + "." + std::to_string(i);
      if (platform::file_exists(from)) platform::replace_file(from, s.file_path + "." + std::to_string(i + 1));
    }
    platform::replace_file(s.file_path, s.file_path + ".1");
  }
  s.file = platform::fopen_utf8(s.file_path, "ab");
  s.file_size = 0;
}

void write_outputs(State& s, const Record& r) {
  const std::string line = format_line(r);
  std::lock_guard<std::mutex> io(s.io_mu);
  if (s.cfg.console) {
#if defined(__ANDROID__)
    static const int prio[] = {ANDROID_LOG_VERBOSE, ANDROID_LOG_DEBUG, ANDROID_LOG_INFO,
                               ANDROID_LOG_WARN, ANDROID_LOG_ERROR};
    const int p = (r.level >= 0 && r.level <= 4) ? prio[r.level] : ANDROID_LOG_INFO;
    __android_log_write(p, r.tag.empty() ? "yc" : r.tag.c_str(), r.message.c_str());
#else
    std::fputs(line.c_str(), stderr);
#endif
  }
  if (s.file) {
    const uint64_t max = s.cfg.max_file_bytes;
    if (max > 0 && s.file_size > 0 && s.file_size + line.size() > max) rotate_locked(s);
    if (s.file && std::fwrite(line.data(), 1, line.size(), s.file) == line.size()) s.file_size += line.size();
  }
}

void dispatch_sinks(State& s, const Record& r) {
  if (r.from_sink) return;
  std::vector<std::shared_ptr<Sink>> snapshot;
  {
    std::lock_guard<std::mutex> g(s.sinks_mu);
    if (s.sinks.empty()) return;
    snapshot = s.sinks;
  }
  yc_log_record rec{};
  rec.struct_size = sizeof(rec);
  rec.level = r.level;
  rec.time_ms = r.time_ms;
  rec.thread_id = r.thread_id;
  rec.tag = r.tag.c_str();
  rec.file = r.file.c_str();
  rec.line = r.line;
  rec.message = r.message.c_str();
  for (const auto& sk : snapshot) {
    if (sk->removed.load()) continue;
    std::lock_guard<std::mutex> call(sk->call_mu);
    if (sk->removed.load()) continue;
    const Sink* prev = t_current_sink;
    t_current_sink = sk.get();
    try {
      sk->fn(&rec, sk->user);
    } catch (...) {
      // sink 里的异常不能再写日志转发给 sink，这里直接写控制台
      std::lock_guard<std::mutex> io(s.io_mu);
      std::fputs("yc_log: exception thrown from log sink\n", stderr);
    }
    t_current_sink = prev;
  }
}

void emit(State& s, const Record& r) {
  write_outputs(s, r);
  dispatch_sinks(s, r);
}

#if YC_HAS_THREADS
void worker_loop(State* s, uint64_t gen) {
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
      Record warn;
      warn.level = YC_LOG_WARN;
      warn.time_ms = platform::wall_ms();
      warn.tag = "yc";
      warn.message = "log queue full, dropped " + std::to_string(dropped) + " records";
      write_outputs(*s, warn);
    }
    for (const Record& r : batch) emit(*s, r);
    {
      std::lock_guard<std::mutex> io(s->io_mu);
      if (s->file) std::fflush(s->file);
      if (s->cfg.console) std::fflush(stderr);
    }
    lk.lock();
    // 已被替换的旧代线程不再参与计数，避免干扰新一代的 flush 进度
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
void stop_worker(State& s) {
#if YC_HAS_THREADS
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
      write_outputs(s, r);
    } else {
      emit(s, r);
    }
  }
#else
  (void)s;
#endif
}

void submit(Record&& r) {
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
  emit(s, r);
}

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
    if (cfg.level < YC_LOG_TRACE || cfg.level > YC_LOG_OFF)
      return set_error(YC_E_INVALID_ARG, "yc_log_init: invalid level %d", cfg.level);
#if !YC_HAS_THREADS
    cfg.async = 0;
#endif
    if (t_current_sink) return set_error(YC_E_STATE, "yc_log_init: cannot be called inside a log sink");
    State& s = st();
    std::lock_guard<std::mutex> init_guard(s.init_mu);
    stop_worker(s);  // join 时工作线程会写完队列

    int32_t result = YC_OK;
    {
      std::lock_guard<std::mutex> io(s.io_mu);
      if (s.file) {
        std::fclose(s.file);
        s.file = nullptr;
      }
      s.file_path = cfg.file_path ? cfg.file_path : "";
      cfg.file_path = nullptr;  // 不保留调用方的指针
      s.cfg = cfg;
      s.file_size = 0;
      if (!s.file_path.empty()) {
        platform::make_dirs(platform::parent_dir(s.file_path));
        s.file = platform::fopen_utf8(s.file_path, "ab");
        if (!s.file) {
          result = set_error(YC_E_IO, "yc_log_init: cannot open %s", s.file_path.c_str());
        } else {
          std::fseek(s.file, 0, SEEK_END);
          const long pos = std::ftell(s.file);
          s.file_size = pos > 0 ? static_cast<uint64_t>(pos) : 0;
        }
      }
    }
    s.level.store(cfg.level);
#if YC_HAS_THREADS
    if (cfg.async) {
      std::lock_guard<std::mutex> g(s.mu);
      s.async = true;
      s.queue_cap = cfg.queue_capacity > 0 ? cfg.queue_capacity : 10000;
      s.worker = std::thread(worker_loop, &s, s.gen);
    }
#endif
    return result;
  });
}

YC_API void YC_CALL yc_log_shutdown(void) {
  guarded_void("yc_log_shutdown", [] {
    if (t_current_sink) {
      (void)set_error(YC_E_STATE, "yc_log_shutdown: cannot be called inside a log sink");
      return;
    }
    State& s = st();
    std::lock_guard<std::mutex> init_guard(s.init_mu);
    stop_worker(s);
    {
      std::lock_guard<std::mutex> io(s.io_mu);
      if (s.file) {
        std::fclose(s.file);
        s.file = nullptr;
      }
      s.file_path.clear();
      yc_log_config_init(&s.cfg);
      s.cfg.async = 0;
    }
    s.level.store(YC_LOG_INFO);
    std::vector<std::shared_ptr<Sink>> old;
    {
      std::lock_guard<std::mutex> g(s.sinks_mu);
      old.swap(s.sinks);
    }
    for (auto& sk : old) sk->removed.store(true);
  });
}

YC_API int32_t YC_CALL yc_log_set_level(int32_t level) {
  if (level < YC_LOG_TRACE || level > YC_LOG_OFF)
    return set_error(YC_E_INVALID_ARG, "yc_log_set_level: invalid level %d", level);
  st().level.store(level);
  return YC_OK;
}

YC_API int32_t YC_CALL yc_log_get_level(void) { return st().level.load(); }

YC_API int32_t YC_CALL yc_log_add_sink(yc_log_sink_fn fn, void* user, uint64_t* out_id) {
  return guarded("yc_log_add_sink", [&]() -> int32_t {
    if (!fn) return set_error(YC_E_INVALID_ARG, "yc_log_add_sink: fn is NULL");
    State& s = st();
    auto sk = std::make_shared<Sink>();
    sk->fn = fn;
    sk->user = user;
    std::lock_guard<std::mutex> g(s.sinks_mu);
    sk->id = s.next_sink_id++;
    s.sinks.push_back(sk);
    if (out_id) *out_id = sk->id;
    return YC_OK;
  });
}

YC_API int32_t YC_CALL yc_log_remove_sink(uint64_t id) {
  return guarded("yc_log_remove_sink", [&]() -> int32_t {
    State& s = st();
    std::shared_ptr<Sink> target;
    {
      std::lock_guard<std::mutex> g(s.sinks_mu);
      auto it = std::find_if(s.sinks.begin(), s.sinks.end(),
                             [id](const std::shared_ptr<Sink>& p) { return p->id == id; });
      if (it == s.sinks.end()) return set_error(YC_E_NOT_FOUND, "yc_log_remove_sink: id %llu", static_cast<unsigned long long>(id));
      target = *it;
      s.sinks.erase(it);
    }
    target->removed.store(true);
    if (t_current_sink != target.get()) {
      std::lock_guard<std::mutex> wait(target->call_mu);  // 等在途回调结束
    }
    return YC_OK;
  });
}

YC_API void YC_CALL yc_log_write(int32_t level, const char* tag, const char* file, int32_t line,
                                 const char* message) {
  if (level < YC_LOG_TRACE || level >= YC_LOG_OFF) return;
  State& s = st();
  if (level < s.level.load()) return;
  guarded_void("yc_log_write", [&] {
    Record r;
    r.level = level;
    r.time_ms = platform::wall_ms();
    r.thread_id = platform::current_thread_id();
    if (tag) r.tag = tag;
    r.file = base_name(file);
    r.line = line;
    if (message) r.message = message;
    // 多行消息折成一行，保证每条记录在文件里占一行
    for (char& c : r.message) {
      if (c == '\n' || c == '\r') c = ' ';
    }
    submit(std::move(r));
  });
}

YC_API void YC_CALL yc_log_writef(int32_t level, const char* tag, const char* file, int32_t line,
                                  const char* fmt, ...) {
  if (level < YC_LOG_TRACE || level >= YC_LOG_OFF || !fmt) return;
  if (level < st().level.load()) return;
  char stack_buf[1024];
  va_list ap;
  va_start(ap, fmt);
  va_list ap2;
  va_copy(ap2, ap);
  const int need = std::vsnprintf(stack_buf, sizeof(stack_buf), fmt, ap);
  va_end(ap);
  if (need < 0) {
    va_end(ap2);
    yc_log_write(level, tag, file, line, "(log format error)");
    return;
  }
  if (static_cast<size_t>(need) < sizeof(stack_buf)) {
    va_end(ap2);
    yc_log_write(level, tag, file, line, stack_buf);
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
  yc_log_write(level, tag, file, line, big.c_str());
}

YC_API int32_t YC_CALL yc_log_flush(int32_t timeout_ms) {
  return guarded("yc_log_flush", [&]() -> int32_t {
    State& s = st();
    {
      std::unique_lock<std::mutex> lk(s.mu);
      if (s.async) {
#if YC_HAS_THREADS
        if (s.worker.get_id() == std::this_thread::get_id()) return YC_OK;  // sink 内调用：不能等自己
#endif
        const uint64_t target = s.submitted;
        auto done = [&] { return s.processed >= target || !s.async; };
        if (timeout_ms < 0) {
          s.cv_done.wait(lk, done);
        } else if (!s.cv_done.wait_for(lk, std::chrono::milliseconds(timeout_ms), done)) {
          return set_error(YC_E_TIMEOUT, "yc_log_flush: timeout after %d ms", timeout_ms);
        }
      }
    }
    std::lock_guard<std::mutex> io(s.io_mu);
    if (s.file) platform::fsync_file(s.file);
    std::fflush(stderr);
    return YC_OK;
  });
}

}  // extern "C"

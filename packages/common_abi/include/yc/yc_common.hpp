// yc_common.hpp —— yc_common 的 header-only C++17 包装（可选）
//
// 只调用 C 接口，不进入导出面；修改它不影响 ABI。
// 提供 RAII 句柄、std::function 回调适配与错误码到 Status 的转换。
#ifndef YC_COMMON_HPP
#define YC_COMMON_HPP

#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "yc_common.h"

namespace yc {

// 错误码 + 详情
class Status {
 public:
  Status() = default;
  explicit Status(int32_t code) : code_(code) {
    if (code_ != YC_OK) message_ = yc_last_error_message();
  }
  bool ok() const { return code_ == YC_OK; }
  explicit operator bool() const { return ok(); }
  int32_t code() const { return code_; }
  const char* name() const { return yc_error_name(code_); }
  // 详细描述；为空时返回通用描述
  std::string message() const { return message_.empty() ? std::string(yc_error_message(code_)) : message_; }

 private:
  int32_t code_ = YC_OK;
  std::string message_;
};

namespace detail {
struct Freer {
  void operator()(void* p) const { yc_free(p); }
};
inline std::string take_string(char* p, size_t n) {
  std::unique_ptr<char, Freer> guard(p);
  return std::string(p, n);
}
inline std::string take_bytes(void* p, size_t n) {
  std::unique_ptr<void, Freer> guard(p);
  return std::string(static_cast<const char*>(p), n);
}
using Task = std::function<void()>;
inline void YC_CALL run_task(void* u) {
  std::unique_ptr<Task> t(static_cast<Task*>(u));
  (*t)();
}
inline void YC_CALL drop_task(void* u) { delete static_cast<Task*>(u); }
}  // namespace detail

// ---------------- codec ----------------
inline std::optional<std::string> base64_encode(std::string_view data, bool url_safe = false, bool pad = true) {
  char* out = nullptr;
  size_t n = 0;
  if (yc_base64_encode(data.data(), data.size(), url_safe, pad, &out, &n) != YC_OK) return std::nullopt;
  return detail::take_string(out, n);
}
inline std::optional<std::string> base64_decode(std::string_view text) {
  void* out = nullptr;
  size_t n = 0;
  if (yc_base64_decode(text.data(), text.size(), &out, &n) != YC_OK) return std::nullopt;
  return detail::take_bytes(out, n);
}
inline std::optional<std::string> hex_encode(std::string_view data, bool upper = false) {
  char* out = nullptr;
  size_t n = 0;
  if (yc_hex_encode(data.data(), data.size(), upper, &out, &n) != YC_OK) return std::nullopt;
  return detail::take_string(out, n);
}
inline std::optional<std::string> hex_decode(std::string_view text) {
  void* out = nullptr;
  size_t n = 0;
  if (yc_hex_decode(text.data(), text.size(), &out, &n) != YC_OK) return std::nullopt;
  return detail::take_bytes(out, n);
}

// ---------------- hash ----------------
inline std::string hash_hex(int32_t algo, std::string_view data) {
  uint8_t d[YC_HASH_MAX_DIGEST];
  size_t n = 0;
  if (yc_hash(algo, data.data(), data.size(), d, sizeof(d), &n) != YC_OK) return std::string();
  return hex_encode(std::string_view(reinterpret_cast<const char*>(d), n)).value_or(std::string());
}

// ---------------- executor ----------------
class Executor {
 public:
  Executor() = default;
  explicit Executor(int32_t kind, int32_t threads = 0, const char* name = nullptr) {
    yc_executor_config cfg;
    yc_executor_config_init(&cfg);
    cfg.kind = kind;
    cfg.threads = threads;
    cfg.name = name;
    status_ = Status(yc_executor_create(&cfg, &h_));
  }
  ~Executor() { reset(); }
  Executor(Executor&& o) noexcept : h_(std::exchange(o.h_, nullptr)), status_(std::move(o.status_)) {}
  Executor& operator=(Executor&& o) noexcept {
    if (this != &o) {
      reset();
      h_ = std::exchange(o.h_, nullptr);
      status_ = std::move(o.status_);
    }
    return *this;
  }
  Executor(const Executor&) = delete;
  Executor& operator=(const Executor&) = delete;

  const Status& status() const { return status_; }
  yc_executor* get() const { return h_; }

  Status post(std::function<void()> fn) {
    auto* t = new detail::Task(std::move(fn));
    const int32_t rc = yc_executor_post(h_, detail::run_task, t, detail::drop_task);
    if (rc != YC_OK) delete t;
    return Status(rc);
  }
  Status post_delayed(int64_t delay_ms, std::function<void()> fn, uint64_t* task_id = nullptr) {
    auto* t = new detail::Task(std::move(fn));
    const int32_t rc = yc_executor_post_delayed(h_, delay_ms, detail::run_task, t, detail::drop_task, task_id);
    if (rc != YC_OK) delete t;
    return Status(rc);
  }
  Status cancel(uint64_t task_id) { return Status(yc_executor_cancel(h_, task_id)); }
  int32_t run_pending(int32_t budget_ms = 0) { return yc_executor_run_pending(h_, budget_ms); }
  void reset(bool drain = true) {
    if (h_) yc_executor_destroy(std::exchange(h_, nullptr), drain ? 1 : 0);
  }

 private:
  yc_executor* h_ = nullptr;
  Status status_;
};

// ---------------- bus ----------------
class Bus {
 public:
  using Handler = std::function<void(std::string_view topic, std::string_view payload)>;
  explicit Bus(yc_executor* delivery = nullptr) { status_ = Status(yc_bus_create(delivery, &h_)); }
  ~Bus() {
    if (h_) yc_bus_destroy(h_);
  }
  Bus(const Bus&) = delete;
  Bus& operator=(const Bus&) = delete;

  const Status& status() const { return status_; }

  // 返回订阅 id，失败返回 0
  uint64_t subscribe(const std::string& pattern, Handler fn) {
    auto* h = new Handler(std::move(fn));
    uint64_t id = 0;
    const int32_t rc = yc_bus_subscribe(
        h_, pattern.c_str(),
        [](const yc_event* ev, void* u) {
          (*static_cast<Handler*>(u))(ev->topic,
                                     std::string_view(static_cast<const char*>(ev->data), ev->size));
        },
        h, [](void* u) { delete static_cast<Handler*>(u); }, &id);
    if (rc != YC_OK) {
      delete h;
      return 0;
    }
    return id;
  }
  Status unsubscribe(uint64_t id) { return Status(yc_bus_unsubscribe(h_, id)); }
  int32_t publish(const std::string& topic, std::string_view payload = {}) {
    return yc_bus_publish(h_, topic.c_str(), payload.data(), payload.size());
  }
  Status post(const std::string& topic, std::string_view payload = {}) {
    return Status(yc_bus_post(h_, topic.c_str(), payload.data(), payload.size()));
  }

 private:
  yc_bus* h_ = nullptr;
  Status status_;
};

// ---------------- kv ----------------
class Kv {
 public:
  Kv() = default;
  explicit Kv(const std::string& dir) { status_ = Status(yc_kv_open(dir.c_str(), &h_)); }
  ~Kv() { close(); }
  Kv(Kv&& o) noexcept : h_(std::exchange(o.h_, nullptr)), status_(std::move(o.status_)) {}
  Kv& operator=(Kv&& o) noexcept {
    if (this != &o) {
      close();
      h_ = std::exchange(o.h_, nullptr);
      status_ = std::move(o.status_);
    }
    return *this;
  }
  Kv(const Kv&) = delete;
  Kv& operator=(const Kv&) = delete;

  const Status& status() const { return status_; }
  bool is_open() const { return h_ != nullptr; }

  Status put(const std::string& key, std::string_view value) {
    return Status(yc_kv_put(h_, key.c_str(), value.data(), value.size()));
  }
  std::optional<std::string> get(const std::string& key) const {
    void* p = nullptr;
    size_t n = 0;
    if (yc_kv_get(h_, key.c_str(), &p, &n) != YC_OK) return std::nullopt;
    return detail::take_bytes(p, n);
  }
  Status remove(const std::string& key) { return Status(yc_kv_remove(h_, key.c_str())); }
  bool contains(const std::string& key) const { return yc_kv_contains(h_, key.c_str()) == 1; }
  int64_t count() const { return yc_kv_count(h_); }
  std::vector<std::pair<std::string, std::string>> scan(const std::string& prefix = {}) const {
    std::vector<std::pair<std::string, std::string>> out;
    yc_kv_foreach(
        h_, prefix.c_str(),
        [](const char* k, const void* d, size_t n, void* u) -> int32_t {
          static_cast<std::vector<std::pair<std::string, std::string>>*>(u)->emplace_back(
              k, std::string(static_cast<const char*>(d), n));
          return 0;
        },
        &out);
    return out;
  }
  Status sync() { return Status(yc_kv_sync(h_)); }
  void close() {
    if (h_) yc_kv_close(std::exchange(h_, nullptr));
  }

 private:
  yc_kv* h_ = nullptr;
  Status status_;
};

// ---------------- media ----------------
// 媒体信息（RAII）。构造失败时 status() 给出错误码，字段访问返回空值。
class MediaInfo {
 public:
  MediaInfo() = default;
  MediaInfo(const std::string& path, bool with_cover = true) {
    yc_media_info* info = nullptr;
    code_ = yc_media_read_info(path.c_str(), with_cover ? 1 : 0, &info);
    info_.reset(info);
  }
  MediaInfo(MediaInfo&& o) noexcept : info_(std::exchange(o.info_, nullptr)), code_(o.code_) {}
  MediaInfo& operator=(MediaInfo&& o) noexcept {
    if (this != &o) {
      reset();
      info_ = std::exchange(o.info_, nullptr);
      code_ = o.code_;
    }
    return *this;
  }
  MediaInfo(const MediaInfo&) = delete;
  MediaInfo& operator=(const MediaInfo&) = delete;
  ~MediaInfo() { reset(); }

  Status status() const { return Status(code_); }
  explicit operator bool() const { return info_ != nullptr; }
  void reset() {
    if (info_) yc_media_info_free(info_.release());
  }

  int32_t format() const { return info_ ? info_->format : YC_MEDIA_UNKNOWN; }
  int64_t duration_ms() const { return info_ ? info_->duration_ms : 0; }
  int32_t bitrate_kbps() const { return info_ ? info_->bitrate_kbps : 0; }
  int32_t sample_rate() const { return info_ ? info_->sample_rate : 0; }
  int32_t channels() const { return info_ ? info_->channels : 0; }
  int32_t year() const { return info_ ? info_->year : 0; }
  int32_t track() const { return info_ ? info_->track : 0; }
  int32_t disc() const { return info_ ? info_->disc : 0; }
  std::string title() const { return str(&yc_media_info::title); }
  std::string artist() const { return str(&yc_media_info::artist); }
  std::string album() const { return str(&yc_media_info::album); }
  std::string album_artist() const { return str(&yc_media_info::album_artist); }
  std::string genre() const { return str(&yc_media_info::genre); }
  std::string lyrics() const { return str(&yc_media_info::lyrics); }
  std::string cover_mime() const { return str(&yc_media_info::cover_mime); }
  std::string cover() const {
    if (!info_ || !info_->cover) return {};
    return std::string(static_cast<const char*>(info_->cover), info_->cover_size);
  }

 private:
  using Field = const char* yc_media_info::*;
  std::string str(Field f) const {
    const char* v = info_ ? (info_.get()->*f) : nullptr;
    return v ? std::string(v) : std::string();
  }
  struct Deleter {
    void operator()(yc_media_info* p) const { yc_media_info_free(p); }
  };
  std::unique_ptr<yc_media_info, Deleter> info_;
  int32_t code_ = YC_OK;
};

// LRC 歌词（RAII）
class Lrc {
 public:
  Lrc() = default;
  explicit Lrc(std::string_view text) {
    yc_lrc* lrc = nullptr;
    code_ = yc_lrc_parse(text.data(), text.size(), &lrc);
    lrc_.reset(lrc);
  }
  Lrc(Lrc&& o) noexcept : lrc_(std::exchange(o.lrc_, nullptr)), code_(o.code_) {}
  Lrc& operator=(Lrc&& o) noexcept {
    if (this != &o) {
      reset();
      lrc_ = std::exchange(o.lrc_, nullptr);
      code_ = o.code_;
    }
    return *this;
  }
  Lrc(const Lrc&) = delete;
  Lrc& operator=(const Lrc&) = delete;
  ~Lrc() { reset(); }

  Status status() const { return Status(code_); }
  explicit operator bool() const { return lrc_ != nullptr; }
  void reset() {
    if (lrc_) yc_lrc_free(lrc_.release());
  }

  size_t count() const { return lrc_ ? static_cast<size_t>(yc_lrc_count(lrc_.get())) : 0; }
  // 第 index 行；越界返回 nullopt。字符串指向 lrc 内部存储，复制后长期使用
  std::optional<yc_lrc_line> at(int32_t index) const {
    yc_lrc_line line;
    line.struct_size = static_cast<uint32_t>(sizeof(line));
    if (!lrc_ || yc_lrc_line_at(lrc_.get(), index, &line) != YC_OK) return std::nullopt;
    return line;
  }
  int32_t index_at(int64_t position_ms) const { return lrc_ ? yc_lrc_index_at(lrc_.get(), position_ms) : -1; }
  std::optional<std::string> tag(std::string_view name) const {
    const std::string n(name);
    const char* v = lrc_ ? yc_lrc_tag(lrc_.get(), n.c_str()) : nullptr;
    if (!v) return std::nullopt;
    return std::string(v);
  }

 private:
  struct Deleter {
    void operator()(yc_lrc* p) const { yc_lrc_free(p); }
  };
  std::unique_ptr<yc_lrc, Deleter> lrc_;
  int32_t code_ = YC_OK;
};

}  // namespace yc

#endif  // YC_COMMON_HPP

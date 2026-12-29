// bus.cpp —— 事件总线
//
// 订阅表用 shared_ptr<Sub> 保存，发布时在锁内拷贝匹配的订阅者快照、锁外回调。
// 每个订阅者有一把调用锁：unsubscribe 借此等待其在途回调结束，从而保证
// “返回后不再被调用”。在订阅者自己的回调里退订时（线程局部标记识别）不等待。
//
// 异步事件：载荷拷贝进 PostedEvent，投递到执行器；任务持有 Impl 的 shared_ptr，
// 总线销毁后仍在途的任务发现 destroyed 标记即直接丢弃。
#include <yc/yc_bus.h>
#include <yc/yc_log.h>

#include <algorithm>
#include <atomic>
#include <memory>
#include <mutex>
#include <string>
#include <vector>

#include "../internal/yc_internal.h"

namespace {

using namespace yc;

struct Sub {
  uint64_t id = 0;
  std::string pattern;
  std::vector<std::string> segs;
  yc_event_fn fn = nullptr;
  void* user = nullptr;
  yc_task_fn cleanup = nullptr;
  std::atomic<bool> removed{false};
  std::atomic<bool> cleaned{false};
  std::recursive_mutex call_mu;  // 可重入：同一订阅者回调内同步 publish 到自己
};

thread_local const Sub* t_current_sub = nullptr;

std::vector<std::string> split(const std::string& s) {
  std::vector<std::string> out;
  size_t start = 0;
  for (;;) {
    const size_t p = s.find('.', start);
    out.push_back(s.substr(start, p == std::string::npos ? std::string::npos : p - start));
    if (p == std::string::npos) break;
    start = p + 1;
  }
  return out;
}

// 模式匹配：'*' 恰好一段，'#' 零或多段
bool match(const std::vector<std::string>& pat, size_t pi, const std::vector<std::string>& top, size_t ti) {
  while (pi < pat.size()) {
    const std::string& p = pat[pi];
    if (p == "#") {
      if (pi + 1 == pat.size()) return true;
      for (size_t k = ti; k <= top.size(); ++k) {
        if (match(pat, pi + 1, top, k)) return true;
      }
      return false;
    }
    if (ti >= top.size()) return false;
    if (p != "*" && p != top[ti]) return false;
    ++pi;
    ++ti;
  }
  return ti == top.size();
}

bool valid_topic(const char* t) {
  if (!t || !*t) return false;
  for (const char* p = t; *p; ++p) {
    if (*p == '*' || *p == '#') return false;
  }
  return true;
}

void cleanup_sub(const std::shared_ptr<Sub>& s) {
  if (s->cleanup && !s->cleaned.exchange(true)) {
    call_host("bus subscriber cleanup", [&] { s->cleanup(s->user); });
  }
}

struct Impl {
  std::mutex mu;
  std::vector<std::shared_ptr<Sub>> subs;
  uint64_t next_id = 1;
  std::atomic<uint64_t> seq{0};
  yc_executor* delivery = nullptr;
  bool own_delivery = false;
  std::atomic<bool> destroyed{false};

  ~Impl() {
    if (own_delivery && delivery) yc_executor_destroy(delivery, 0);
  }

  std::vector<std::shared_ptr<Sub>> matching(const std::string& topic) {
    const std::vector<std::string> segs = split(topic);
    std::vector<std::shared_ptr<Sub>> out;
    std::lock_guard<std::mutex> g(mu);
    for (const auto& s : subs) {
      if (match(s->segs, 0, segs, 0)) out.push_back(s);
    }
    return out;
  }

  int32_t deliver(const std::string& topic, const void* data, size_t size, uint64_t seqno) {
    const auto targets = matching(topic);
    yc_event ev{};
    ev.struct_size = sizeof(ev);
    ev.topic = topic.c_str();
    ev.data = size ? data : nullptr;
    ev.size = size;
    ev.seq = seqno;
    int32_t n = 0;
    for (const auto& s : targets) {
      if (s->removed.load()) continue;
      std::lock_guard<std::recursive_mutex> call(s->call_mu);
      if (s->removed.load()) continue;
      const Sub* prev = t_current_sub;
      t_current_sub = s.get();
      try {
        s->fn(&ev, s->user);
      } catch (const std::exception& e) {
        yc_log_writef(YC_LOG_ERROR, "yc.bus", nullptr, 0, "subscriber '%s' threw: %s", s->pattern.c_str(), e.what());
      } catch (...) {
        yc_log_writef(YC_LOG_ERROR, "yc.bus", nullptr, 0, "subscriber '%s' threw unknown exception", s->pattern.c_str());
      }
      t_current_sub = prev;
      ++n;
    }
    return n;
  }
};

struct PostedEvent {
  std::shared_ptr<Impl> impl;
  std::string topic;
  std::string payload;
  uint64_t seq = 0;
};

void YC_CALL run_posted(void* p) {
  std::unique_ptr<PostedEvent> ev(static_cast<PostedEvent*>(p));
  if (ev->impl->destroyed.load()) return;
  ev->impl->deliver(ev->topic, ev->payload.data(), ev->payload.size(), ev->seq);
}

void YC_CALL drop_posted(void* p) { delete static_cast<PostedEvent*>(p); }

struct Handle {
  std::shared_ptr<Impl> impl;
};

Impl* get(yc_bus* b) { return b ? reinterpret_cast<Handle*>(b)->impl.get() : nullptr; }

}  // namespace

extern "C" {

YC_API int32_t YC_CALL yc_bus_create(yc_executor* delivery, yc_bus** out) {
  return guarded("yc_bus_create", [&]() -> int32_t {
    if (!out) return set_error(YC_E_INVALID_ARG, "yc_bus_create: out is NULL");
    *out = nullptr;
    auto im = std::make_shared<Impl>();
    im->delivery = delivery;
    if (!delivery && YC_HAS_THREADS) {
      yc_executor_config cfg;
      yc_executor_config_init(&cfg);
      cfg.kind = YC_EXECUTOR_SERIAL;
      cfg.name = "yc-bus";
      const int32_t rc = yc_executor_create(&cfg, &im->delivery);
      if (rc != YC_OK) return rc;
      im->own_delivery = true;
    }
    *out = reinterpret_cast<yc_bus*>(new Handle{im});
    return YC_OK;
  });
}

YC_API int32_t YC_CALL yc_bus_subscribe(yc_bus* bus, const char* pattern, yc_event_fn fn, void* user,
                                        yc_task_fn cleanup, uint64_t* out_sub_id) {
  return guarded("yc_bus_subscribe", [&]() -> int32_t {
    Impl* im = get(bus);
    if (!im || !pattern || !*pattern || !fn) return set_error(YC_E_INVALID_ARG, "yc_bus_subscribe: invalid argument");
    auto s = std::make_shared<Sub>();
    s->pattern = pattern;
    s->segs = split(s->pattern);
    for (const auto& seg : s->segs) {
      if (seg.empty()) return set_error(YC_E_INVALID_ARG, "yc_bus_subscribe: empty segment in '%s'", pattern);
      if (seg.size() > 1 && (seg.find('*') != std::string::npos || seg.find('#') != std::string::npos))
        return set_error(YC_E_INVALID_ARG, "yc_bus_subscribe: wildcard must be a whole segment in '%s'", pattern);
    }
    s->fn = fn;
    s->user = user;
    s->cleanup = cleanup;
    std::lock_guard<std::mutex> g(im->mu);
    s->id = im->next_id++;
    im->subs.push_back(s);
    if (out_sub_id) *out_sub_id = s->id;
    return YC_OK;
  });
}

YC_API int32_t YC_CALL yc_bus_unsubscribe(yc_bus* bus, uint64_t sub_id) {
  return guarded("yc_bus_unsubscribe", [&]() -> int32_t {
    Impl* im = get(bus);
    if (!im) return set_error(YC_E_INVALID_ARG, "yc_bus_unsubscribe: bus is NULL");
    std::shared_ptr<Sub> target;
    {
      std::lock_guard<std::mutex> g(im->mu);
      auto it = std::find_if(im->subs.begin(), im->subs.end(),
                             [sub_id](const std::shared_ptr<Sub>& p) { return p->id == sub_id; });
      if (it == im->subs.end())
        return set_error(YC_E_NOT_FOUND, "yc_bus_unsubscribe: subscription %llu not found", static_cast<unsigned long long>(sub_id));
      target = *it;
      im->subs.erase(it);
    }
    target->removed.store(true);
    if (t_current_sub != target.get()) {
      std::lock_guard<std::recursive_mutex> wait(target->call_mu);
    }
    cleanup_sub(target);
    return YC_OK;
  });
}

YC_API int32_t YC_CALL yc_bus_publish(yc_bus* bus, const char* topic, const void* data, size_t size) {
  return guarded("yc_bus_publish", [&]() -> int32_t {
    Impl* im = get(bus);
    if (!im || !valid_topic(topic) || (!data && size))
      return set_error(YC_E_INVALID_ARG, "yc_bus_publish: invalid argument");
    return im->deliver(topic, data, size, ++im->seq);
  });
}

YC_API int32_t YC_CALL yc_bus_post(yc_bus* bus, const char* topic, const void* data, size_t size) {
  return guarded("yc_bus_post", [&]() -> int32_t {
    Handle* h = reinterpret_cast<Handle*>(bus);
    if (!h || !valid_topic(topic) || (!data && size)) return set_error(YC_E_INVALID_ARG, "yc_bus_post: invalid argument");
    if (!h->impl->delivery) return set_error(YC_E_UNSUPPORTED, "yc_bus_post: no delivery executor (threads disabled)");
    auto* ev = new PostedEvent();
    ev->impl = h->impl;
    ev->topic = topic;
    if (size) ev->payload.assign(static_cast<const char*>(data), size);
    ev->seq = ++h->impl->seq;
    const int32_t rc = yc_executor_post(h->impl->delivery, run_posted, ev, drop_posted);
    if (rc != YC_OK) delete ev;
    return rc;
  });
}

YC_API int32_t YC_CALL yc_bus_subscriber_count(yc_bus* bus, const char* topic) {
  return guarded("yc_bus_subscriber_count", [&]() -> int32_t {
    Impl* im = get(bus);
    if (!im || !valid_topic(topic)) return set_error(YC_E_INVALID_ARG, "yc_bus_subscriber_count: invalid argument");
    return static_cast<int32_t>(im->matching(topic).size());
  });
}

YC_API void YC_CALL yc_bus_destroy(yc_bus* bus) {
  if (!bus) return;
  guarded_void("yc_bus_destroy", [&] {
    auto* h = reinterpret_cast<Handle*>(bus);
    std::shared_ptr<Impl> im = std::move(h->impl);
    delete h;
    im->destroyed.store(true);
    std::vector<std::shared_ptr<Sub>> subs;
    {
      std::lock_guard<std::mutex> g(im->mu);
      subs.swap(im->subs);
    }
    for (auto& s : subs) {
      s->removed.store(true);
      if (t_current_sub != s.get()) {
        std::lock_guard<std::recursive_mutex> wait(s->call_mu);
      }
      cleanup_sub(s);
    }
    // 自有投递执行器：丢弃未投递事件并等待在途回调结束（在投递线程内销毁时不等待）
    if (im->own_delivery) {
      yc_executor* ex = im->delivery;
      im->delivery = nullptr;
      im->own_delivery = false;
      yc_executor_destroy(ex, 0);
    }
  });
}

}  // extern "C"

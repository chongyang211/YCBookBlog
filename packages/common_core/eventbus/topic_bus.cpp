// eventbus/topic_bus.cpp — common::TopicBus 实现
//
// 订阅表用 shared_ptr<Sub> 保存，发布时在锁内拷贝匹配的订阅者快照、锁外回调。
// 每个订阅者有一把调用锁：Unsubscribe 借此等待其在途回调结束，从而保证
// “返回后不再被调用”。在订阅者自己的回调里退订时（线程局部标记识别）不等待。
//
// 异步事件：载荷拷贝进投递任务，任务持有 Impl 的 shared_ptr，
// 总线析构后仍在途的任务发现 destroyed 标记即直接丢弃。
#include "eventbus/topic_bus.h"

#include <algorithm>
#include <atomic>
#include <mutex>
#include <vector>

#include "base/build_config.h"
#include "executor/executor.h"
#include "log/log_engine.h"

namespace common {

namespace {

struct Sub {
  uint64_t id = 0;
  std::string pattern;
  std::vector<std::string> segs;
  TopicBus::Handler fn;
  std::function<void()> cleanup;
  std::atomic<bool> removed{false};
  std::atomic<bool> cleaned{false};
  std::recursive_mutex call_mu;  // 可重入：同一订阅者回调内同步 Publish 到自己
};

thread_local const Sub* t_current_sub = nullptr;

std::vector<std::string> Split(std::string_view s) {
  std::vector<std::string> out;
  size_t start = 0;
  for (;;) {
    const size_t p = s.find('.', start);
    out.emplace_back(s.substr(start, p == std::string_view::npos ? std::string_view::npos : p - start));
    if (p == std::string_view::npos) break;
    start = p + 1;
  }
  return out;
}

// 模式匹配：'*' 恰好一段，'#' 零或多段
bool Match(const std::vector<std::string>& pat, size_t pi, const std::vector<std::string>& top, size_t ti) {
  while (pi < pat.size()) {
    const std::string& p = pat[pi];
    if (p == "#") {
      if (pi + 1 == pat.size()) return true;
      for (size_t k = ti; k <= top.size(); ++k) {
        if (Match(pat, pi + 1, top, k)) return true;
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

bool ValidTopic(std::string_view t) {
  if (t.empty()) return false;
  return t.find_first_of("*#") == std::string_view::npos;
}

void CleanupSub(const std::shared_ptr<Sub>& s) {
  if (s->cleanup && !s->cleaned.exchange(true)) {
    clog::InvokeCallback("bus subscriber cleanup", [&] { s->cleanup(); });
  }
}

}  // namespace

struct TopicBus::Impl {
  mutable std::mutex mu;
  std::vector<std::shared_ptr<Sub>> subs;
  uint64_t next_id = 1;
  std::atomic<uint64_t> seq{0};
  Executor* delivery = nullptr;
  std::unique_ptr<Executor> own_delivery;
  std::atomic<bool> destroyed{false};

  std::vector<std::shared_ptr<Sub>> Matching(const std::string& topic) const {
    const std::vector<std::string> segs = Split(topic);
    std::vector<std::shared_ptr<Sub>> out;
    std::lock_guard<std::mutex> g(mu);
    for (const auto& s : subs) {
      if (Match(s->segs, 0, segs, 0)) out.push_back(s);
    }
    return out;
  }

  int Deliver(const std::string& topic, const void* data, size_t size, uint64_t seqno) const {
    const auto targets = Matching(topic);
    const Event ev{topic, size ? data : nullptr, size, seqno};
    int n = 0;
    for (const auto& s : targets) {
      if (s->removed.load()) continue;
      std::lock_guard<std::recursive_mutex> call(s->call_mu);
      if (s->removed.load()) continue;
      const Sub* prev = t_current_sub;
      t_current_sub = s.get();
      try {
        s->fn(ev);
      } catch (const std::exception& e) {
        clog::LogEngine::Instance().Writef(clog::LogLevel::Error, "yc.bus", nullptr, 0, "subscriber '%s' threw: %s",
                                           s->pattern.c_str(), e.what());
      } catch (...) {
        clog::LogEngine::Instance().Writef(clog::LogLevel::Error, "yc.bus", nullptr, 0,
                                           "subscriber '%s' threw unknown exception", s->pattern.c_str());
      }
      t_current_sub = prev;
      ++n;
    }
    return n;
  }
};

TopicBus::TopicBus(std::shared_ptr<Impl> impl) : impl_(std::move(impl)) {}

Status TopicBus::Create(Executor* delivery, std::unique_ptr<TopicBus>* out) {
  if (!out) return MakeError(Errc::kInvalidArg, "out is NULL");
  out->reset();
  auto im = std::make_shared<Impl>();
  im->delivery = delivery;
  if (!delivery && COMMON_HAS_THREADS) {
    Executor::Options opt;
    opt.kind = Executor::Kind::kSerial;
    opt.name = "yc-bus";
    Status st = Executor::Create(opt, &im->own_delivery);
    if (!st.ok()) return st;
    im->delivery = im->own_delivery.get();
  }
  out->reset(new TopicBus(std::move(im)));
  return Status::Ok();
}

TopicBus::~TopicBus() {
  const std::shared_ptr<Impl> im = std::move(impl_);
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
    CleanupSub(s);
  }
  // 自有投递执行器：丢弃未投递事件并等待在途回调结束（在投递线程内析构时不等待）
  if (im->own_delivery) {
    std::unique_ptr<Executor> ex = std::move(im->own_delivery);
    im->delivery = nullptr;
    ex->Shutdown(false);
  }
}

Status TopicBus::Subscribe(std::string_view pattern, Handler fn, std::function<void()> cleanup, uint64_t* out_sub_id) {
  if (pattern.empty() || !fn) return MakeError(Errc::kInvalidArg, "invalid argument");
  auto s = std::make_shared<Sub>();
  s->pattern = std::string(pattern);
  s->segs = Split(s->pattern);
  for (const auto& seg : s->segs) {
    if (seg.empty()) return MakeError(Errc::kInvalidArg, "empty segment in '%s'", s->pattern.c_str());
    if (seg.size() > 1 && (seg.find('*') != std::string::npos || seg.find('#') != std::string::npos))
      return MakeError(Errc::kInvalidArg, "wildcard must be a whole segment in '%s'", s->pattern.c_str());
  }
  Impl& im = *impl_;
  std::lock_guard<std::mutex> g(im.mu);
  s->fn = std::move(fn);
  s->cleanup = std::move(cleanup);
  s->id = im.next_id++;
  im.subs.push_back(s);
  if (out_sub_id) *out_sub_id = s->id;
  return Status::Ok();
}

Status TopicBus::Unsubscribe(uint64_t sub_id) {
  Impl& im = *impl_;
  std::shared_ptr<Sub> target;
  {
    std::lock_guard<std::mutex> g(im.mu);
    auto it = std::find_if(im.subs.begin(), im.subs.end(),
                           [sub_id](const std::shared_ptr<Sub>& p) { return p->id == sub_id; });
    if (it == im.subs.end())
      return MakeError(Errc::kNotFound, "subscription %llu not found", static_cast<unsigned long long>(sub_id));
    target = *it;
    im.subs.erase(it);
  }
  target->removed.store(true);
  if (t_current_sub != target.get()) {
    std::lock_guard<std::recursive_mutex> wait(target->call_mu);
  }
  CleanupSub(target);
  return Status::Ok();
}

Status TopicBus::Publish(std::string_view topic, const void* data, size_t size, int* out_count) {
  if (out_count) *out_count = 0;
  if (!ValidTopic(topic) || (!data && size)) return MakeError(Errc::kInvalidArg, "invalid argument");
  // 订阅者回调里可能析构本总线：持有一份引用，保证 Impl 活到本函数结束
  const std::shared_ptr<Impl> im = impl_;
  const int n = im->Deliver(std::string(topic), data, size, ++im->seq);
  if (out_count) *out_count = n;
  return Status::Ok();
}

Status TopicBus::Post(std::string_view topic, const void* data, size_t size) {
  if (!ValidTopic(topic) || (!data && size)) return MakeError(Errc::kInvalidArg, "invalid argument");
  const std::shared_ptr<Impl>& im = impl_;
  if (!im->delivery) return MakeError(Errc::kUnsupported, "no delivery executor (threads disabled)");
  auto payload = std::make_shared<std::string>();
  if (size) payload->assign(static_cast<const char*>(data), size);
  const uint64_t seqno = ++im->seq;
  std::shared_ptr<Impl> keep = im;
  std::string t(topic);
  return im->delivery->Post([keep, t, payload, seqno] {
    if (keep->destroyed.load()) return;
    keep->Deliver(t, payload->data(), payload->size(), seqno);
  });
}

int TopicBus::SubscriberCount(std::string_view topic) const {
  if (!ValidTopic(topic)) return -1;
  return static_cast<int>(impl_->Matching(std::string(topic)).size());
}

}  // namespace common

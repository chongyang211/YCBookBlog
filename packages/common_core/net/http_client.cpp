// net/http_client.cpp —— HTTP 请求编排实现
//
// 并发模型：
//   Impl::mutex     保护默认头、在途请求表、请求编号与关停标志；
//   Context::mutex  串行化同一个请求的 complete / 超时 / 重试三条路径，
//                   只在持锁期间做状态判定，调用回调与传输层时一律不持锁。
//   每个请求恰好结束一次（成功、失败、超时或取消），由 Context::state 保证。
#include <algorithm>
#include <atomic>
#include <cctype>
#include <map>
#include <mutex>
#include <utility>

#include "base/platform.h"
#include "net/http_client.h"

namespace common {
namespace net {

namespace {

std::string Lower(std::string s) {
  for (auto& c : s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
  return s;
}

// 形如 "https://..." 的绝对 URL
bool HasScheme(const std::string& url) {
  const size_t p = url.find("://");
  if (p == 0 || p == std::string::npos) return false;
  for (size_t i = 0; i < p; ++i) {
    const char c = url[i];
    if (!(std::isalnum(static_cast<unsigned char>(c)) || c == '+' || c == '-' || c == '.')) return false;
  }
  return true;
}

bool IsIdempotent(Method m) { return m != Method::kPost && m != Method::kPatch; }

// 第 attempt 次尝试失败后的重试间隔：指数退避到上限，再做“等分抖动”
int64_t RetryDelay(const Options& opt, int32_t attempt, uint64_t random) {
  int64_t base = opt.retry_base_ms > 0 ? opt.retry_base_ms : 1;
  const int64_t cap = opt.retry_max_ms > 0 ? opt.retry_max_ms : base;
  for (int32_t i = 1; i < attempt && base < cap; ++i) base = std::min<int64_t>(base * 2, cap);
  const int64_t half = base / 2;
  return half + static_cast<int64_t>(random % static_cast<uint64_t>(base - half));
}

}  // namespace

struct Context;

struct HttpClient::Impl {
  explicit Impl(const Options& o) : opt(o) {
    alive = std::make_shared<int>(0);
    rng = static_cast<uint64_t>(platform::steady_ms()) ^ 0x9E3779B97F4A7C15ull;
    if (rng == 0) rng = 1;
#if COMMON_HAS_THREADS
    Executor::Options eo;
    eo.kind = Executor::Kind::kSerial;
    eo.name = "yc.http";
    Executor::Create(eo, &timer);
#endif
  }

  Options opt;
  std::vector<Header> default_headers;
  std::mutex mutex;
  std::map<uint64_t, std::shared_ptr<Context>> inflight;
  uint64_t next_id = 1;
  bool shutting_down = false;
  std::shared_ptr<int> alive;  // 投递到执行器的任务用它判断客户端是否还在
  std::atomic<uint64_t> rng{1};  // 抖动用的伪随机数状态
  std::unique_ptr<Executor> timer;  // 内部定时器；无线程构建为空

  // 延时任务：优先内部定时器，其次宿主的回调执行器；两者都不可用返回 false
  bool ScheduleDelayed(int64_t delay_ms, Executor::Task task, Context* ctx);
  void CancelTimer(Context* ctx);
};

struct Context {
  std::mutex mutex;
  enum State { kPending, kFinished };
  State state = kPending;
  uint64_t id = 0;
  Request request;
  HttpClient::Done done;
  int32_t attempts = 0;
  int64_t start_ms = 0;
  uint64_t timer_task = 0;    // 当前排队中的定时任务（超时或重试等待）
  Executor* timer_owner = nullptr;
  std::weak_ptr<int> alive;
  HttpClient::Impl* impl = nullptr;

  bool client_alive() const { return !alive.expired(); }
};

bool HttpClient::Impl::ScheduleDelayed(int64_t delay_ms, Executor::Task task, Context* ctx) {
  Executor* candidates[2] = {timer.get(), opt.callback_executor};
  for (Executor* ex : candidates) {
    if (!ex) continue;
    uint64_t id = 0;
    std::lock_guard<std::mutex> lk(ctx->mutex);
    if (ex->PostDelayed(delay_ms, std::move(task), nullptr, &id).ok()) {
      ctx->timer_task = id;
      ctx->timer_owner = ex;
      return true;
    }
  }
  return false;
}

void HttpClient::Impl::CancelTimer(Context* ctx) {
  Executor* owner = ctx->timer_owner;
  const uint64_t id = ctx->timer_task;
  ctx->timer_task = 0;
  ctx->timer_owner = nullptr;
  if (id && owner) owner->Cancel(id);  // 已执行或已被丢弃时返回 kNotFound，忽略
}

namespace {

using Errc = common::Errc;

void Finish(const std::shared_ptr<Context>& ctx, Response resp, bool direct);

void Deliver(const std::shared_ptr<Context>& ctx, const Response& resp, bool direct) {
  if (!ctx->client_alive()) return;  // 客户端已销毁：不再回调
  Executor* ex = ctx->impl->opt.callback_executor;
  if (ex && !direct) {
    // 执行器已关停时投递失败，退化为直接回调，保证“恰好一次”
    if (ex->Post([ctx, resp]() {
          if (ctx->client_alive() && ctx->done) ctx->done(resp);
        }).ok()) {
      return;
    }
  }
  if (ctx->done) ctx->done(resp);
}

// 请求结束：从在途表移除、撤掉定时器、回调 done
void Finish(const std::shared_ptr<Context>& ctx, Response resp, bool direct) {
  {
    std::lock_guard<std::mutex> lk(ctx->impl->mutex);
    ctx->impl->inflight.erase(ctx->id);
  }
  ctx->impl->CancelTimer(ctx.get());
  resp.elapsed_ms = platform::steady_ms() - ctx->start_ms;
  Deliver(ctx, resp, direct);
}

void SendAttempt(const std::shared_ptr<Context>& ctx);

// 某次尝试返回：决定重试还是结束
void OnComplete(const std::shared_ptr<Context>& ctx, Response resp) {
  const Options& opt = ctx->impl->opt;
  bool finished = true;
  int64_t delay = 0;
  {
    std::lock_guard<std::mutex> lk(ctx->mutex);
    if (ctx->state != Context::kPending) return;  // 已超时或已取消
    resp.attempts = ctx->attempts;
    const bool transport_error = resp.error == Errc::kNetwork || resp.error == Errc::kTimeout;
    const bool server_error = opt.retry_on_5xx && resp.error == Errc::kOk && resp.status >= 500;
    const bool retryable = (transport_error || server_error) && IsIdempotent(ctx->request.method) &&
                           ctx->attempts < std::max(1, ctx->request.max_attempts > 0 ? ctx->request.max_attempts : opt.max_attempts);
    if (!retryable) {
      ctx->state = Context::kFinished;
    } else {
      finished = false;
      // 第 attempts 次尝试失败，下一次是第 attempts + 1 次
      delay = RetryDelay(opt, ctx->attempts, ctx->impl->rng.fetch_add(0x9E3779B97F4A7C15ull) ^ 0xD1B54A32D192ED03ull);
    }
  }
  if (finished) {
    Finish(ctx, std::move(resp), false);
    return;
  }
  ctx->impl->CancelTimer(ctx.get());  // 撤掉本次尝试的超时
  if (!ctx->impl->ScheduleDelayed(delay, [ctx]() { SendAttempt(ctx); }, ctx.get())) {
    SendAttempt(ctx);  // 没有可用定时器：立即重试
  }
}

void OnTimeout(const std::shared_ptr<Context>& ctx) {
  int32_t attempts = 0;
  {
    std::lock_guard<std::mutex> lk(ctx->mutex);
    if (ctx->state != Context::kPending) return;
    ctx->state = Context::kFinished;
    attempts = ctx->attempts;
  }
  ctx->impl->opt.transport->Cancel(ctx->id);
  Response resp;
  resp.error = Errc::kTimeout;
  resp.error_message = "request timed out";
  resp.attempts = attempts;
  Finish(ctx, std::move(resp), false);
}

// 发起一次尝试：先挂超时定时器再调用传输层，避免 complete 先于登记而漏撤
void SendAttempt(const std::shared_ptr<Context>& ctx) {
  const Options& opt = ctx->impl->opt;
  {
    std::lock_guard<std::mutex> lk(ctx->mutex);
    if (ctx->state != Context::kPending) return;
    ++ctx->attempts;
  }
  if (opt.timeout_ms > 0) {
    ctx->impl->ScheduleDelayed(opt.timeout_ms, [ctx]() { OnTimeout(ctx); }, ctx.get());
  }
  {
    std::lock_guard<std::mutex> lk(ctx->mutex);
    if (ctx->state != Context::kPending) return;  // 定时器在发起前就触发（间隔极短）
  }
  opt.transport->Send(ctx->request, [ctx](const Response& r) { OnComplete(ctx, r); });
}

// 取消并直接回调（不经回调执行器），保证返回前 done 已经调用
void CancelContext(const std::shared_ptr<Context>& ctx) {
  int32_t attempts = 0;
  {
    std::lock_guard<std::mutex> lk(ctx->mutex);
    if (ctx->state != Context::kPending) return;
    ctx->state = Context::kFinished;
    attempts = ctx->attempts;
  }
  ctx->impl->opt.transport->Cancel(ctx->id);
  Response resp;
  resp.error = Errc::kCancelled;
  resp.error_message = "request cancelled";
  resp.attempts = attempts;
  Finish(ctx, std::move(resp), true);
}

}  // namespace

Status HttpClient::Create(const Options& options, std::unique_ptr<HttpClient>* out) {
  if (!out) return Status(Errc::kInvalidArg, "http: out is NULL");
  if (!options.transport) return Status(Errc::kInvalidArg, "http: transport is NULL");
  out->reset(new HttpClient(std::make_unique<Impl>(options)));
  return Status::Ok();
}

HttpClient::HttpClient(std::unique_ptr<Impl> impl) : impl_(std::move(impl)) {}
HttpClient::~HttpClient() { Shutdown(); }

Status HttpClient::SetHeader(const std::string& name, const std::string& value) {
  if (name.empty()) return Status(Errc::kInvalidArg, "http: header name is empty");
  std::lock_guard<std::mutex> lk(impl_->mutex);
  const std::string key = Lower(name);
  auto it = std::find_if(impl_->default_headers.begin(), impl_->default_headers.end(),
                         [&](const Header& h) { return Lower(h.name) == key; });
  if (value.empty()) {
    if (it != impl_->default_headers.end()) impl_->default_headers.erase(it);
  } else if (it != impl_->default_headers.end()) {
    it->value = value;
  } else {
    impl_->default_headers.push_back({name, value});
  }
  return Status::Ok();
}

void HttpClient::SetBearer(const std::string& token) {
  std::lock_guard<std::mutex> lk(impl_->mutex);
  auto it = std::find_if(impl_->default_headers.begin(), impl_->default_headers.end(),
                         [](const Header& h) { return Lower(h.name) == "authorization"; });
  if (token.empty()) {
    if (it != impl_->default_headers.end()) impl_->default_headers.erase(it);
  } else if (it != impl_->default_headers.end()) {
    it->value = "Bearer " + token;
  } else {
    impl_->default_headers.push_back({"Authorization", "Bearer " + token});
  }
}

Status HttpClient::Send(Request request, Done done, uint64_t* out_request_id) {
  if (out_request_id) *out_request_id = 0;
  auto ctx = std::make_shared<Context>();
  {
    std::lock_guard<std::mutex> lk(impl_->mutex);
    if (impl_->shutting_down) return Status(Errc::kState, "http: client is shut down");
    if (!HasScheme(request.url)) {
      if (impl_->opt.base_url.empty()) return Status(Errc::kInvalidArg, "http: relative url without base_url");
      std::string base = impl_->opt.base_url;
      while (!base.empty() && base.back() == '/') base.pop_back();
      request.url = (request.url.empty() || request.url.front() == '/') ? base + request.url : base + "/" + request.url;
    }
    if (request.timeout_ms <= 0) request.timeout_ms = impl_->opt.timeout_ms;
    if (request.connect_timeout_ms <= 0) request.connect_timeout_ms = impl_->opt.connect_timeout_ms;
    // 合并请求头：默认头在前，请求头覆盖同名默认头
    std::vector<Header> headers = impl_->default_headers;
    for (const Header& h : request.headers) {
      const std::string key = Lower(h.name);
      auto it = std::find_if(headers.begin(), headers.end(), [&](const Header& d) { return Lower(d.name) == key; });
      if (it == headers.end()) headers.push_back(h);
      else it->value = h.value;
    }
    request.headers = std::move(headers);
    request.id = impl_->next_id++;
    ctx->id = request.id;
    ctx->request = std::move(request);
    ctx->done = std::move(done);
    ctx->start_ms = platform::steady_ms();
    ctx->alive = impl_->alive;
    ctx->impl = impl_.get();
    impl_->inflight[ctx->id] = ctx;
  }
  if (out_request_id) *out_request_id = ctx->id;
  SendAttempt(ctx);
  return Status::Ok();
}

Status HttpClient::Cancel(uint64_t request_id) {
  std::shared_ptr<Context> ctx;
  {
    std::lock_guard<std::mutex> lk(impl_->mutex);
    auto it = impl_->inflight.find(request_id);
    if (it == impl_->inflight.end()) return Status(Errc::kNotFound, "http: request not found");
    ctx = it->second;
  }
  CancelContext(ctx);
  return Status::Ok();
}

void HttpClient::Shutdown() {
  std::map<uint64_t, std::shared_ptr<Context>> pending;
  {
    std::lock_guard<std::mutex> lk(impl_->mutex);
    if (impl_->shutting_down) return;
    impl_->shutting_down = true;
    pending.swap(impl_->inflight);
  }
  for (auto& kv : pending) CancelContext(kv.second);
  if (impl_->timer) impl_->timer->Shutdown(false);
}

}  // namespace net
}  // namespace common

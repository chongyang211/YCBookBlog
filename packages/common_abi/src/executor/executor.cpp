// executor.cpp —— 串行 / 线程池 / 宿主驱动 三种执行器（C ABI 薄转换）
//
// 实现在 packages/common_core/executor（common::Executor）。句柄 yc_executor 持有
// unique_ptr<Executor>；core 内部用 shared_ptr<Impl> 管理工作线程，因此在本执行器
// 自己的任务里调用 destroy 也是安全的（线程 detach，当前任务结束后自行退出）。
// YC_EXECUTOR_* 与 common::Executor::Kind 数值一一对应。
#include <yc/yc_executor.h>

#include <memory>

#include "../internal/yc_internal.h"
#include "executor/executor.h"

using common::Executor;

struct yc_executor {
  std::unique_ptr<Executor> ex;
};

namespace yc {
common::Executor* unwrap_executor(yc_executor* ex) { return ex ? ex->ex.get() : nullptr; }
}  // namespace yc

namespace {

using namespace yc;

Executor::Task wrap(yc_task_fn fn, void* user) {
  if (!fn) return nullptr;
  return [fn, user] { fn(user); };
}

int32_t post_impl(yc_executor* ex, int64_t delay_ms, yc_task_fn fn, void* user, yc_task_fn cleanup,
                  uint64_t* out_id, const char* where) {
  Executor* e = unwrap_executor(ex);
  if (!e || !fn) return set_error(YC_E_INVALID_ARG, "%s: invalid argument", where);
  return from_status(e->PostDelayed(delay_ms, wrap(fn, user), wrap(cleanup, user), out_id), where);
}

}  // namespace

extern "C" {

YC_API void YC_CALL yc_executor_config_init(yc_executor_config* cfg) {
  if (!cfg) return;
  std::memset(cfg, 0, sizeof(*cfg));
  cfg->struct_size = sizeof(*cfg);
  cfg->kind = YC_EXECUTOR_SERIAL;
  cfg->threads = 0;
  cfg->name = nullptr;
  cfg->max_queue = 0;
}

YC_API int32_t YC_CALL yc_executor_create(const yc_executor_config* in, yc_executor** out) {
  return guarded("yc_executor_create", [&]() -> int32_t {
    if (!out) return set_error(YC_E_INVALID_ARG, "yc_executor_create: out is NULL");
    *out = nullptr;
    yc_executor_config cfg;
    yc_executor_config_init(&cfg);
    const int32_t rc = read_config(in, &cfg, sizeof(yc_executor_config), "yc_executor_create");
    if (rc != YC_OK) return rc;
    Executor::Options opt;
    opt.kind = static_cast<Executor::Kind>(cfg.kind);
    opt.threads = cfg.threads;
    opt.name = cfg.name && *cfg.name ? cfg.name : "yc";
    opt.max_queue = cfg.max_queue;
    auto h = std::make_unique<yc_executor>();
    const int32_t st = from_status(Executor::Create(opt, &h->ex), "yc_executor_create");
    if (st != YC_OK) return st;
    *out = h.release();
    return YC_OK;
  });
}

YC_API int32_t YC_CALL yc_executor_post(yc_executor* ex, yc_task_fn fn, void* user, yc_task_fn cleanup) {
  return guarded("yc_executor_post", [&] { return post_impl(ex, 0, fn, user, cleanup, nullptr, "yc_executor_post"); });
}

YC_API int32_t YC_CALL yc_executor_post_delayed(yc_executor* ex, int64_t delay_ms, yc_task_fn fn, void* user,
                                                yc_task_fn cleanup, uint64_t* out_task_id) {
  return guarded("yc_executor_post_delayed", [&] {
    return post_impl(ex, delay_ms, fn, user, cleanup, out_task_id, "yc_executor_post_delayed");
  });
}

YC_API int32_t YC_CALL yc_executor_cancel(yc_executor* ex, uint64_t task_id) {
  return guarded("yc_executor_cancel", [&]() -> int32_t {
    Executor* e = unwrap_executor(ex);
    if (!e) return set_error(YC_E_INVALID_ARG, "yc_executor_cancel: executor is NULL");
    return from_status(e->Cancel(task_id), "yc_executor_cancel");
  });
}

YC_API int32_t YC_CALL yc_executor_is_current(yc_executor* ex) {
  Executor* e = unwrap_executor(ex);
  if (!e) return set_error(YC_E_INVALID_ARG, "yc_executor_is_current: executor is NULL");
  return e->IsCurrent() ? 1 : 0;
}

YC_API int32_t YC_CALL yc_executor_run_pending(yc_executor* ex, int32_t budget_ms) {
  return guarded("yc_executor_run_pending", [&]() -> int32_t {
    Executor* e = unwrap_executor(ex);
    if (!e) return set_error(YC_E_INVALID_ARG, "yc_executor_run_pending: executor is NULL");
    int count = 0;
    const int32_t rc = from_status(e->RunPending(budget_ms, &count), "yc_executor_run_pending");
    return rc != YC_OK ? rc : static_cast<int32_t>(count);
  });
}

YC_API int64_t YC_CALL yc_executor_next_due_ms(yc_executor* ex) {
  Executor* e = unwrap_executor(ex);
  if (!e) return set_error(YC_E_INVALID_ARG, "yc_executor_next_due_ms: executor is NULL");
  return e->NextDueMs();
}

YC_API int64_t YC_CALL yc_executor_pending_count(yc_executor* ex) {
  Executor* e = unwrap_executor(ex);
  if (!e) return set_error(YC_E_INVALID_ARG, "yc_executor_pending_count: executor is NULL");
  return e->PendingCount();
}

YC_API void YC_CALL yc_executor_destroy(yc_executor* ex, int32_t drain) {
  if (!ex) return;
  guarded_void("yc_executor_destroy", [&] {
    std::unique_ptr<yc_executor> h(ex);
    if (h->ex) h->ex->Shutdown(drain != 0);  // 析构时的再次 Shutdown 为空操作
  });
}

}  // extern "C"

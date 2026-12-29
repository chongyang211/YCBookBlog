// scheduler.cpp —— 周期 / 一次性定时任务（C ABI 薄转换）
//
// 实现在 packages/common_core/scheduler/job_scheduler（common::JobScheduler）：
// 计时线程排期、跳过重入、统计、cleanup 时机都在那里。本文件负责 yc_job_spec
// 版本协商 → JobSpec、C 回调包装、yc_executor 句柄解包、Status → 错误码。
// 无线程构建：create 透传 core 的 kUnsupported，其余函数直接返回 YC_E_UNSUPPORTED。
#include <yc/yc_scheduler.h>

#include <cstddef>
#include <memory>

#include "../internal/yc_internal.h"
#include "scheduler/job_scheduler.h"

using common::JobScheduler;

struct yc_scheduler {
  std::unique_ptr<JobScheduler> s;
};

namespace {

using namespace yc;

[[maybe_unused]] JobScheduler* get(yc_scheduler* s) { return s ? s->s.get() : nullptr; }

}  // namespace

extern "C" {

YC_API void YC_CALL yc_job_spec_init(yc_job_spec* spec) {
  if (!spec) return;
  std::memset(spec, 0, sizeof(*spec));
  spec->struct_size = sizeof(*spec);
  spec->delay_ms = -1;
  spec->priority = 2;
  spec->skip_if_running = 1;
}

YC_API int32_t YC_CALL yc_scheduler_create(yc_scheduler** out) {
  return guarded("yc_scheduler_create", [&]() -> int32_t {
    if (!out) return set_error(YC_E_INVALID_ARG, "yc_scheduler_create: out is NULL");
    *out = nullptr;
    auto h = std::make_unique<yc_scheduler>();
    const int32_t rc = from_status(JobScheduler::Create(&h->s), "yc_scheduler_create");
    if (rc != YC_OK) return rc;
    *out = h.release();
    return YC_OK;
  });
}

#if YC_HAS_THREADS

YC_API int32_t YC_CALL yc_scheduler_add(yc_scheduler* s, const yc_job_spec* in, uint64_t* out_job_id) {
  return guarded("yc_scheduler_add", [&]() -> int32_t {
    JobScheduler* js = get(s);
    if (!js || !in) return set_error(YC_E_INVALID_ARG, "yc_scheduler_add: invalid argument");
    yc_job_spec spec;
    yc_job_spec_init(&spec);
    const int32_t rc = read_config(in, &spec, sizeof(yc_job_spec), "yc_scheduler_add");
    if (rc != YC_OK) return rc;
    if (!spec.fn) return set_error(YC_E_INVALID_ARG, "yc_scheduler_add: fn is NULL");
    JobScheduler::JobSpec js_spec;
    js_spec.name = spec.name ? spec.name : "";
    js_spec.interval_ms = spec.interval_ms;
    js_spec.delay_ms = spec.delay_ms;
    js_spec.priority = spec.priority;
    js_spec.skip_if_running = spec.skip_if_running != 0;
    const yc_task_fn fn = spec.fn;
    const yc_task_fn cleanup = spec.cleanup;
    void* const user = spec.user;
    js_spec.fn = [fn, user] { fn(user); };
    if (cleanup) js_spec.cleanup = [cleanup, user] { cleanup(user); };
    js_spec.executor = unwrap_executor(spec.executor);
    return from_status(js->Add(std::move(js_spec), out_job_id), "yc_scheduler_add");
  });
}

YC_API int32_t YC_CALL yc_scheduler_remove(yc_scheduler* s, uint64_t job_id) {
  return guarded("yc_scheduler_remove", [&]() -> int32_t {
    JobScheduler* js = get(s);
    if (!js) return set_error(YC_E_INVALID_ARG, "yc_scheduler_remove: scheduler is NULL");
    return from_status(js->Remove(job_id), "yc_scheduler_remove");
  });
}

YC_API int32_t YC_CALL yc_scheduler_set_enabled(yc_scheduler* s, uint64_t job_id, int32_t enabled) {
  return guarded("yc_scheduler_set_enabled", [&]() -> int32_t {
    JobScheduler* js = get(s);
    if (!js) return set_error(YC_E_INVALID_ARG, "yc_scheduler_set_enabled: scheduler is NULL");
    return from_status(js->SetEnabled(job_id, enabled != 0), "yc_scheduler_set_enabled");
  });
}

YC_API int32_t YC_CALL yc_scheduler_set_interval(yc_scheduler* s, uint64_t job_id, int64_t interval_ms) {
  return guarded("yc_scheduler_set_interval", [&]() -> int32_t {
    JobScheduler* js = get(s);
    if (!js || interval_ms <= 0) return set_error(YC_E_INVALID_ARG, "yc_scheduler_set_interval: invalid argument");
    return from_status(js->SetInterval(job_id, interval_ms), "yc_scheduler_set_interval");
  });
}

YC_API int32_t YC_CALL yc_scheduler_trigger(yc_scheduler* s, uint64_t job_id) {
  return guarded("yc_scheduler_trigger", [&]() -> int32_t {
    JobScheduler* js = get(s);
    if (!js) return set_error(YC_E_INVALID_ARG, "yc_scheduler_trigger: scheduler is NULL");
    return from_status(js->Trigger(job_id), "yc_scheduler_trigger");
  });
}

YC_API int32_t YC_CALL yc_scheduler_get_stats(yc_scheduler* s, uint64_t job_id, yc_job_stats* out) {
  return guarded("yc_scheduler_get_stats", [&]() -> int32_t {
    JobScheduler* js = get(s);
    if (!js) return set_error(YC_E_INVALID_ARG, "yc_scheduler_get_stats: scheduler is NULL");
    JobScheduler::JobStats js_st;
    const int32_t rc = from_status(js->GetStats(job_id, &js_st), "yc_scheduler_get_stats");
    if (rc != YC_OK) return rc;
    yc_job_stats st{};
    st.runs = js_st.runs;
    st.skipped = js_st.skipped;
    st.failures = js_st.failures;
    st.last_ms = js_st.last_ms;
    st.max_ms = js_st.max_ms;
    st.total_ms = js_st.total_ms;
    st.next_due_in_ms = js_st.next_due_in_ms;
    st.enabled = js_st.enabled ? 1 : 0;
    st.running = js_st.running;
    return write_out(st, out, offsetof(yc_job_stats, enabled), "yc_scheduler_get_stats");
  });
}

YC_API int64_t YC_CALL yc_scheduler_job_count(yc_scheduler* s) {
  JobScheduler* js = get(s);
  if (!js) return set_error(YC_E_INVALID_ARG, "yc_scheduler_job_count: scheduler is NULL");
  return js->JobCount();
}

YC_API void YC_CALL yc_scheduler_destroy(yc_scheduler* s) {
  if (!s) return;
  guarded_void("yc_scheduler_destroy", [&] { delete s; });
}

#else  // !YC_HAS_THREADS：create 已返回 UNSUPPORTED，不可能拿到句柄

YC_API int32_t YC_CALL yc_scheduler_add(yc_scheduler*, const yc_job_spec*, uint64_t*) { return YC_E_UNSUPPORTED; }
YC_API int32_t YC_CALL yc_scheduler_remove(yc_scheduler*, uint64_t) { return YC_E_UNSUPPORTED; }
YC_API int32_t YC_CALL yc_scheduler_set_enabled(yc_scheduler*, uint64_t, int32_t) { return YC_E_UNSUPPORTED; }
YC_API int32_t YC_CALL yc_scheduler_set_interval(yc_scheduler*, uint64_t, int64_t) { return YC_E_UNSUPPORTED; }
YC_API int32_t YC_CALL yc_scheduler_trigger(yc_scheduler*, uint64_t) { return YC_E_UNSUPPORTED; }
YC_API int32_t YC_CALL yc_scheduler_get_stats(yc_scheduler*, uint64_t, yc_job_stats*) { return YC_E_UNSUPPORTED; }
YC_API int64_t YC_CALL yc_scheduler_job_count(yc_scheduler*) { return YC_E_UNSUPPORTED; }
YC_API void YC_CALL yc_scheduler_destroy(yc_scheduler* s) { delete s; }

#endif

}  // extern "C"

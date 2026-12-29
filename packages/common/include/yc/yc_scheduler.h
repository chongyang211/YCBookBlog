/*
 * yc_scheduler.h —— 周期 / 一次性定时任务
 *
 * 调度器有一个计时线程，到期后把任务投递到指定执行器（未指定时使用调度器
 * 内部的线程池）。需要线程支持；无线程构建下 create 返回 YC_E_UNSUPPORTED。
 *
 * 节拍：按固定频率排期（下次时间 = 上次计划时间 + interval）；
 * 如果已经落后超过一个周期，则从当前时间重新排期，不会补跑积压的次数。
 *
 * 资源：任务被移除或调度器销毁后，在该任务不再执行时调用一次 cleanup(user)，
 * 调用线程不确定。add 失败时库不接管 user。
 */
#ifndef YC_SCHEDULER_H
#define YC_SCHEDULER_H

#include "yc_executor.h"
#include "yc_types.h"

YC_EXTERN_C_BEGIN

typedef struct yc_scheduler yc_scheduler;

typedef struct yc_job_spec {
  uint32_t struct_size;
  const char* name;          /* 任务名，用于日志，可为 NULL */
  int64_t interval_ms;       /* 周期；0 表示一次性任务（执行一次后自动移除） */
  int64_t delay_ms;          /* 首次执行延迟；<0 表示等于 interval_ms（默认 -1） */
  int32_t priority;          /* 同一时刻到期时数值小者先投递，默认 2 */
  int32_t skip_if_running;   /* 上一次尚未结束时跳过本次，默认 1 */
  yc_task_fn fn;             /* 必填 */
  void* user;
  yc_task_fn cleanup;        /* 可为 NULL */
  yc_executor* executor;     /* 执行任务的执行器，NULL 使用内部线程池；需活过调度器 */
} yc_job_spec;

typedef struct yc_job_stats {
  uint32_t struct_size;
  uint64_t runs;          /* 已完成次数 */
  uint64_t skipped;       /* 因上一次未结束而跳过的次数 */
  uint64_t failures;      /* 抛异常或投递失败的次数 */
  int64_t last_ms;        /* 最近一次耗时 */
  int64_t max_ms;         /* 最长耗时 */
  int64_t total_ms;       /* 累计耗时 */
  int64_t next_due_in_ms; /* 距下次执行的毫秒数，已暂停为 -1 */
  int32_t enabled;
  int32_t running;        /* 当前正在执行的次数 */
} yc_job_stats;

YC_API void YC_CALL yc_job_spec_init(yc_job_spec* spec);

YC_API int32_t YC_CALL yc_scheduler_create(yc_scheduler** out);

YC_API int32_t YC_CALL yc_scheduler_add(yc_scheduler* s, const yc_job_spec* spec, uint64_t* out_job_id);

/* 移除任务。返回后该任务不会再开始新的执行；正在进行的那一次会自然结束。 */
YC_API int32_t YC_CALL yc_scheduler_remove(yc_scheduler* s, uint64_t job_id);

/* 暂停 / 恢复。恢复后从当前时间起算一个周期再执行。 */
YC_API int32_t YC_CALL yc_scheduler_set_enabled(yc_scheduler* s, uint64_t job_id, int32_t enabled);

/* 修改周期（>0），从当前时间起算。 */
YC_API int32_t YC_CALL yc_scheduler_set_interval(yc_scheduler* s, uint64_t job_id, int64_t interval_ms);

/* 立即执行一次（遵守 skip_if_running），不影响原有排期 */
YC_API int32_t YC_CALL yc_scheduler_trigger(yc_scheduler* s, uint64_t job_id);

YC_API int32_t YC_CALL yc_scheduler_get_stats(yc_scheduler* s, uint64_t job_id, yc_job_stats* out);

/* 当前任务数 */
YC_API int64_t YC_CALL yc_scheduler_job_count(yc_scheduler* s);

/* 销毁：停止计时线程，移除全部任务。内部线程池上正在执行的任务会等其结束；
 * 外部执行器上正在执行的那一次可能在返回后才结束（不再访问调度器）。 */
YC_API void YC_CALL yc_scheduler_destroy(yc_scheduler* s);

YC_EXTERN_C_END

#endif /* YC_SCHEDULER_H */

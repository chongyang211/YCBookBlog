/*
 * yc_executor.h —— 任务执行器
 *
 * 三种执行器：
 *   SERIAL：一个后台线程，任务严格按投递顺序执行（适合“免锁的单线程模型”）；
 *   POOL  ：多个后台线程并发执行；
 *   MANUAL：没有线程，由宿主在自己的主循环里调用 yc_executor_run_pending 驱动
 *           （适合 UI 主线程、无线程的 wasm 环境）。
 * 无线程构建（yc_has_feature("threads") == 0）只支持 MANUAL。
 *
 * 任务所有权：
 *   post 成功后，库保证对每个任务恰好执行以下二者之一：调用 fn(user)，
 *   或（任务被取消/执行器销毁而未执行时）调用 cleanup(user)。cleanup 可为 NULL。
 *   post 失败时库不接管 user，也不会调用 cleanup。
 *
 * 任务中抛出的 C++ 异常会被捕获并记录 ERROR 日志，不影响执行器。
 */
#ifndef YC_EXECUTOR_H
#define YC_EXECUTOR_H

#include "yc_types.h"

YC_EXTERN_C_BEGIN

enum { YC_EXECUTOR_SERIAL = 0, YC_EXECUTOR_POOL = 1, YC_EXECUTOR_MANUAL = 2 };

typedef struct yc_executor yc_executor;

typedef struct yc_executor_config {
  uint32_t struct_size;
  int32_t kind;      /* 默认 YC_EXECUTOR_SERIAL */
  int32_t threads;   /* POOL 线程数，<=0 取 CPU 核数，上限 64；其他类型忽略 */
  const char* name;  /* 线程名前缀（调试器中可见），默认 "yc" */
  int32_t max_queue; /* 排队任务上限，0 不限；满时 post 返回 YC_E_BUSY */
} yc_executor_config;

YC_API void YC_CALL yc_executor_config_init(yc_executor_config* cfg);
YC_API int32_t YC_CALL yc_executor_create(const yc_executor_config* cfg, yc_executor** out);

/* 投递任务，尽快执行 */
YC_API int32_t YC_CALL yc_executor_post(yc_executor* ex, yc_task_fn fn, void* user, yc_task_fn cleanup);

/* 延时投递。delay_ms <= 0 等同立即。out_task_id 可为 NULL，用于取消。 */
YC_API int32_t YC_CALL yc_executor_post_delayed(yc_executor* ex, int64_t delay_ms, yc_task_fn fn,
                                                void* user, yc_task_fn cleanup,
                                                uint64_t* out_task_id);

/* 取消尚未开始的延时任务（会调用其 cleanup）。
 * 已开始执行返回 YC_E_STATE；已完成或不存在返回 YC_E_NOT_FOUND。 */
YC_API int32_t YC_CALL yc_executor_cancel(yc_executor* ex, uint64_t task_id);

/* 当前线程是否正在执行该执行器的任务：返回 1/0，参数非法返回负数 */
YC_API int32_t YC_CALL yc_executor_is_current(yc_executor* ex);

/* 仅 MANUAL：执行已到期的任务，直到队列中没有到期任务或耗时达到 budget_ms
 * （budget_ms <= 0 表示不限时）。返回本次执行的任务数（>=0），出错返回负数。 */
YC_API int32_t YC_CALL yc_executor_run_pending(yc_executor* ex, int32_t budget_ms);

/* 距离下一个任务到期还有多少毫秒：0 表示已有到期任务，-1 表示队列为空。
 * MANUAL 宿主可据此设置自己的定时器。 */
YC_API int64_t YC_CALL yc_executor_next_due_ms(yc_executor* ex);

/* 当前排队（未开始）的任务数 */
YC_API int64_t YC_CALL yc_executor_pending_count(yc_executor* ex);

/* 销毁执行器。
 * drain=1：先执行完已到期的任务；未到期的延时任务直接丢弃（调用 cleanup）。
 * drain=0：丢弃全部排队任务（调用 cleanup），正在执行的任务会等其结束。
 * 在该执行器自己的任务里调用也是安全的：函数立即返回，当前任务结束后完成析构。
 * 返回后 ex 不可再使用。 */
YC_API void YC_CALL yc_executor_destroy(yc_executor* ex, int32_t drain);

YC_EXTERN_C_END

#endif /* YC_EXECUTOR_H */

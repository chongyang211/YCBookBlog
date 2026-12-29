/*
 * yc_bus.h —— 事件总线（发布 / 订阅）
 *
 * 主题：以 '.' 分段的 UTF-8 字符串，如 "player.state"。
 * 订阅模式：
 *   "player.state"  精确匹配
 *   "player.*"      '*' 匹配恰好一段
 *   "player.#"      '#' 匹配零段或多段（"player"、"player.a"、"player.a.b"）
 *   "#"             匹配全部
 * 发布时的主题不能含 '*' 或 '#'。
 *
 * 载荷是不透明字节，约定使用 UTF-8 JSON 文本，库不解析。
 *
 * 投递：
 *   publish：同步，在调用线程依次调用匹配的订阅者，返回时已全部调用完；
 *            多个线程同时 publish 时，同一订阅者可能被并发调用。
 *   post   ：异步，库拷贝载荷，在投递执行器上调用订阅者。
 *            使用串行执行器（默认）时同一总线的事件按 post 顺序投递。
 * 订阅者抛出的 C++ 异常会被捕获并记录日志，不影响其他订阅者。
 */
#ifndef YC_BUS_H
#define YC_BUS_H

#include "yc_executor.h"
#include "yc_types.h"

YC_EXTERN_C_BEGIN

typedef struct yc_bus yc_bus;

typedef struct yc_event {
  uint32_t struct_size;
  const char* topic;
  const void* data; /* 可能为 NULL（size 为 0） */
  size_t size;
  uint64_t seq;     /* 总线内单调递增的序号 */
} yc_event;

typedef void(YC_CALL* yc_event_fn)(const yc_event* ev, void* user);

/* delivery：异步事件的投递执行器，需活过总线；NULL 时总线内部创建一个串行线程
 * （无线程构建下传 NULL 则 post 返回 YC_E_UNSUPPORTED，publish 不受影响）。 */
YC_API int32_t YC_CALL yc_bus_create(yc_executor* delivery, yc_bus** out);

/* 订阅。取消订阅或总线销毁后，在回调不再执行时调用一次 cleanup(user)。
 * 失败时库不接管 user。 */
YC_API int32_t YC_CALL yc_bus_subscribe(yc_bus* bus, const char* pattern, yc_event_fn fn, void* user,
                                        yc_task_fn cleanup, uint64_t* out_sub_id);

/* 取消订阅。返回后该订阅者不会再被调用：若其回调正在其他线程执行，会等待其结束
 * （在该订阅者自己的回调里取消自己时不等待，当前回调结束后生效）。 */
YC_API int32_t YC_CALL yc_bus_unsubscribe(yc_bus* bus, uint64_t sub_id);

/* 同步发布，返回收到事件的订阅者数量（>=0），出错返回负数 */
YC_API int32_t YC_CALL yc_bus_publish(yc_bus* bus, const char* topic, const void* data, size_t size);

/* 异步发布 */
YC_API int32_t YC_CALL yc_bus_post(yc_bus* bus, const char* topic, const void* data, size_t size);

/* 匹配该主题的订阅者数量 */
YC_API int32_t YC_CALL yc_bus_subscriber_count(yc_bus* bus, const char* topic);

/* 销毁：取消全部订阅，丢弃尚未投递的异步事件。 */
YC_API void YC_CALL yc_bus_destroy(yc_bus* bus);

YC_EXTERN_C_END

#endif /* YC_BUS_H */

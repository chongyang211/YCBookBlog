// bus.cpp —— 事件总线（C ABI 薄转换）
//
// 实现在 packages/common_core/eventbus/topic_bus（common::TopicBus）：模式匹配、
// 同步/异步投递、退订等待在途回调、cleanup 时机都在那里。本文件负责 C 字符串
// 入参校验、C 回调包装（TopicBus::Event → yc_event）、yc_executor 句柄解包与
// Status → 错误码。
#include <yc/yc_bus.h>

#include <memory>
#include <string_view>

#include "../internal/yc_internal.h"
#include "eventbus/topic_bus.h"

using common::TopicBus;

struct yc_bus {
  std::unique_ptr<TopicBus> b;
};

namespace {

using namespace yc;

TopicBus* get(yc_bus* b) { return b ? b->b.get() : nullptr; }

// 发布主题：非空、不含通配符
bool valid_topic(const char* t) {
  if (!t || !*t) return false;
  for (const char* p = t; *p; ++p) {
    if (*p == '*' || *p == '#') return false;
  }
  return true;
}

}  // namespace

extern "C" {

YC_API int32_t YC_CALL yc_bus_create(yc_executor* delivery, yc_bus** out) {
  return guarded("yc_bus_create", [&]() -> int32_t {
    if (!out) return set_error(YC_E_INVALID_ARG, "yc_bus_create: out is NULL");
    *out = nullptr;
    auto h = std::make_unique<yc_bus>();
    const int32_t rc = from_status(TopicBus::Create(unwrap_executor(delivery), &h->b), "yc_bus_create");
    if (rc != YC_OK) return rc;
    *out = h.release();
    return YC_OK;
  });
}

YC_API int32_t YC_CALL yc_bus_subscribe(yc_bus* bus, const char* pattern, yc_event_fn fn, void* user,
                                        yc_task_fn cleanup, uint64_t* out_sub_id) {
  return guarded("yc_bus_subscribe", [&]() -> int32_t {
    TopicBus* b = get(bus);
    if (!b || !pattern || !*pattern || !fn) return set_error(YC_E_INVALID_ARG, "yc_bus_subscribe: invalid argument");
    TopicBus::Handler handler = [fn, user](const TopicBus::Event& e) {
      yc_event ev{};
      ev.struct_size = sizeof(ev);
      ev.topic = e.topic.c_str();
      ev.data = e.data;
      ev.size = e.size;
      ev.seq = e.seq;
      fn(&ev, user);
    };
    std::function<void()> on_cleanup;
    if (cleanup) on_cleanup = [cleanup, user] { cleanup(user); };
    return from_status(b->Subscribe(pattern, std::move(handler), std::move(on_cleanup), out_sub_id),
                       "yc_bus_subscribe");
  });
}

YC_API int32_t YC_CALL yc_bus_unsubscribe(yc_bus* bus, uint64_t sub_id) {
  return guarded("yc_bus_unsubscribe", [&]() -> int32_t {
    TopicBus* b = get(bus);
    if (!b) return set_error(YC_E_INVALID_ARG, "yc_bus_unsubscribe: bus is NULL");
    return from_status(b->Unsubscribe(sub_id), "yc_bus_unsubscribe");
  });
}

YC_API int32_t YC_CALL yc_bus_publish(yc_bus* bus, const char* topic, const void* data, size_t size) {
  return guarded("yc_bus_publish", [&]() -> int32_t {
    TopicBus* b = get(bus);
    if (!b || !valid_topic(topic) || (!data && size))
      return set_error(YC_E_INVALID_ARG, "yc_bus_publish: invalid argument");
    int n = 0;
    const int32_t rc = from_status(b->Publish(topic, data, size, &n), "yc_bus_publish");
    return rc != YC_OK ? rc : static_cast<int32_t>(n);
  });
}

YC_API int32_t YC_CALL yc_bus_post(yc_bus* bus, const char* topic, const void* data, size_t size) {
  return guarded("yc_bus_post", [&]() -> int32_t {
    TopicBus* b = get(bus);
    if (!b || !valid_topic(topic) || (!data && size)) return set_error(YC_E_INVALID_ARG, "yc_bus_post: invalid argument");
    return from_status(b->Post(topic, data, size), "yc_bus_post");
  });
}

YC_API int32_t YC_CALL yc_bus_subscriber_count(yc_bus* bus, const char* topic) {
  return guarded("yc_bus_subscriber_count", [&]() -> int32_t {
    TopicBus* b = get(bus);
    const int n = (b && valid_topic(topic)) ? b->SubscriberCount(topic) : -1;
    if (n < 0) return set_error(YC_E_INVALID_ARG, "yc_bus_subscriber_count: invalid argument");
    return static_cast<int32_t>(n);
  });
}

YC_API void YC_CALL yc_bus_destroy(yc_bus* bus) {
  if (!bus) return;
  guarded_void("yc_bus_destroy", [&] { delete bus; });
}

}  // extern "C"

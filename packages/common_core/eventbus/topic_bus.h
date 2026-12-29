// ============================================================================
// eventbus/topic_bus.h — common::TopicBus 主题事件总线（字节载荷）
//
// 功能：发布/订阅；主题以 '.' 分段，如 "player.state"。订阅模式：
//   "player.state"  精确匹配
//   "player.*"      '*' 匹配恰好一段
//   "player.#"      '#' 匹配零段或多段（"player"、"player.a"、"player.a.b"）
//   "#"             匹配全部
//   发布时的主题不能含 '*' 或 '#'。载荷是不透明字节（约定 UTF-8 JSON 文本），不解析
// 投递：
//   Publish：同步，在调用线程依次调用匹配的订阅者，返回时已全部调用完；
//            多个线程同时 Publish 时，同一订阅者可能被并发调用。
//   Post   ：异步，拷贝载荷，在投递执行器上调用订阅者；
//            使用串行执行器（默认）时同一总线的事件按 Post 顺序投递。
//   订阅者抛出的异常被捕获并记日志（tag "yc.bus"），不影响其他订阅者。
// 关系：与 eventbus/event_bus.h 的 event::EventBus（nlohmann::json 载荷、只支持
//   "前缀.*" 通配）相互独立；本类不依赖 json，可在裁掉 json 的构建中使用
// ============================================================================
#ifndef COMMON_EVENTBUS_TOPIC_BUS_H_
#define COMMON_EVENTBUS_TOPIC_BUS_H_

#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <string_view>

#include "base/status.h"

namespace common {

class Executor;

class TopicBus {
 public:
  // 交给订阅者的事件；只在回调期间有效
  struct Event {
    const std::string& topic;
    const void* data;  // size 为 0 时为 nullptr
    size_t size;
    uint64_t seq;      // 总线内单调递增的序号
  };

  using Handler = std::function<void(const Event&)>;

  // delivery：异步事件的投递执行器，需活过总线；nullptr 时总线内部创建一个串行线程
  // （无线程构建下传 nullptr 则 Post 返回 kUnsupported，Publish 不受影响）
  static Status Create(Executor* delivery, std::unique_ptr<TopicBus>* out);

  // 析构：取消全部订阅（逐个调用 cleanup），丢弃尚未投递的异步事件
  ~TopicBus();

  TopicBus(const TopicBus&) = delete;
  TopicBus& operator=(const TopicBus&) = delete;

  // 订阅。取消订阅或总线析构后，在回调不再执行时调用一次 cleanup。
  // 模式非法（空、空段、通配符不是整段）返回 kInvalidArg；失败时不会调用 cleanup
  Status Subscribe(std::string_view pattern, Handler fn, std::function<void()> cleanup = nullptr,
                   uint64_t* out_sub_id = nullptr);

  // 返回后该订阅者不会再被调用：若其回调正在其他线程执行，会等待其结束
  // （在该订阅者自己的回调里取消自己时不等待，当前回调结束后生效）。不存在返回 kNotFound
  Status Unsubscribe(uint64_t sub_id);

  // 同步发布；out_count（可为 nullptr）给出收到事件的订阅者数量
  Status Publish(std::string_view topic, const void* data, size_t size, int* out_count = nullptr);

  // 异步发布
  Status Post(std::string_view topic, const void* data, size_t size);

  // 匹配该主题的订阅者数量；主题非法返回 -1
  int SubscriberCount(std::string_view topic) const;

  struct Impl;

 private:
  explicit TopicBus(std::shared_ptr<Impl> impl);
  std::shared_ptr<Impl> impl_;
};

}  // namespace common

#endif  // COMMON_EVENTBUS_TOPIC_BUS_H_

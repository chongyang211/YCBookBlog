// ============================================================================
// eventbus/event_bus.h — common::eventbus 进程内事件总线对外接口
//
// 功能：发布/订阅（观察者模式）消息中心：按主题（字符串）订阅回调，
//       发布一条事件后所有匹配的订阅者被依次通知；支持通配订阅与同步/异步两种派发
// 使用场景：模块间解耦通信。比如"网络层"不想直接依赖"UI 层"，
//       就发一条事件，让关心它的 UI 自己订阅
// 关系：实现在 eventbus/event_bus.cpp；示例见 examples/eventbus_example.cpp
//
// 核心思想（观察者模式 + 主题匹配）：
//   发布者只认 EventBus，不认识任何订阅者；订阅者只认主题字符串；
//   双方完全解耦，新增一方的代码不用改另一方。
//   主题支持 "sensor.*" 通配：前缀匹配 sensor/ 开头的所有主题。
// ============================================================================

#ifndef COMMON_EVENTBUS_EVENT_BUS_H_
#define COMMON_EVENTBUS_EVENT_BUS_H_

#include <condition_variable>
#include <deque>
#include <functional>
#include <map>
#include <mutex>
#include <string>
#include <thread>
#include <unordered_map>
#include <utility>
#include <vector>

// 事件载荷统一用 JSON：灵活（字段随意）、可打印、可跨语言
#include "nlohmann/json.hpp"

namespace event {

// 订阅者回调：参数是事件主题与载荷（JSON）
using EventHandler = std::function<void(const std::string& topic, const nlohmann::json& payload)>;

// 事件总线：全局可共用一个实例（它本身就是无状态广播中心）
class EventBus {
public:
    EventBus() = default;
    ~EventBus();                                // 析构停异步线程，防止回调访问已销毁对象

    EventBus(const EventBus&) = delete;         // 禁止拷贝（内部有线程与锁）
    EventBus& operator=(const EventBus&) = delete;

    // 订阅一个主题（pattern 支持尾部通配："sensor.*" 匹配所有 sensor/ 开头主题）
    // 返回订阅 id，退订时用；同一主题可被多方重复订阅，各自都会收到
    int Subscribe(const std::string& pattern, EventHandler handler);

    // 退订：按 Subscribe 返回的 id；存在返回 true
    bool Unsubscribe(int id);

    // 同步发布：在调用者线程里依次调用所有匹配的订阅者，全部执行完才返回
    // 注意：某个订阅者耗时会拖住发布者，适合轻量通知
    void Publish(const std::string& topic, const nlohmann::json& payload);

    // 异步发布：事件进内部队列，由后台线程派发；发布者立即返回不阻塞
    // 适合订阅者可能耗时的场合（如写文件、发网络）
    void PublishAsync(const std::string& topic, const nlohmann::json& payload);

    // 当前有效订阅总数（诊断用）
    std::size_t HandlerCount() const;

private:
    // 一条待异步派发的事件
    struct Item {
        std::string      topic;
        nlohmann::json   payload;
    };

    // 主题是否匹配订阅模式：全等，或模式以 ".*" 结尾且主题以该前缀开头
    static bool Matches(const std::string& pattern, const std::string& topic);

    // 把事件派发给当前所有匹配的订阅者（同步与异步共用的实际执行体）
    void Dispatch(const std::string& topic, const nlohmann::json& payload);

    // 异步线程主循环：从队列取事件逐条派发
    void WorkerLoop();

    // 确保异步线程已启动（第一次 PublishAsync 时懒启动）
    void EnsureWorker();

    // ---- 订阅表 ----
    mutable std::mutex subs_mtx_;   // 保护订阅表与 id 计数
    // 主题模式 -> (订阅 id -> 回调)；用 map 是为了让同一主题的多个订阅者派发顺序稳定
    std::map<std::string, std::unordered_map<int, EventHandler>> subs_;
    int next_id_ = 1;               // 订阅 id 发号器，从 1 起（0 视为非法）

    // ---- 异步派发队列 ----
    std::mutex              q_mtx_;   // 保护队列与 stop_ 标志
    std::condition_variable cv_;      // 队列非空或停机时唤醒后台线程（防自旋）
    std::deque<Item>        queue_;   // 待派发事件队列
    bool                    stop_ = false;
    std::thread             worker_;  // 异步派发线程（懒启动）
};

}  // namespace event

#endif  // COMMON_EVENTBUS_EVENT_BUS_H_

// ============================================================================
// eventbus/event_bus.cpp — common::eventbus 事件总线实现
//
// 功能：实现 event_bus.h 的订阅表管理、主题匹配、同步/异步派发
// 使用场景：被 common::eventbus 的使用者间接链接，不直接 include
// 关系：对应接口在 eventbus/event_bus.h，用法示例在 examples/eventbus_example.cpp
// ============================================================================

#include "eventbus/event_bus.h"

#include <algorithm>

namespace event {

// ---------------------------------------------------------------------------
// 订阅管理
// ---------------------------------------------------------------------------

// 订阅：登记回调并发号；持锁期间只做登记，不执行任何用户代码
int EventBus::Subscribe(const std::string& pattern, EventHandler handler) {
    std::lock_guard<std::mutex> lock(subs_mtx_);   // 订阅表是共享数据，全程加锁
    int id = next_id_++;                           // 发号器自增，id 全局唯一
    subs_[pattern][id] = std::move(handler);       // 挂到对应主题模式下
    return id;
}

// 退订：扫所有主题模式找到该 id 删掉；没有匹配的 id 返回 false
bool EventBus::Unsubscribe(int id) {
    std::lock_guard<std::mutex> lock(subs_mtx_);
    for (auto& pair : subs_) {                     // 逐个主题模式找
        auto& handlers = pair.second;
        if (handlers.erase(id) > 0) {              // erase 返回删除个数，>0 说明找到了
            return true;
        }
    }
    return false;                                  // id 不存在（或已退订过）
}

// 当前有效订阅总数
std::size_t EventBus::HandlerCount() const {
    std::lock_guard<std::mutex> lock(subs_mtx_);
    std::size_t n = 0;
    for (const auto& pair : subs_) {               // 累加每个主题模式下的订阅数
        n += pair.second.size();
    }
    return n;
}

// ---------------------------------------------------------------------------
// 发布
// ---------------------------------------------------------------------------

// 同步发布：调用者线程里直接派发，简单直接
void EventBus::Publish(const std::string& topic, const nlohmann::json& payload) {
    Dispatch(topic, payload);                      // 派发细节见 Dispatch
}

// 异步发布：事件入队，后台线程负责派发，发布者不等
void EventBus::PublishAsync(const std::string& topic, const nlohmann::json& payload) {
    EnsureWorker();                                // 首次使用时才起线程（省资源）
    {
        std::lock_guard<std::mutex> lock(q_mtx_);
        queue_.push_back(Item{topic, payload});    // 深拷贝一份进队列：发布者后续改 payload 不影响已发事件
    }
    cv_.notify_one();                              // 叫醒后台线程
}

// ---------------------------------------------------------------------------
// 内部实现
// ---------------------------------------------------------------------------

// 析构：停后台线程；先置停机标志再 join，保证已入队事件派发完才退出
EventBus::~EventBus() {
    {
        std::lock_guard<std::mutex> lock(q_mtx_);
        stop_ = true;                              // 通知后台线程收工
    }
    cv_.notify_all();                              // 唤醒可能在等待的后台线程
    if (worker_.joinable()) {                      // 等线程退出（WorkerLoop 停机前会清空队列）
        worker_.join();
    }
}

// 懒启动后台线程：只在第一次 PublishAsync 时创建
void EventBus::EnsureWorker() {
    std::lock_guard<std::mutex> lock(q_mtx_);
    if (!worker_.joinable()) {                     // 没启动过才启动
        stop_ = false;
        worker_ = std::thread(&EventBus::WorkerLoop, this);
    }
}

// 主题匹配：支持两种写法
//   "user.login"  全等匹配
//   "sensor.*"    前缀通配，匹配所有以 "sensor." 开头的主题
bool EventBus::Matches(const std::string& pattern, const std::string& topic) {
    if (pattern == topic) {                        // 精确匹配优先判断
        return true;
    }
    // 通配匹配：必须以 ".*" 结尾才算通配模式，否则按字面全等处理
    const std::string wild = ".*";
    if (pattern.size() > wild.size() &&
        pattern.compare(pattern.size() - wild.size(), wild.size(), wild) == 0) {
        std::string prefix = pattern.substr(0, pattern.size() - wild.size());
        return topic.rfind(prefix, 0) == 0;        // rfind(pos=0) 即"以前缀开头"
    }
    return false;
}

// 派发：把事件交给当前所有匹配的订阅者
// 关键设计：先在锁内"快照"出要通知的回调列表，再在锁外逐个调用。
// 若拿着锁调用户回调：回调里再 Subscribe/Publish 就会死锁；所以一律锁外执行
void EventBus::Dispatch(const std::string& topic, const nlohmann::json& payload) {
    std::vector<EventHandler> snapshot;            // 本次要通知的回调快照
    {
        std::lock_guard<std::mutex> lock(subs_mtx_);
        for (const auto& pair : subs_) {           // 遍历每种订阅模式
            if (!Matches(pair.first, topic)) {     // 模式不匹配就跳过
                continue;
            }
            for (const auto& h : pair.second) {    // 拷贝回调进快照（订阅者派发中途退订也不影响本轮）
                snapshot.push_back(h.second);
            }
        }
    }
    // 锁外执行：一个订阅者抛异常不能拖垮其他订阅者和总线本身
    for (const auto& h : snapshot) {
        try {
            h(topic, payload);                     // 执行订阅者回调
        } catch (...) {                            // 故意吞掉：事件系统绝不能反过来炸了发布者
            // 单个订阅者异常被隔离；需要追责可在订阅者回调里自己记日志
        }
    }
}

// 异步线程主循环：取事件、派发；停机且队列清空后退出
void EventBus::WorkerLoop() {
    while (true) {
        Item item;
        {
            std::unique_lock<std::mutex> lock(q_mtx_);
            // 队列空且未停机就睡；条件变量防自旋空转浪费 CPU
            cv_.wait(lock, [this] { return !queue_.empty() || stop_; });
            if (queue_.empty()) {                  // 被唤醒但队列空 = 停机收尾
                break;
            }
            item = std::move(queue_.front());      // 取走队头事件
            queue_.pop_front();
        }
        Dispatch(item.topic, item.payload);        // 锁外派发（同同步路径）
    }
}

}  // namespace event

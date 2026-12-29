// common::eventbus — 事件总线使用示例（可直接运行）
//
// 演示：精确订阅、通配订阅、同步/异步发布、退订、订阅者异常隔离
// 编译运行（在 common 目录下）：
//   cmake -S . -B build -DCMAKE_BUILD_TYPE=Release && cmake --build build -j
//   ./build/examples/common_example_eventbus

#include "eventbus/event_bus.h"

#include <atomic>
#include <chrono>
#include <iostream>
#include <memory>
#include <stdexcept>
#include <string>
#include <thread>
#include <vector>

// 极简断言：失败计数 + 打印，最后统一报 ALL PASS / FAILED
int failed = 0;
#define CHECK(cond)                                                                  \
    do {                                                                             \
        if (cond) {                                                                  \
            std::cout << "  [PASS] " << #cond << "\n";                               \
        } else {                                                                     \
            std::cout << "  [FAIL] " << #cond << "  (line " << __LINE__ << ")\n";    \
            failed++;                                                                \
        }                                                                            \
    } while (0)

int main() {
    // -----------------------------------------------------------------------
    // 1. 精确订阅 + 同步发布：发布者发一条，订阅者收到主题与 JSON 载荷
    // -----------------------------------------------------------------------
    std::cout << "=== 1. 精确订阅与同步发布 ===\n";
    event::EventBus bus;

    std::string got_topic;                                // 记录订阅者收到的主题
    int got_uid = 0;
    int id_login = bus.Subscribe("user.login",            // 只关心 user.login 这一个主题
                                [&](const std::string& topic, const nlohmann::json& p) {
                                    got_topic = topic;
                                    got_uid = p.value("uid", 0);
                                });
    bus.Publish("user.login", {{"uid", 42}, {"ip", "10.0.0.1"}});   // 同步发布：返回时回调已执行完
    CHECK(got_topic == "user.login");                     // 主题原样送达
    CHECK(got_uid == 42);                                 // 载荷字段取得到
    CHECK(bus.HandlerCount() == 1);                       // 当前共 1 个订阅

    // -----------------------------------------------------------------------
    // 2. 通配订阅："sensor.*" 一次订阅收所有 sensor/ 开头的事件
    // -----------------------------------------------------------------------
    std::cout << "=== 2. 通配订阅 ===\n";
    std::vector<std::string> sensor_events;               // 收到的 sensor 事件主题
    bus.Subscribe("sensor.*", [&](const std::string& topic, const nlohmann::json&) {
        sensor_events.push_back(topic);
    });

    bus.Publish("sensor.temperature", {{"value", 26.5}}); // 命中通配
    bus.Publish("sensor.humidity", {{"value", 61}});      // 命中通配
    bus.Publish("user.logout", {});                       // 不命中：user 前缀
    CHECK(sensor_events.size() == 2);                     // 只收到两条 sensor 事件
    CHECK(sensor_events[0] == "sensor.temperature");
    CHECK(sensor_events[1] == "sensor.humidity");

    // -----------------------------------------------------------------------
    // 3. 异步发布：发布者立即返回，回调在后台线程执行，等齐 3 条
    // -----------------------------------------------------------------------
    std::cout << "=== 3. 异步发布 ===\n";
    auto async_count = std::make_shared<std::atomic<int>>(0);   // 计数器用 shared_ptr：异步回调存活期长于本作用域的风险点
    bus.Subscribe("job.done", [async_count](const std::string&, const nlohmann::json&) {
        async_count->fetch_add(1);                        // 后台线程里累加（atomic 保证并发安全）
    });

    for (int i = 0; i < 3; ++i) {
        bus.PublishAsync("job.done", {{"seq", i}});       // 发布者不等派发完成
    }
    for (int i = 0; i < 100 && async_count->load() < 3; ++i) {  // 轮询等 3 条都派发完（最多 2 秒）
        std::this_thread::sleep_for(std::chrono::milliseconds(20));
    }
    CHECK(async_count->load() == 3);                      // 三条都送达

    // -----------------------------------------------------------------------
    // 4. 退订：Unsubscribe 之后不再收到新事件
    // -----------------------------------------------------------------------
    std::cout << "=== 4. 退订 ===\n";
    CHECK(bus.Unsubscribe(id_login));                     // 用 Subscribe 返回的 id 退订
    got_uid = -1;
    bus.Publish("user.login", {{"uid", 99}});
    CHECK(got_uid == -1);                                 // 回调没再被调用
    CHECK(!bus.Unsubscribe(id_login));                    // 重复退订返回 false
    CHECK(!bus.Unsubscribe(0));                           // 非法 id 也返回 false

    // -----------------------------------------------------------------------
    // 5. 异常隔离：一个订阅者抛异常，不影响其他订阅者收到同一事件
    // -----------------------------------------------------------------------
    std::cout << "=== 5. 订阅者异常隔离 ===\n";
    bool healthy_got = false;                             // 正常订阅者是否收到
    bus.Subscribe("risk.topic", [](const std::string&, const nlohmann::json&) {
        throw std::runtime_error("坏订阅者故意抛异常");   // 第一个订阅者炸了
    });
    bus.Subscribe("risk.topic", [&](const std::string&, const nlohmann::json&) {
        healthy_got = true;                               // 第二个订阅者还要正常干活
    });
    bus.Publish("risk.topic", {});                        // 发布者自身不会被异常波及
    CHECK(healthy_got);                                   // 正常订阅者照常收到

    std::cout << "########## common::eventbus 示例 " << (failed == 0 ? "ALL PASS" : "FAILED")
              << " ##########\n";
    return failed == 0 ? 0 : 1;
}

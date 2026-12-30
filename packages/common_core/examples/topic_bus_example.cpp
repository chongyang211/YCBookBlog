// common::TopicBus — 字节载荷主题事件总线使用示例（可直接运行）
//
// 演示：精确订阅与载荷传递、'*' 单段与 '#' 多段通配、seq 序号、
//       异步 Post、非法模式 / 非法发布主题的边界返回值、Unsubscribe
// 编译运行（在 common_core 目录下）：
//   cmake --preset min && cmake --build --preset min
//   ./build/min/examples/common_example_topic_bus

#include "eventbus/topic_bus.h"

#include <atomic>
#include <chrono>
#include <future>
#include <iostream>
#include <memory>
#include <string>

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
    using common::Errc;
    using common::TopicBus;

    std::unique_ptr<TopicBus> bus;
    CHECK(TopicBus::Create(/*delivery=*/nullptr, &bus).ok());  // nullptr：总线内部建串行线程

    // -----------------------------------------------------------------------
    // 1. 精确订阅：Publish 同步派发，载荷与主题原样送达，seq 单调递增
    // -----------------------------------------------------------------------
    std::cout << "=== 1. 精确订阅 ===\n";
    std::string got_topic;
    std::string got_data;
    std::atomic<uint64_t> last_seq{0};
    uint64_t sub1 = 0;
    CHECK(bus->Subscribe("player.start",
                         [&](const TopicBus::Event& e) {
                             got_topic = e.topic;
                             got_data.assign(static_cast<const char*>(e.data), e.size);
                             last_seq = e.seq;
                         },
                         nullptr, &sub1)
                  .ok());
    const std::string payload = R"({"vol":7})";
    int matched = -1;
    CHECK(bus->Publish("player.start", payload.data(), payload.size(), &matched).ok());
    CHECK(matched == 1);
    CHECK(got_topic == "player.start");
    CHECK(got_data == payload);
    const uint64_t seq1 = last_seq.load();

    CHECK(bus->Publish("player.start", nullptr, 0, &matched).ok());  // 空载荷也允许
    CHECK(matched == 1);
    CHECK(last_seq.load() > seq1);  // seq 单调递增

    // -----------------------------------------------------------------------
    // 2. 通配：'*' 匹配恰好一段，'#' 匹配零段或多段，'#' 匹配全部
    // -----------------------------------------------------------------------
    std::cout << "=== 2. 通配匹配 ===\n";
    std::atomic<int> exact_hits{0}, star_hits{0}, hash_hits{0}, all_hits{0};
    CHECK(bus->Subscribe("media.play", [&](const TopicBus::Event&) { exact_hits++; }).ok());
    CHECK(bus->Subscribe("media.*", [&](const TopicBus::Event&) { star_hits++; }).ok());
    CHECK(bus->Subscribe("media.#", [&](const TopicBus::Event&) { hash_hits++; }).ok());
    CHECK(bus->Subscribe("#", [&](const TopicBus::Event&) { all_hits++; }).ok());
    CHECK(bus->SubscriberCount("media.play") == 4);

    CHECK(bus->Publish("media.play", nullptr, 0, &matched).ok());
    CHECK(matched == 4);  // 精确 + * + # + #
    CHECK(bus->Publish("media.pause", nullptr, 0, &matched).ok());
    CHECK(matched == 3);  // * + # + #（精确 media.play 不匹配）
    CHECK(bus->Publish("media.play.full", nullptr, 0, &matched).ok());
    CHECK(matched == 2);  // # 匹配多段 + #；'*' 只匹配恰好一段，不匹配
    CHECK(bus->Publish("player.stop", nullptr, 0, &matched).ok());
    CHECK(matched == 1);  // 只被兜底的 # 收到

    // -----------------------------------------------------------------------
    // 3. 异步 Post：载荷拷贝后在总线内部串行线程上投递
    // -----------------------------------------------------------------------
    std::cout << "=== 3. 异步 Post ===\n";
    std::promise<std::string> async_got;
    CHECK(bus->Subscribe("async.thing",
                         [&](const TopicBus::Event& e) {
                             async_got.set_value(std::string(static_cast<const char*>(e.data), e.size));
                         })
                  .ok());
    const std::string async_payload = "ping";
    CHECK(bus->Post("async.thing", async_payload.data(), async_payload.size()).ok());
    auto async_future = async_got.get_future();
    CHECK(async_future.wait_for(std::chrono::seconds(2)) == std::future_status::ready);
    CHECK(async_future.get() == async_payload);

    // -----------------------------------------------------------------------
    // 4. 边界：空模式 / 空段 / 通配符不是整段都返回 kInvalidArg；
    //    发布主题含通配符同样被拒
    // -----------------------------------------------------------------------
    std::cout << "=== 4. 边界返回值 ===\n";
    CHECK(bus->Subscribe("", nullptr).code() == Errc::kInvalidArg);
    CHECK(bus->Subscribe("a..b", nullptr).code() == Errc::kInvalidArg);    // 空段
    CHECK(bus->Subscribe("medi*a", nullptr).code() == Errc::kInvalidArg);  // 不是整段
    CHECK(bus->Publish("media.*", nullptr, 0).code() == Errc::kInvalidArg);
    CHECK(bus->SubscriberCount("") == -1);                                 // 非法主题

    // -----------------------------------------------------------------------
    // 5. Unsubscribe：注销后不再收到；重复注销返回 kNotFound
    // -----------------------------------------------------------------------
    std::cout << "=== 5. 取消订阅 ===\n";
    CHECK(bus->Unsubscribe(sub1).ok());
    CHECK(bus->Unsubscribe(sub1).code() == Errc::kNotFound);
    CHECK(bus->Publish("player.start", nullptr, 0, &matched).ok());
    CHECK(matched == 1);  // 只剩兜底的 #

    std::cout << "########## common::topic_bus 示例 " << (failed == 0 ? "ALL PASS" : "FAILED")
              << " ##########\n";
    return failed == 0 ? 0 : 1;
}

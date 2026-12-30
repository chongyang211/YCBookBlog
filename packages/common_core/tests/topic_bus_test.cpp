// yc.topic_bus — 精确/通配匹配、seq、异步 Post、边界单元测试
#include "eventbus/topic_bus.h"

#include <atomic>
#include <memory>
#include <string>

#include "yc_test.h"

YC_TEST(topic_bus, exact_publish_payload_and_seq) {
  std::unique_ptr<common::TopicBus> bus;
  YC_EXPECT_TRUE(common::TopicBus::Create(nullptr, &bus).ok());
  std::string got_topic, got_data;
  std::atomic<uint64_t> last_seq{0};
  bus->Subscribe("player.start",
                 [&](const common::TopicBus::Event& e) {
                   got_topic = e.topic;
                   got_data.assign(static_cast<const char*>(e.data), e.size);
                   last_seq = e.seq;
                 });
  const std::string payload = R"({"vol":7})";
  int matched = -1;
  YC_EXPECT_TRUE(bus->Publish("player.start", payload.data(), payload.size(), &matched).ok());
  YC_EXPECT_EQ(matched, 1);
  YC_EXPECT_EQ(got_topic, "player.start");
  YC_EXPECT_EQ(got_data, payload);
  const uint64_t seq1 = last_seq.load();
  YC_EXPECT_TRUE(bus->Publish("player.start", nullptr, 0, &matched).ok());
  YC_EXPECT_GT(last_seq.load(), seq1);
}

YC_TEST(topic_bus, wildcard_matrix) {
  std::unique_ptr<common::TopicBus> bus;
  YC_ASSERT_TRUE(common::TopicBus::Create(nullptr, &bus).ok());
  std::atomic<int> exact{0}, star{0}, hash{0}, all{0};
  bus->Subscribe("media.play", [&](const common::TopicBus::Event&) { exact++; });
  bus->Subscribe("media.*", [&](const common::TopicBus::Event&) { star++; });
  bus->Subscribe("media.#", [&](const common::TopicBus::Event&) { hash++; });
  bus->Subscribe("#", [&](const common::TopicBus::Event&) { all++; });
  YC_EXPECT_EQ(bus->SubscriberCount("media.play"), 4);

  int matched = -1;
  bus->Publish("media.play", nullptr, 0, &matched);
  YC_EXPECT_EQ(matched, 4);
  bus->Publish("media.pause", nullptr, 0, &matched);
  YC_EXPECT_EQ(matched, 3);
  bus->Publish("media.play.full", nullptr, 0, &matched);
  YC_EXPECT_EQ(matched, 2);  // '*' 只匹配恰好一段；'#' 匹配多段 + 兜底
  bus->Publish("player.stop", nullptr, 0, &matched);
  YC_EXPECT_EQ(matched, 1);
}

YC_TEST(topic_bus, invalid_patterns_and_publish_topic) {
  std::unique_ptr<common::TopicBus> bus;
  YC_ASSERT_TRUE(common::TopicBus::Create(nullptr, &bus).ok());
  YC_EXPECT_TRUE(bus->Subscribe("", nullptr).code() == common::Errc::kInvalidArg);
  YC_EXPECT_TRUE(bus->Subscribe("a..b", nullptr).code() == common::Errc::kInvalidArg);
  YC_EXPECT_TRUE(bus->Subscribe("medi*a", nullptr).code() == common::Errc::kInvalidArg);
  YC_EXPECT_TRUE(bus->Publish("media.*", nullptr, 0).code() == common::Errc::kInvalidArg);
  YC_EXPECT_EQ(bus->SubscriberCount(""), -1);
}

#if COMMON_TEST_HAS_THREADS
YC_TEST(topic_bus, async_post_delivers_copy) {
  std::unique_ptr<common::TopicBus> bus;
  YC_ASSERT_TRUE(common::TopicBus::Create(nullptr, &bus).ok());
  auto got = std::make_shared<std::atomic<int>>(0);
  std::string payload;
  bus->Subscribe("async.thing", [&](const common::TopicBus::Event& e) {
    payload.assign(static_cast<const char*>(e.data), e.size);
    got->fetch_add(1);
  });
  const std::string data = "ping";
  YC_EXPECT_TRUE(bus->Post("async.thing", data.data(), data.size()).ok());
  YC_EXPECT_TRUE(yc_test::wait_until([&] { return got->load() == 1; }));
  YC_EXPECT_EQ(payload, "ping");
}
#endif

YC_TEST(topic_bus, unsubscribe_stops_delivery) {
  std::unique_ptr<common::TopicBus> bus;
  YC_ASSERT_TRUE(common::TopicBus::Create(nullptr, &bus).ok());
  uint64_t sub = 0;
  bus->Subscribe("x.y", [](const common::TopicBus::Event&) {}, nullptr, &sub);
  YC_EXPECT_TRUE(bus->Unsubscribe(sub).ok());
  YC_EXPECT_TRUE(bus->Unsubscribe(sub).code() == common::Errc::kNotFound);
  int matched = -1;
  YC_EXPECT_TRUE(bus->Publish("x.y", nullptr, 0, &matched).ok());
  YC_EXPECT_EQ(matched, 0);
}

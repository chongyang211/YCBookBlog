// yc.eventbus — EventBus 精确/通配/异步/退订/异常隔离单元测试
#include "eventbus/event_bus.h"

#include <atomic>
#include <memory>
#include <stdexcept>
#include <string>
#include <vector>

#include "yc_test.h"

YC_TEST(eventbus, exact_subscribe_and_publish) {
  event::EventBus bus;
  std::string got_topic;
  int got_uid = 0;
  const int id = bus.Subscribe("user.login",
                               [&](const std::string& topic, const nlohmann::json& p) {
                                 got_topic = topic;
                                 got_uid = p.value("uid", 0);
                               });
  bus.Publish("user.login", {{"uid", 42}});
  YC_EXPECT_EQ(got_topic, "user.login");
  YC_EXPECT_EQ(got_uid, 42);
  YC_EXPECT_EQ(bus.HandlerCount(), 1);
  YC_EXPECT_GE(id, 0);
}

YC_TEST(eventbus, wildcard_prefix_matching) {
  event::EventBus bus;
  std::vector<std::string> sensor_events;
  bus.Subscribe("sensor.*", [&](const std::string& topic, const nlohmann::json&) {
    sensor_events.push_back(topic);
  });
  bus.Publish("sensor.temperature", {{"value", 26.5}});
  bus.Publish("sensor.humidity", {{"value", 61}});
  bus.Publish("user.logout", {});
  YC_EXPECT_EQ(sensor_events.size(), 2u);
  YC_EXPECT_EQ(sensor_events[0], "sensor.temperature");
  YC_EXPECT_EQ(sensor_events[1], "sensor.humidity");
}

YC_TEST(eventbus, async_publish_delivers_all) {
  event::EventBus bus;
  auto count = std::make_shared<std::atomic<int>>(0);
  bus.Subscribe("job.done", [count](const std::string&, const nlohmann::json&) {
    count->fetch_add(1);
  });
  for (int i = 0; i < 3; ++i) bus.PublishAsync("job.done", {{"seq", i}});
  YC_EXPECT_TRUE(yc_test::wait_until([&] { return count->load() == 3; }, 2000));
  YC_EXPECT_EQ(count->load(), 3);
}

YC_TEST(eventbus, unsubscribe_stops_delivery) {
  event::EventBus bus;
  int got = 0;
  const int id = bus.Subscribe("once.topic",
                               [&](const std::string&, const nlohmann::json&) { got = 1; });
  YC_EXPECT_TRUE(bus.Unsubscribe(id));
  bus.Publish("once.topic", {});
  YC_EXPECT_EQ(got, 0);
  YC_EXPECT_FALSE(bus.Unsubscribe(id));  // 重复退订返回 false
  YC_EXPECT_FALSE(bus.Unsubscribe(0));   // 非法 id 返回 false
}

YC_TEST(eventbus, subscriber_exception_isolated) {
  event::EventBus bus;
  bool healthy_got = false;
  bus.Subscribe("risk.topic", [](const std::string&, const nlohmann::json&) {
    throw std::runtime_error("bad subscriber");
  });
  bus.Subscribe("risk.topic",
                [&](const std::string&, const nlohmann::json&) { healthy_got = true; });
  bus.Publish("risk.topic", {});  // 发布者不被异常波及
  YC_EXPECT_TRUE(healthy_got);
}

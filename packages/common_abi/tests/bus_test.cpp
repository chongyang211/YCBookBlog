// bus 测试：模式匹配、同步/异步投递、退订语义、cleanup、异常隔离
#include <atomic>
#include <mutex>
#include <stdexcept>
#include <string>
#include <thread>
#include <vector>

#include "test_util.h"
#include "yc_test.h"

using yc_test::Counter;
using yc_test::wait_until;

namespace {

struct Recorder {
  std::mutex mu;
  std::vector<std::string> topics;
  std::vector<std::string> payloads;
  std::vector<uint64_t> seqs;
  std::atomic<int> n{0};
};

void YC_CALL record(const yc_event* ev, void* u) {
  auto* r = static_cast<Recorder*>(u);
  {
    std::lock_guard<std::mutex> g(r->mu);
    r->topics.emplace_back(ev->topic);
    r->payloads.emplace_back(ev->data ? std::string(static_cast<const char*>(ev->data), ev->size) : std::string());
    r->seqs.push_back(ev->seq);
  }
  r->n++;
}

yc_bus* make_bus() {
  yc_bus* b = nullptr;
  yc_bus_create(nullptr, &b);
  return b;
}

int matches(const char* pattern, const char* topic) {
  yc_bus* b = make_bus();
  Recorder r;
  uint64_t id = 0;
  yc_bus_subscribe(b, pattern, record, &r, nullptr, &id);
  const int32_t n = yc_bus_publish(b, topic, nullptr, 0);
  yc_bus_destroy(b);
  return n;
}

}  // namespace

YC_TEST(bus, pattern_matching) {
  YC_EXPECT_EQ(matches("player.state", "player.state"), 1);
  YC_EXPECT_EQ(matches("player.state", "player.stat"), 0);
  YC_EXPECT_EQ(matches("player.*", "player.state"), 1);
  YC_EXPECT_EQ(matches("player.*", "player"), 0);
  YC_EXPECT_EQ(matches("player.*", "player.a.b"), 0);
  YC_EXPECT_EQ(matches("player.#", "player"), 1);
  YC_EXPECT_EQ(matches("player.#", "player.a"), 1);
  YC_EXPECT_EQ(matches("player.#", "player.a.b"), 1);
  YC_EXPECT_EQ(matches("player.#", "playerx.a"), 0);
  YC_EXPECT_EQ(matches("#", "anything.at.all"), 1);
  YC_EXPECT_EQ(matches("*.state", "ui.state"), 1);
  YC_EXPECT_EQ(matches("a.#.z", "a.z"), 1);
  YC_EXPECT_EQ(matches("a.#.z", "a.b.c.z"), 1);
  YC_EXPECT_EQ(matches("a.#.z", "a.b.c"), 0);
}

YC_TEST(bus, invalid_arguments) {
  yc_bus* b = make_bus();
  YC_ASSERT_TRUE(b != nullptr);
  Recorder r;
  uint64_t id = 0;
  YC_EXPECT_EQ(yc_bus_create(nullptr, nullptr), YC_E_INVALID_ARG);
  YC_EXPECT_EQ(yc_bus_subscribe(b, "", record, &r, nullptr, &id), YC_E_INVALID_ARG);
  YC_EXPECT_EQ(yc_bus_subscribe(b, "a..b", record, &r, nullptr, &id), YC_E_INVALID_ARG);
  YC_EXPECT_EQ(yc_bus_subscribe(b, "a.b*", record, &r, nullptr, &id), YC_E_INVALID_ARG);
  YC_EXPECT_EQ(yc_bus_subscribe(b, "a", nullptr, &r, nullptr, &id), YC_E_INVALID_ARG);
  YC_EXPECT_EQ(yc_bus_publish(b, "a.*", nullptr, 0), YC_E_INVALID_ARG);
  YC_EXPECT_EQ(yc_bus_publish(b, "a.#", nullptr, 0), YC_E_INVALID_ARG);
  YC_EXPECT_EQ(yc_bus_publish(b, "a", nullptr, 3), YC_E_INVALID_ARG);
  YC_EXPECT_EQ(yc_bus_publish(nullptr, "a", nullptr, 0), YC_E_INVALID_ARG);
  YC_EXPECT_EQ(yc_bus_unsubscribe(b, 12345), YC_E_NOT_FOUND);
  yc_bus_destroy(b);
  yc_bus_destroy(nullptr);
}

YC_TEST(bus, publish_is_synchronous_with_payload_and_seq) {
  yc_bus* b = make_bus();
  Recorder r;
  uint64_t id = 0;
  YC_ASSERT_EQ(yc_bus_subscribe(b, "x.#", record, &r, nullptr, &id), YC_OK);
  YC_EXPECT_GT(id, 0u);
  YC_EXPECT_EQ(yc_bus_publish(b, "x.a", "hello", 5), 1);
  YC_EXPECT_EQ(yc_bus_publish(b, "x.b", nullptr, 0), 1);
  YC_EXPECT_EQ(yc_bus_publish(b, "y", "zz", 2), 0);
  YC_ASSERT_EQ(r.n.load(), 2);
  YC_EXPECT_EQ(r.topics[0], std::string("x.a"));
  YC_EXPECT_EQ(r.payloads[0], std::string("hello"));
  YC_EXPECT_EQ(r.payloads[1], std::string());
  YC_EXPECT_LT(r.seqs[0], r.seqs[1]);
  YC_EXPECT_EQ(yc_bus_subscriber_count(b, "x.q"), 1);
  YC_EXPECT_EQ(yc_bus_subscriber_count(b, "y"), 0);
  yc_bus_destroy(b);
}

#ifndef YC_TEST_NO_THREADS
YC_TEST(bus, post_delivers_in_order_on_other_thread) {
  yc_bus* b = make_bus();
  struct Ctx {
    Recorder r;
    std::thread::id caller = std::this_thread::get_id();
    std::atomic<bool> other_thread{true};
  } ctx;
  auto fn = [](const yc_event* ev, void* u) {
    auto* c = static_cast<Ctx*>(u);
    if (std::this_thread::get_id() == c->caller) c->other_thread = false;
    record(ev, &c->r);
  };
  uint64_t id = 0;
  YC_ASSERT_EQ(yc_bus_subscribe(b, "q", fn, &ctx, nullptr, &id), YC_OK);
  for (int i = 0; i < 200; ++i) {
    const std::string p = std::to_string(i);
    YC_ASSERT_EQ(yc_bus_post(b, "q", p.data(), p.size()), YC_OK);
  }
  YC_ASSERT_TRUE(wait_until([&] { return ctx.r.n.load() == 200; }));
  YC_EXPECT_TRUE(ctx.other_thread.load());
  {
    std::lock_guard<std::mutex> g(ctx.r.mu);
    for (int i = 0; i < 200; ++i) YC_EXPECT_EQ(ctx.r.payloads[static_cast<size_t>(i)], std::to_string(i));
  }
  yc_bus_destroy(b);
}

YC_TEST(bus, post_with_manual_delivery_executor) {
  yc_executor_config cfg;
  yc_executor_config_init(&cfg);
  cfg.kind = YC_EXECUTOR_MANUAL;
  yc_executor* ex = nullptr;
  YC_ASSERT_EQ(yc_executor_create(&cfg, &ex), YC_OK);
  yc_bus* b = nullptr;
  YC_ASSERT_EQ(yc_bus_create(ex, &b), YC_OK);
  Recorder r;
  uint64_t id = 0;
  yc_bus_subscribe(b, "m", record, &r, nullptr, &id);
  YC_EXPECT_EQ(yc_bus_post(b, "m", "1", 1), YC_OK);
  YC_EXPECT_EQ(r.n.load(), 0);
  YC_EXPECT_EQ(yc_executor_run_pending(ex, 0), 1);
  YC_EXPECT_EQ(r.n.load(), 1);
  // 总线销毁后，执行器里残留的事件被丢弃且不访问已释放的订阅者
  YC_EXPECT_EQ(yc_bus_post(b, "m", "2", 1), YC_OK);
  yc_bus_destroy(b);
  YC_EXPECT_EQ(yc_executor_run_pending(ex, 0), 1);
  YC_EXPECT_EQ(r.n.load(), 1);
  yc_executor_destroy(ex, 0);
}

YC_TEST(bus, unsubscribe_waits_for_inflight_callback) {
  yc_bus* b = make_bus();
  struct Ctx {
    std::atomic<bool> entered{false};
    std::atomic<bool> finished{false};
  } ctx;
  auto slow = [](const yc_event*, void* u) {
    auto* c = static_cast<Ctx*>(u);
    c->entered = true;
    std::this_thread::sleep_for(std::chrono::milliseconds(80));
    c->finished = true;
  };
  uint64_t id = 0;
  yc_bus_subscribe(b, "s", slow, &ctx, nullptr, &id);
  std::thread t([&] { yc_bus_publish(b, "s", nullptr, 0); });
  YC_ASSERT_TRUE(wait_until([&] { return ctx.entered.load(); }));
  YC_EXPECT_EQ(yc_bus_unsubscribe(b, id), YC_OK);
  YC_EXPECT_TRUE(ctx.finished.load());
  t.join();
  YC_EXPECT_EQ(yc_bus_publish(b, "s", nullptr, 0), 0);
  yc_bus_destroy(b);
}

YC_TEST(bus, concurrent_publish_and_subscribe) {
  yc_bus* b = make_bus();
  Counter c;
  auto fn = [](const yc_event*, void* u) { static_cast<Counter*>(u)->n++; };
  std::atomic<bool> stop{false};
  std::thread churn([&] {
    while (!stop) {
      uint64_t id = 0;
      if (yc_bus_subscribe(b, "c.#", fn, &c, nullptr, &id) == YC_OK) yc_bus_unsubscribe(b, id);
    }
  });
  std::vector<std::thread> pubs;
  for (int t = 0; t < 4; ++t) {
    pubs.emplace_back([&] {
      for (int i = 0; i < 2000; ++i) yc_bus_publish(b, "c.x", "p", 1);
    });
  }
  for (auto& t : pubs) t.join();
  stop = true;
  churn.join();
  YC_EXPECT_EQ(yc_bus_subscriber_count(b, "c.x"), 0);
  yc_bus_destroy(b);
}
#else
YC_TEST(bus, post_without_delivery_executor_is_unsupported) {
  yc_bus* b = make_bus();
  YC_ASSERT_TRUE(b != nullptr);
  YC_EXPECT_EQ(yc_bus_post(b, "x", nullptr, 0), YC_E_UNSUPPORTED);
  YC_EXPECT_EQ(yc_bus_publish(b, "x", nullptr, 0), 0);
  yc_bus_destroy(b);
}
#endif

YC_TEST(bus, cleanup_called_once_on_unsubscribe_and_destroy) {
  yc_bus* b = make_bus();
  Recorder r;
  Counter cleaned;
  uint64_t a = 0, c = 0;
  yc_bus_subscribe(b, "a", record, &r, nullptr, &a);
  // 用 user 指向 Counter，cleanup 计数
  auto noop = [](const yc_event*, void*) {};
  YC_ASSERT_EQ(yc_bus_subscribe(b, "a", noop, &cleaned, Counter::inc, &a), YC_OK);
  YC_ASSERT_EQ(yc_bus_subscribe(b, "b", noop, &cleaned, Counter::inc, &c), YC_OK);
  YC_EXPECT_EQ(yc_bus_unsubscribe(b, a), YC_OK);
  YC_EXPECT_EQ(cleaned.n.load(), 1);
  YC_EXPECT_EQ(yc_bus_unsubscribe(b, a), YC_E_NOT_FOUND);
  yc_bus_destroy(b);
  YC_EXPECT_EQ(cleaned.n.load(), 2);
}

YC_TEST(bus, unsubscribe_self_inside_callback) {
  yc_bus* b = make_bus();
  struct Ctx {
    yc_bus* bus;
    uint64_t id = 0;
    int calls = 0;
    int32_t rc = 1;
  } ctx{b};
  auto once = [](const yc_event*, void* u) {
    auto* c = static_cast<Ctx*>(u);
    c->calls++;
    c->rc = yc_bus_unsubscribe(c->bus, c->id);
  };
  YC_ASSERT_EQ(yc_bus_subscribe(b, "o", once, &ctx, nullptr, &ctx.id), YC_OK);
  YC_EXPECT_EQ(yc_bus_publish(b, "o", nullptr, 0), 1);
  YC_EXPECT_EQ(ctx.rc, YC_OK);
  YC_EXPECT_EQ(yc_bus_publish(b, "o", nullptr, 0), 0);
  YC_EXPECT_EQ(ctx.calls, 1);
  yc_bus_destroy(b);
}

YC_TEST(bus, throwing_subscriber_does_not_affect_others) {
  yc_bus* b = make_bus();
  Recorder r;
  uint64_t id = 0;
  auto thrower = [](const yc_event*, void*) { throw std::runtime_error("boom"); };
  yc_bus_subscribe(b, "t", thrower, nullptr, nullptr, &id);
  yc_bus_subscribe(b, "t", record, &r, nullptr, &id);
  const int32_t saved = yc_log_get_level();
  yc_log_set_level(YC_LOG_OFF);  // 抑制预期中的 ERROR 日志
  YC_EXPECT_EQ(yc_bus_publish(b, "t", nullptr, 0), 2);
  yc_log_set_level(saved);
  YC_EXPECT_EQ(r.n.load(), 1);
  yc_bus_destroy(b);
}

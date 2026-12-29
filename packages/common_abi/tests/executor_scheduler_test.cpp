// executor / scheduler 测试
#include <atomic>
#include <mutex>
#include <thread>
#include <vector>

#include "test_util.h"
#include "yc_test.h"

using yc_test::Counter;
using yc_test::wait_until;

namespace {

yc_executor* make_exec(int32_t kind, int32_t threads = 0, int32_t max_queue = 0) {
  yc_executor_config cfg;
  yc_executor_config_init(&cfg);
  cfg.kind = kind;
  cfg.threads = threads;
  cfg.max_queue = max_queue;
  cfg.name = "test";
  yc_executor* ex = nullptr;
  yc_executor_create(&cfg, &ex);
  return ex;
}

#ifndef YC_TEST_NO_THREADS  // 仅后台线程用例使用
struct Order {
  std::mutex mu;
  std::vector<int> seq;
};
struct OrderItem {
  Order* o;
  int v;
};
void YC_CALL push_order(void* u) {
  auto* it = static_cast<OrderItem*>(u);
  {
    std::lock_guard<std::mutex> g(it->o->mu);
    it->o->seq.push_back(it->v);
  }
  delete it;
}
void YC_CALL free_order(void* u) { delete static_cast<OrderItem*>(u); }
#endif

}  // namespace

#ifndef YC_TEST_NO_THREADS  // 依赖后台线程的执行器用例
YC_TEST(executor, serial_preserves_order) {
  yc_executor* ex = make_exec(YC_EXECUTOR_SERIAL);
  YC_ASSERT_TRUE(ex != nullptr);
  Order o;
  for (int i = 0; i < 1000; ++i) YC_EXPECT_EQ(yc_executor_post(ex, push_order, new OrderItem{&o, i}, free_order), YC_OK);
  yc_executor_destroy(ex, 1);
  YC_ASSERT_EQ(o.seq.size(), 1000u);
  for (int i = 0; i < 1000; ++i) YC_EXPECT_EQ(o.seq[static_cast<size_t>(i)], i);
}

YC_TEST(executor, pool_runs_concurrently) {
  yc_executor* ex = make_exec(YC_EXECUTOR_POOL, 4);
  YC_ASSERT_TRUE(ex != nullptr);
  struct S {
    std::atomic<int> active{0}, peak{0}, done{0};
  } s;
  for (int i = 0; i < 16; ++i) {
    yc_executor_post(
        ex,
        [](void* u) {
          auto* st = static_cast<S*>(u);
          const int a = ++st->active;
          int p = st->peak.load();
          while (a > p && !st->peak.compare_exchange_weak(p, a)) {
          }
          std::this_thread::sleep_for(std::chrono::milliseconds(20));
          --st->active;
          ++st->done;
        },
        &s, nullptr);
  }
  yc_executor_destroy(ex, 1);
  YC_EXPECT_EQ(s.done.load(), 16);
  YC_EXPECT_GE(s.peak.load(), 2);
}

YC_TEST(executor, delayed_and_cancel) {
  yc_executor* ex = make_exec(YC_EXECUTOR_SERIAL);
  Counter ran, cleaned;
  struct Pair {
    Counter* ran;
    Counter* cleaned;
  } pr{&ran, &cleaned};
  auto run = [](void* u) { static_cast<Pair*>(u)->ran->n++; };
  auto clean = [](void* u) { static_cast<Pair*>(u)->cleaned->n++; };
  uint64_t id1 = 0, id2 = 0;
  YC_EXPECT_EQ(yc_executor_post_delayed(ex, 30, run, &pr, clean, &id1), YC_OK);
  YC_EXPECT_EQ(yc_executor_post_delayed(ex, 10000, run, &pr, clean, &id2), YC_OK);
  YC_EXPECT_EQ(yc_executor_cancel(ex, id2), YC_OK);
  YC_EXPECT_EQ(cleaned.n.load(), 1);
  YC_EXPECT_EQ(yc_executor_cancel(ex, id2), YC_E_NOT_FOUND);
  YC_EXPECT_TRUE(wait_until([&] { return ran.n.load() == 1; }));
  YC_EXPECT_EQ(yc_executor_cancel(ex, id1), YC_E_NOT_FOUND);
  // 销毁时未到期的延时任务调用 cleanup
  YC_EXPECT_EQ(yc_executor_post_delayed(ex, 10000, run, &pr, clean, nullptr), YC_OK);
  yc_executor_destroy(ex, 1);
  YC_EXPECT_EQ(ran.n.load(), 1);
  YC_EXPECT_EQ(cleaned.n.load(), 2);
}

YC_TEST(executor, destroy_without_drain_calls_cleanup) {
  yc_executor* ex = make_exec(YC_EXECUTOR_SERIAL);
  std::atomic<bool> release{false};
  std::atomic<bool> started{false};
  struct Gate {
    std::atomic<bool>* release;
    std::atomic<bool>* started;
  } gate{&release, &started};
  Counter ran, cleaned;
  yc_executor_post(
      ex,
      [](void* u) {
        auto* g = static_cast<Gate*>(u);
        *g->started = true;
        while (!g->release->load()) std::this_thread::yield();
      },
      &gate, nullptr);
  YC_ASSERT_TRUE(wait_until([&] { return started.load(); }));
  for (int i = 0; i < 10; ++i) {
    yc_executor_post(ex, Counter::inc, &ran, [](void* u) { static_cast<Counter*>(u)->n += 100; });
  }
  std::thread t([&] {
    std::this_thread::sleep_for(std::chrono::milliseconds(30));
    release = true;
  });
  yc_executor_destroy(ex, 0);  // 丢弃排队任务，等待正在执行的任务结束
  YC_EXPECT_TRUE(release.load());
  t.join();
  YC_EXPECT_EQ(ran.n.load(), 1000);  // 10 个排队任务都只走了 cleanup（每个 +100）
  (void)cleaned;
}

YC_TEST(executor, task_exception_does_not_kill_executor) {
  yc_executor* ex = make_exec(YC_EXECUTOR_SERIAL);
  const int32_t saved = yc_log_get_level();
  yc_log_set_level(YC_LOG_OFF);
  Counter c;
  yc_executor_post(ex, [](void*) { throw std::runtime_error("boom"); }, nullptr, nullptr);
  yc_executor_post(ex, Counter::inc, &c, nullptr);
  yc_executor_destroy(ex, 1);
  yc_log_set_level(saved);
  YC_EXPECT_EQ(c.n.load(), 1);
}

YC_TEST(executor, destroy_from_own_task_is_safe) {
  yc_executor* ex = make_exec(YC_EXECUTOR_SERIAL);
  std::atomic<int> state{0};
  struct Ctx {
    yc_executor* ex;
    std::atomic<int>* st;
  };
  auto* ctx = new Ctx{ex, &state};
  yc_executor_post(
      ex,
      [](void* u) {
        std::unique_ptr<Ctx> c(static_cast<Ctx*>(u));
        YC_EXPECT_EQ(yc_executor_is_current(c->ex), 1);
        yc_executor_destroy(c->ex, 1);  // 不能死锁
        c->st->store(1);
      },
      ctx, nullptr);
  YC_EXPECT_TRUE(wait_until([&] { return state.load() == 1; }));
}

#endif  // YC_TEST_NO_THREADS

YC_TEST(executor, max_queue_and_invalid) {
  yc_executor* ex = make_exec(YC_EXECUTOR_MANUAL, 0, 2);
  Counter c;
  YC_EXPECT_EQ(yc_executor_post(ex, Counter::inc, &c, nullptr), YC_OK);
  YC_EXPECT_EQ(yc_executor_post(ex, Counter::inc, &c, nullptr), YC_OK);
  YC_EXPECT_EQ(yc_executor_post(ex, Counter::inc, &c, nullptr), YC_E_BUSY);
  YC_EXPECT_EQ(yc_executor_post(ex, nullptr, &c, nullptr), YC_E_INVALID_ARG);
  YC_EXPECT_EQ(yc_executor_post(nullptr, Counter::inc, &c, nullptr), YC_E_INVALID_ARG);
  YC_EXPECT_EQ(yc_executor_pending_count(ex), 2);
  yc_executor_destroy(ex, 0);
  YC_EXPECT_EQ(c.n.load(), 0);

  yc_executor_config cfg;
  yc_executor_config_init(&cfg);
  cfg.kind = 42;
  yc_executor* bad = nullptr;
  YC_EXPECT_EQ(yc_executor_create(&cfg, &bad), YC_E_INVALID_ARG);
  cfg.kind = YC_EXECUTOR_SERIAL;
  cfg.struct_size = 4;
  YC_EXPECT_EQ(yc_executor_create(&cfg, &bad), YC_E_INVALID_ARG);
}

YC_TEST(executor, manual_driven_by_host) {
  yc_executor* ex = make_exec(YC_EXECUTOR_MANUAL);
  Counter c;
  YC_EXPECT_EQ(yc_executor_next_due_ms(ex), -1);
  yc_executor_post(ex, Counter::inc, &c, nullptr);
  yc_executor_post_delayed(ex, 40, Counter::inc, &c, nullptr, nullptr);
  YC_EXPECT_EQ(yc_executor_next_due_ms(ex), 0);
  YC_EXPECT_EQ(yc_executor_run_pending(ex, 0), 1);
  YC_EXPECT_EQ(c.n.load(), 1);
  const int64_t due = yc_executor_next_due_ms(ex);
  YC_EXPECT_GT(due, 0);
  YC_EXPECT_LE(due, 40);
  std::this_thread::sleep_for(std::chrono::milliseconds(due + 5));
  YC_EXPECT_EQ(yc_executor_run_pending(ex, 0), 1);
  YC_EXPECT_EQ(c.n.load(), 2);
#ifndef YC_TEST_NO_THREADS
  yc_executor* serial = make_exec(YC_EXECUTOR_SERIAL);
  YC_EXPECT_EQ(yc_executor_run_pending(serial, 0), YC_E_STATE);
  yc_executor_destroy(serial, 1);
#endif
  yc_executor_destroy(ex, 1);
}

#ifdef YC_TEST_NO_THREADS
// 无线程构建：线程型执行器与调度器返回 UNSUPPORTED，MANUAL 照常可用
YC_TEST(executor, threads_disabled_returns_unsupported) {
  yc_executor_config cfg;
  yc_executor_config_init(&cfg);
  yc_executor* ex = nullptr;
  cfg.kind = YC_EXECUTOR_SERIAL;
  YC_EXPECT_EQ(yc_executor_create(&cfg, &ex), YC_E_UNSUPPORTED);
  cfg.kind = YC_EXECUTOR_POOL;
  YC_EXPECT_EQ(yc_executor_create(&cfg, &ex), YC_E_UNSUPPORTED);
  YC_EXPECT_TRUE(ex == nullptr);
  cfg.kind = YC_EXECUTOR_MANUAL;
  YC_EXPECT_EQ(yc_executor_create(&cfg, &ex), YC_OK);
  yc_executor_destroy(ex, 1);
}

YC_TEST(scheduler, threads_disabled_returns_unsupported) {
  yc_scheduler* s = nullptr;
  YC_EXPECT_EQ(yc_scheduler_create(&s), YC_E_UNSUPPORTED);
  YC_EXPECT_TRUE(s == nullptr);
}
#else
YC_TEST(scheduler, periodic_runs_and_stats) {
  yc_scheduler* s = nullptr;
  YC_ASSERT_EQ(yc_scheduler_create(&s), YC_OK);
  Counter c;
  yc_job_spec spec;
  yc_job_spec_init(&spec);
  spec.name = "tick";
  spec.interval_ms = 10;
  spec.fn = Counter::inc;
  spec.user = &c;
  uint64_t id = 0;
  YC_ASSERT_EQ(yc_scheduler_add(s, &spec, &id), YC_OK);
  YC_EXPECT_TRUE(wait_until([&] { return c.n.load() >= 5; }));
  yc_job_stats st;
  st.struct_size = sizeof(st);
  YC_EXPECT_EQ(yc_scheduler_get_stats(s, id, &st), YC_OK);
  YC_EXPECT_GE(st.runs, 4u);
  YC_EXPECT_EQ(st.enabled, 1);
  YC_EXPECT_EQ(yc_scheduler_job_count(s), 1);
  yc_scheduler_destroy(s);
}

YC_TEST(scheduler, rejects_invalid_interval) {
  yc_scheduler* s = nullptr;
  YC_ASSERT_EQ(yc_scheduler_create(&s), YC_OK);
  Counter c;
  yc_job_spec spec;
  yc_job_spec_init(&spec);
  spec.fn = Counter::inc;
  spec.user = &c;
  spec.interval_ms = -5;
  YC_EXPECT_EQ(yc_scheduler_add(s, &spec, nullptr), YC_E_INVALID_ARG);
  spec.interval_ms = 0;  // 一次性但未给 delay
  YC_EXPECT_EQ(yc_scheduler_add(s, &spec, nullptr), YC_E_INVALID_ARG);
  spec.fn = nullptr;
  spec.interval_ms = 10;
  YC_EXPECT_EQ(yc_scheduler_add(s, &spec, nullptr), YC_E_INVALID_ARG);
  uint64_t id = 0;
  spec.fn = Counter::inc;
  YC_EXPECT_EQ(yc_scheduler_add(s, &spec, &id), YC_OK);
  YC_EXPECT_EQ(yc_scheduler_set_interval(s, id, 0), YC_E_INVALID_ARG);
  YC_EXPECT_EQ(yc_scheduler_remove(s, 999), YC_E_NOT_FOUND);
  yc_scheduler_destroy(s);
}

YC_TEST(scheduler, one_shot_runs_once_then_cleanup) {
  yc_scheduler* s = nullptr;
  YC_ASSERT_EQ(yc_scheduler_create(&s), YC_OK);
  struct S {
    std::atomic<int> runs{0}, cleaned{0};
  } st;
  yc_job_spec spec;
  yc_job_spec_init(&spec);
  spec.interval_ms = 0;
  spec.delay_ms = 10;
  spec.fn = [](void* u) { static_cast<S*>(u)->runs++; };
  spec.cleanup = [](void* u) { static_cast<S*>(u)->cleaned++; };
  spec.user = &st;
  YC_EXPECT_EQ(yc_scheduler_add(s, &spec, nullptr), YC_OK);
  YC_EXPECT_TRUE(wait_until([&] { return st.cleaned.load() == 1; }));
  std::this_thread::sleep_for(std::chrono::milliseconds(30));
  YC_EXPECT_EQ(st.runs.load(), 1);
  YC_EXPECT_EQ(yc_scheduler_job_count(s), 0);
  yc_scheduler_destroy(s);
  YC_EXPECT_EQ(st.cleaned.load(), 1);
}

YC_TEST(scheduler, remove_stops_and_cleans_up_after_inflight) {
  yc_scheduler* s = nullptr;
  YC_ASSERT_EQ(yc_scheduler_create(&s), YC_OK);
  struct S {
    std::atomic<int> runs{0}, cleaned{0};
    std::atomic<bool> in_job{false}, release{false};
  } st;
  yc_job_spec spec;
  yc_job_spec_init(&spec);
  spec.interval_ms = 5;
  spec.fn = [](void* u) {
    auto* p = static_cast<S*>(u);
    p->runs++;
    p->in_job = true;
    while (!p->release.load()) std::this_thread::yield();
  };
  spec.cleanup = [](void* u) { static_cast<S*>(u)->cleaned++; };
  spec.user = &st;
  uint64_t id = 0;
  YC_ASSERT_EQ(yc_scheduler_add(s, &spec, &id), YC_OK);
  YC_ASSERT_TRUE(wait_until([&] { return st.in_job.load(); }));
  YC_EXPECT_EQ(yc_scheduler_remove(s, id), YC_OK);
  YC_EXPECT_EQ(st.cleaned.load(), 0);  // 还在执行，cleanup 延后
  st.release = true;
  YC_EXPECT_TRUE(wait_until([&] { return st.cleaned.load() == 1; }));
  const int runs = st.runs.load();
  std::this_thread::sleep_for(std::chrono::milliseconds(30));
  YC_EXPECT_EQ(st.runs.load(), runs);
  yc_scheduler_destroy(s);
  YC_EXPECT_EQ(st.cleaned.load(), 1);
}

YC_TEST(scheduler, skip_if_running_and_pause) {
  yc_scheduler* s = nullptr;
  YC_ASSERT_EQ(yc_scheduler_create(&s), YC_OK);
  struct S {
    std::atomic<int> runs{0};
  } st;
  yc_job_spec spec;
  yc_job_spec_init(&spec);
  spec.interval_ms = 5;
  spec.fn = [](void* u) {
    static_cast<S*>(u)->runs++;
    std::this_thread::sleep_for(std::chrono::milliseconds(40));
  };
  spec.user = &st;
  uint64_t id = 0;
  YC_ASSERT_EQ(yc_scheduler_add(s, &spec, &id), YC_OK);
  std::this_thread::sleep_for(std::chrono::milliseconds(120));
  yc_job_stats js;
  js.struct_size = sizeof(js);
  YC_EXPECT_EQ(yc_scheduler_get_stats(s, id, &js), YC_OK);
  YC_EXPECT_GT(js.skipped, 0u);
  YC_EXPECT_EQ(yc_scheduler_set_enabled(s, id, 0), YC_OK);
  YC_EXPECT_TRUE(wait_until([&] {
    yc_job_stats x;
    x.struct_size = sizeof(x);
    yc_scheduler_get_stats(s, id, &x);
    return x.running == 0;
  }));
  const int frozen = st.runs.load();
  std::this_thread::sleep_for(std::chrono::milliseconds(50));
  YC_EXPECT_EQ(st.runs.load(), frozen);
  YC_EXPECT_EQ(yc_scheduler_get_stats(s, id, &js), YC_OK);
  YC_EXPECT_EQ(js.next_due_in_ms, -1);
  YC_EXPECT_EQ(yc_scheduler_trigger(s, id), YC_OK);
  YC_EXPECT_TRUE(wait_until([&] { return st.runs.load() == frozen + 1; }));
  yc_scheduler_destroy(s);
}

YC_TEST(scheduler, on_external_executor) {
  yc_executor* ex = make_exec(YC_EXECUTOR_MANUAL);
  yc_scheduler* s = nullptr;
  YC_ASSERT_EQ(yc_scheduler_create(&s), YC_OK);
  Counter c;
  yc_job_spec spec;
  yc_job_spec_init(&spec);
  spec.interval_ms = 5;
  spec.fn = Counter::inc;
  spec.user = &c;
  spec.executor = ex;
  YC_ASSERT_EQ(yc_scheduler_add(s, &spec, nullptr), YC_OK);
  std::this_thread::sleep_for(std::chrono::milliseconds(30));
  YC_EXPECT_EQ(c.n.load(), 0);  // 宿主还没驱动
  YC_EXPECT_GE(yc_executor_run_pending(ex, 0), 1);
  YC_EXPECT_GE(c.n.load(), 1);
  yc_scheduler_destroy(s);
  yc_executor_destroy(ex, 0);  // 丢弃排队中的执行，不能访问已销毁的调度器
}
#endif  // YC_TEST_NO_THREADS

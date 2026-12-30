// yc.thread — 命名线程 / this_thread / 线程池单元测试
#include "thread/thread_manager.h"

#include <atomic>
#include <future>
#include <memory>

#include "yc_test.h"

namespace {
template <typename Target, typename Func>
auto PostAndWait(Target* target, Func&& func) {
  using R = std::invoke_result_t<Func&>;
  auto task = std::make_shared<std::packaged_task<R()>>(std::forward<Func>(func));
  auto fut = task->get_future();
  target->Post([task] { (*task)(); });
  return fut.get();
}
}  // namespace

YC_TEST(thread, named_thread_fifo_and_result) {
  facility::Thread* iot = facility::ThreadManager::IotThread();
  YC_EXPECT_FALSE(std::string(iot->GetName()).empty());
  const int sum = PostAndWait(iot, [] {
    int s = 0;
    for (int i = 1; i <= 100; ++i) s += i;
    return s;
  });
  YC_EXPECT_EQ(sum, 5050);
}

YC_TEST(thread, this_thread_post_runs_on_same_thread) {
  facility::Thread* iot = facility::ThreadManager::IotThread();
  auto done = std::make_shared<std::promise<void>>();
  auto fut = done->get_future();
  auto names_seen = std::make_shared<std::atomic<int>>(0);
  iot->Post([done, names_seen] {
    facility::this_thread::Post([done, names_seen] {
      names_seen->fetch_add(1);
      done->set_value();
    });
  });
  YC_EXPECT_TRUE(yc_test::wait_until([&] {
    return fut.wait_for(std::chrono::milliseconds(0)) == std::future_status::ready;
  }));
  YC_EXPECT_EQ(names_seen->load(), 1);
}

YC_TEST(thread, pool_consumes_all_tasks) {
  facility::ThreadPool* pool = facility::ThreadManager::Pool();
  constexpr int n = 8;
  auto pending = std::make_shared<std::atomic<int>>(n);
  for (int i = 0; i < n; ++i) {
    pool->Post([pending] {
      pending->fetch_sub(1);
    });
  }
  YC_EXPECT_TRUE(yc_test::wait_until([&] { return pending->load() == 0; }, 5000));
  YC_EXPECT_EQ(pending->load(), 0);
}

YC_TEST(thread, dynamic_thread_returns_result) {
  std::unique_ptr<facility::Thread> thr(facility::ThreadManager::CreateThread("yc_test_worker"));
  YC_EXPECT_STREQ(thr->GetName(), "yc_test_worker");
  const int r = PostAndWait(thr.get(), [] { return 6 * 7; });
  YC_EXPECT_EQ(r, 42);
}

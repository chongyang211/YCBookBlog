// yc.executor — 串行 / 延时取消 / kManual / 边界单元测试
#include "executor/executor.h"

#include <atomic>
#include <chrono>
#include <memory>
#include <mutex>
#include <thread>
#include <vector>

#include "yc_test.h"

#if COMMON_TEST_HAS_THREADS
YC_TEST(executor, serial_fifo_order) {
  common::Executor::Options opt;
  opt.kind = common::Executor::Kind::kSerial;
  std::unique_ptr<common::Executor> ex;
  YC_EXPECT_TRUE(common::Executor::Create(opt, &ex).ok());
  std::mutex mtx;
  std::vector<int> order;
  std::atomic<bool> all_in_current{true};
  common::Executor* raw = ex.get();
  for (int i = 0; i < 3; ++i) {
    ex->Post([&mtx, &order, &all_in_current, raw, i] {
      if (!raw->IsCurrent()) all_in_current = false;
      std::lock_guard<std::mutex> lk(mtx);
      order.push_back(i);
    });
  }
  YC_EXPECT_TRUE(yc_test::wait_until([&] {
    std::lock_guard<std::mutex> lk(mtx);
    return order.size() == 3;
  }));
  std::lock_guard<std::mutex> lk(mtx);
  YC_EXPECT_EQ(order.size(), 3u);
  YC_EXPECT_EQ(order[0], 0);
  YC_EXPECT_EQ(order[1], 1);
  YC_EXPECT_EQ(order[2], 2);
  YC_EXPECT_TRUE(all_in_current.load());
}
#endif  // COMMON_TEST_HAS_THREADS

#if COMMON_TEST_HAS_THREADS
YC_TEST(executor, delayed_and_cancel_runs_cleanup) {
  common::Executor::Options opt;
  opt.kind = common::Executor::Kind::kSerial;
  std::unique_ptr<common::Executor> ex;
  YC_EXPECT_TRUE(common::Executor::Create(opt, &ex).ok());
  std::atomic<bool> ran{false};
  std::atomic<bool> cleaned{false};
  uint64_t id = 0;
  YC_EXPECT_TRUE(
      ex->PostDelayed(80, [&ran] { ran = true; }, [&cleaned] { cleaned = true; }, &id).ok());
  YC_EXPECT_TRUE(ex->Cancel(id).ok());
  std::this_thread::sleep_for(std::chrono::milliseconds(200));
  YC_EXPECT_FALSE(ran.load());
  YC_EXPECT_TRUE(cleaned.load());

  std::atomic<bool> ran2{false};
  YC_EXPECT_TRUE(ex->PostDelayed(20, [&ran2] { ran2 = true; }).ok());
  YC_EXPECT_TRUE(yc_test::wait_until([&] { return ran2.load(); }));
  YC_EXPECT_TRUE(ran2.load());
}
#endif

YC_TEST(executor, manual_run_pending_and_next_due) {
  common::Executor::Options opt;
  opt.kind = common::Executor::Kind::kManual;
  std::unique_ptr<common::Executor> ex;
  YC_EXPECT_TRUE(common::Executor::Create(opt, &ex).ok());
  std::atomic<int> executed{0};
  YC_EXPECT_TRUE(ex->Post([&executed] { executed++; }).ok());
  YC_EXPECT_TRUE(ex->Post([&executed] { executed++; }).ok());
  YC_EXPECT_EQ(ex->PendingCount(), 2);
  YC_EXPECT_EQ(executed.load(), 0);
  int ran = -1;
  YC_EXPECT_TRUE(ex->RunPending(500, &ran).ok());
  YC_EXPECT_EQ(ran, 2);
  YC_EXPECT_EQ(ex->PendingCount(), 0);
}

YC_TEST(executor, boundaries_busy_state_notfound) {
  common::Executor::Options opt;
  opt.kind = common::Executor::Kind::kManual;
  opt.max_queue = 2;
  std::unique_ptr<common::Executor> ex;
  YC_EXPECT_TRUE(common::Executor::Create(opt, &ex).ok());
  YC_EXPECT_TRUE(ex->Post(nullptr).code() == common::Errc::kInvalidArg);
  YC_EXPECT_TRUE(ex->Post([] {}).ok());
  YC_EXPECT_TRUE(ex->Post([] {}).ok());
  YC_EXPECT_TRUE(ex->Post([] {}).code() == common::Errc::kBusy);
  YC_EXPECT_TRUE(ex->Cancel(424242).code() == common::Errc::kNotFound);
  ex->Shutdown(false);
  YC_EXPECT_TRUE(ex->Post([] {}).code() == common::Errc::kState);
}

#if COMMON_TEST_HAS_THREADS
YC_TEST(executor, unsupported_without_threads_branch_is_consistent) {
  // 有线程构建下 kSerial/kPool 都可创建（自检守卫，防止分支宏写反）
  common::Executor::Options pool_opt;
  pool_opt.kind = common::Executor::Kind::kPool;
  pool_opt.threads = 2;
  std::unique_ptr<common::Executor> pool;
  YC_EXPECT_TRUE(common::Executor::Create(pool_opt, &pool).ok());
}
#else
YC_TEST(executor, thread_kinds_unsupported_without_threads) {
  common::Executor::Options serial_opt;
  serial_opt.kind = common::Executor::Kind::kSerial;
  std::unique_ptr<common::Executor> ex;
  YC_EXPECT_TRUE(common::Executor::Create(serial_opt, &ex).code() == common::Errc::kUnsupported);
}
#endif

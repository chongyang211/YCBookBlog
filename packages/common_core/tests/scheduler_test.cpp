// yc.scheduler — PeriodicTaskScheduler 倍频 / 禁用 / 时间守卫 / 统计单元测试
// 单例调度器：每个用例先 Stop + Unregister 全部任务，tick 100ms 压缩耗时
#include "scheduler/periodic_task_scheduler.h"

#include <atomic>
#include <chrono>
#include <memory>
#include <stdexcept>
#include <thread>

#include "yc_test.h"

namespace {
using Sched = sched::PeriodicTaskScheduler;
void ResetScheduler(Sched& s) {
  s.Stop();
  s.SetTickInterval(std::chrono::milliseconds(100));
  s.SetTimeSyncGuard(nullptr);
}
}  // namespace

YC_TEST(scheduler, multiplier_and_priority_mix) {
  auto& s = Sched::Instance();
  ResetScheduler(s);
  auto every = std::make_shared<std::atomic<int>>(0);
  auto third = std::make_shared<std::atomic<int>>(0);
  s.RegisterTask("t_every", 1, [every] { (*every)++; }, sched::TaskPriority::kCritical,
                 sched::TaskExecutionMode::kSync);
  s.RegisterTask("t_third", 3, [third] { (*third)++; }, sched::TaskPriority::kNormal,
                 sched::TaskExecutionMode::kSync);
  s.Start();
  std::this_thread::sleep_for(std::chrono::milliseconds(750));  // ~7 tick
  s.Stop();
  const uint64_t ticks = s.tick_count();
  YC_EXPECT_GE(ticks, 6u);
  YC_EXPECT_GE(every->load(), 6);   // 倍频 1：每 tick 都执行
  YC_EXPECT_GE(third->load(), 1);   // 倍频 3：约三分之一
  YC_EXPECT_LT(third->load(), every->load());
  s.UnregisterTask("t_every");
  s.UnregisterTask("t_third");
}

YC_TEST(scheduler, disable_stops_execution) {
  auto& s = Sched::Instance();
  ResetScheduler(s);
  auto n = std::make_shared<std::atomic<int>>(0);
  s.RegisterTask("t_disable", 1, [n] { (*n)++; }, sched::TaskPriority::kNormal,
                 sched::TaskExecutionMode::kSync);
  s.Start();
  std::this_thread::sleep_for(std::chrono::milliseconds(350));
  s.SetTaskEnabled("t_disable", false);
  const int before = n->load();
  std::this_thread::sleep_for(std::chrono::milliseconds(350));
  s.Stop();
  YC_EXPECT_GE(before, 2);
  YC_EXPECT_EQ(n->load(), before);  // 禁用后不再执行
  s.UnregisterTask("t_disable");
}

YC_TEST(scheduler, time_sync_guard_skips_sensitive_task) {
  auto& s = Sched::Instance();
  ResetScheduler(s);
  auto synced = std::make_shared<std::atomic<bool>>(false);
  s.SetTimeSyncGuard([synced] { return synced->load(); });
  auto sensitive = std::make_shared<std::atomic<int>>(0);
  auto ordinary = std::make_shared<std::atomic<int>>(0);
  s.RegisterTask("t_cert", 1, [sensitive] { (*sensitive)++; }, sched::TaskPriority::kCritical,
                 sched::TaskExecutionMode::kSync, 0, /*requires_time_synced=*/true);
  s.RegisterTask("t_metrics", 1, [ordinary] { (*ordinary)++; }, sched::TaskPriority::kNormal,
                 sched::TaskExecutionMode::kSync);
  s.Start();
  std::this_thread::sleep_for(std::chrono::milliseconds(350));
  YC_EXPECT_EQ(sensitive->load(), 0);  // 未同步 → 敏感任务全程跳过
  YC_EXPECT_GE(ordinary->load(), 2);   // 普通任务不受影响
  synced->store(true);
  YC_EXPECT_TRUE(yc_test::wait_until([&] { return sensitive->load() >= 1; }, 2000));
  s.Stop();
  s.UnregisterTask("t_cert");
  s.UnregisterTask("t_metrics");
}

YC_TEST(scheduler, stats_count_failures) {
  auto& s = Sched::Instance();
  ResetScheduler(s);
  s.RegisterTask(
      "t_flaky", 1, [] { throw std::runtime_error("simulated"); }, sched::TaskPriority::kNormal,
      sched::TaskExecutionMode::kSync);
  s.Start();
  std::this_thread::sleep_for(std::chrono::milliseconds(350));
  s.Stop();
  const auto st = s.GetStats("t_flaky");
  YC_EXPECT_EQ(st.executions, 0u);  // 抛异常不计成功
  YC_EXPECT_GE(st.failures, 2u);    // 记为失败且不拖垮调度器
  s.UnregisterTask("t_flaky");
}

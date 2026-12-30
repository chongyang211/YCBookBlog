// yc.job_scheduler — 定时任务单元测试（无线程构建只验证 kUnsupported）
#include "scheduler/job_scheduler.h"

#include <atomic>
#include <chrono>
#include <memory>
#include <thread>

#include "yc_test.h"

#if !COMMON_TEST_HAS_THREADS
YC_TEST(job_scheduler, create_unsupported_without_threads) {
  std::unique_ptr<common::JobScheduler> s;
  YC_EXPECT_TRUE(common::JobScheduler::Create(&s).code() == common::Errc::kUnsupported);
}
#else

YC_TEST(job_scheduler, invalid_spec_rejected) {
  std::unique_ptr<common::JobScheduler> sched;
  YC_ASSERT_TRUE(common::JobScheduler::Create(&sched).ok());
  common::JobScheduler::JobSpec bad;  // fn 为空
  YC_EXPECT_TRUE(sched->Add(bad).code() == common::Errc::kInvalidArg);
}

YC_TEST(job_scheduler, one_shot_runs_then_auto_removes) {
  std::unique_ptr<common::JobScheduler> sched;
  YC_ASSERT_TRUE(common::JobScheduler::Create(&sched).ok());
  std::atomic<bool> ran{false};
  common::JobScheduler::JobSpec once;
  once.interval_ms = 0;
  once.delay_ms = 40;
  once.fn = [&ran] { ran = true; };
  uint64_t id = 0;
  YC_EXPECT_TRUE(sched->Add(once, &id).ok());
  YC_EXPECT_EQ(sched->JobCount(), 1);
  YC_EXPECT_TRUE(yc_test::wait_until([&] { return ran.load(); }, 2000));
  YC_EXPECT_TRUE(ran.load());
  YC_EXPECT_EQ(sched->JobCount(), 0);  // 一次性任务执行后自动移除
}

YC_TEST(job_scheduler, periodic_stats_trigger_pause_remove) {
  std::unique_ptr<common::JobScheduler> sched;
  YC_ASSERT_TRUE(common::JobScheduler::Create(&sched).ok());
  std::atomic<uint64_t> runs{0};
  common::JobScheduler::JobSpec tick;
  tick.interval_ms = 40;
  tick.fn = [&runs] { runs++; };
  uint64_t id = 0;
  YC_EXPECT_TRUE(sched->Add(tick, &id).ok());

  YC_EXPECT_TRUE(yc_test::wait_until([&] { return runs.load() >= 3; }, 2000));
  common::JobScheduler::JobStats st;
  YC_EXPECT_TRUE(sched->GetStats(id, &st).ok());
  YC_EXPECT_EQ(st.runs, runs.load());
  YC_EXPECT_EQ(st.failures, 0u);
  YC_EXPECT_TRUE(st.enabled);
  YC_EXPECT_GE(st.next_due_in_ms, 0);
  YC_EXPECT_GE(st.max_ms, static_cast<int64_t>(0));
  YC_EXPECT_GE(st.total_ms, st.last_ms);

  // Trigger：立即执行一次，runs 增长
  const uint64_t before = st.runs;
  YC_EXPECT_TRUE(sched->Trigger(id).ok());
  YC_EXPECT_TRUE(yc_test::wait_until([&] {
    common::JobScheduler::JobStats now;
    return sched->GetStats(id, &now).ok() && now.runs > before;
  }, 2000));

  // 暂停后不再执行
  YC_EXPECT_TRUE(sched->SetEnabled(id, false).ok());
  std::this_thread::sleep_for(std::chrono::milliseconds(60));
  const uint64_t paused = runs.load();
  std::this_thread::sleep_for(std::chrono::milliseconds(200));
  YC_EXPECT_EQ(runs.load(), paused);
  common::JobScheduler::JobStats paused_stats;
  YC_EXPECT_TRUE(sched->GetStats(id, &paused_stats).ok());
  YC_EXPECT_FALSE(paused_stats.enabled);
  YC_EXPECT_EQ(paused_stats.next_due_in_ms, -1);

  // Remove 后不可再查；不存在返回 kNotFound
  YC_EXPECT_TRUE(sched->Remove(id).ok());
  YC_EXPECT_TRUE(sched->Remove(id).code() == common::Errc::kNotFound);
  YC_EXPECT_TRUE(sched->GetStats(id, &st).code() == common::Errc::kNotFound);
  YC_EXPECT_TRUE(sched->Remove(424242).code() == common::Errc::kNotFound);
}
#endif

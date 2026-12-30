// common::JobScheduler — 周期 / 一次性定时任务使用示例（可直接运行）
//
// 演示：一次性任务到期自动执行并移除、周期任务与 GetStats 统计、
//       Trigger 立即触发、SetEnabled 暂停、Remove 移除、非法 spec 的边界返回值
// 编译运行（在 common_core 目录下）：
//   cmake --preset min && cmake --build --preset min
//   ./build/min/examples/common_example_job_scheduler

#include "scheduler/job_scheduler.h"

#include <atomic>
#include <chrono>
#include <iostream>
#include <memory>
#include <thread>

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
    using common::JobScheduler;

    std::unique_ptr<JobScheduler> sched;
    CHECK(JobScheduler::Create(&sched).ok());

    // -----------------------------------------------------------------------
    // 1. 非法 spec：fn 为空返回 kInvalidArg
    // -----------------------------------------------------------------------
    std::cout << "=== 1. 非法 spec ===\n";
    JobScheduler::JobSpec bad;  // fn 为空
    CHECK(sched->Add(bad).code() == Errc::kInvalidArg);

    // -----------------------------------------------------------------------
    // 2. 一次性任务：delay 后执行一次，随后自动移除
    // -----------------------------------------------------------------------
    std::cout << "=== 2. 一次性任务 ===\n";
    std::atomic<bool> once_ran{false};
    JobScheduler::JobSpec once;
    once.name = "once";
    once.interval_ms = 0;   // 0 表示一次性
    once.delay_ms = 60;     // 60ms 后执行（一次性必须显式给 delay）
    once.fn = [&once_ran] { once_ran = true; };
    uint64_t once_id = 0;
    CHECK(sched->Add(once, &once_id).ok());

    // -----------------------------------------------------------------------
    // 3. 周期任务：40ms 一轮，跑一会儿后看 GetStats 统计
    // -----------------------------------------------------------------------
    std::cout << "=== 3. 周期任务与统计 ===\n";
    std::atomic<uint64_t> runs{0};
    JobScheduler::JobSpec tick;
    tick.name = "tick";
    tick.interval_ms = 40;  // delay_ms 缺省 -1：首次延迟等于 interval
    tick.fn = [&runs] { runs++; };
    uint64_t tick_id = 0;
    CHECK(sched->Add(tick, &tick_id).ok());
    CHECK(sched->JobCount() == 2);

    std::this_thread::sleep_for(std::chrono::milliseconds(300));
    CHECK(once_ran.load());            // 一次性任务已执行
    CHECK(sched->JobCount() == 1);     // 且已自动移除
    CHECK(runs.load() >= 3);           // 300ms / 40ms 至少跑 3 轮

    JobScheduler::JobStats st;
    CHECK(sched->GetStats(tick_id, &st).ok());
    CHECK(st.runs == runs.load());     // 统计与业务侧计数一致
    CHECK(st.failures == 0);
    CHECK(st.enabled);
    CHECK(st.next_due_in_ms >= 0);     // 距下次执行的毫秒数
    CHECK(st.max_ms >= 0);             // 已有执行记录
    CHECK(st.total_ms >= st.last_ms);  // 累计不小于最近一次

    // -----------------------------------------------------------------------
    // 4. Trigger：立即执行一次，不影响原有排期
    // -----------------------------------------------------------------------
    std::cout << "=== 4. 立即触发 ===\n";
    const uint64_t before = st.runs;
    CHECK(sched->Trigger(tick_id).ok());
    bool triggered = false;
    for (int i = 0; i < 50 && !triggered; ++i) {  // 最多等 500ms
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
        JobScheduler::JobStats now;
        sched->GetStats(tick_id, &now);
        triggered = now.runs > before;
    }
    CHECK(triggered);

    // -----------------------------------------------------------------------
    // 5. SetEnabled(false)：暂停后不再执行
    // -----------------------------------------------------------------------
    std::cout << "=== 5. 暂停与恢复 ===\n";
    CHECK(sched->SetEnabled(tick_id, false).ok());
    std::this_thread::sleep_for(std::chrono::milliseconds(50));  // 等在途的一次结束
    const uint64_t paused_runs = runs.load();
    std::this_thread::sleep_for(std::chrono::milliseconds(200));
    CHECK(runs.load() == paused_runs);  // 200ms 内没有新增
    JobScheduler::JobStats paused;
    CHECK(sched->GetStats(tick_id, &paused).ok());
    CHECK(!paused.enabled);
    CHECK(paused.next_due_in_ms == -1);  // 已暂停为 -1

    // -----------------------------------------------------------------------
    // 6. Remove：移除后统计不可再取；不存在的任务返回 kNotFound
    // -----------------------------------------------------------------------
    std::cout << "=== 6. 移除任务 ===\n";
    CHECK(sched->Remove(tick_id).ok());
    CHECK(sched->Remove(tick_id).code() == Errc::kNotFound);
    CHECK(sched->GetStats(tick_id, &st).code() == Errc::kNotFound);
    CHECK(sched->JobCount() == 0);
    CHECK(sched->Remove(424242).code() == Errc::kNotFound);

    std::cout << "########## common::job_scheduler 示例 "
              << (failed == 0 ? "ALL PASS" : "FAILED") << " ##########\n";
    return failed == 0 ? 0 : 1;
}

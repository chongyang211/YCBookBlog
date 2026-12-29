// common::scheduler — 周期任务调度器使用示例（可直接运行）
//
// 通用周期任务调度器：一个基准 tick 驱动所有任务（详见 scheduler/README.md）
//   思路：1 个心跳线程 + 每任务 frequency_multiplier 取模触发 → 线程数与任务数无关
//   sched::PeriodicTaskScheduler::Instance()
//     .RegisterTask(name, multiplier, func, priority, mode, offset, need_time_sync)
//     .SetTaskEnabled / SetTaskMultiplier  动态管理（禁用/改频率）
//     .SetTimeSyncGuard(fn)                注入时间守卫（未同步则跳过敏感任务）
//     .GetStats(name)                      执行次数 / 失败次数 / 耗时
//
// 编译运行（在 common 目录下）：
//   cmake -S . -B build -DCMAKE_BUILD_TYPE=Release && cmake --build build -j
//   ./build/examples/common_example_scheduler
//
// ⚠️ 任务 lambda 捕获的对象必须活到"注销之后"（用 shared_ptr，勿捕局部变量引用）

#include "scheduler/periodic_task_scheduler.h"

#include <atomic>
#include <chrono>
#include <iostream>
#include <memory>
#include <mutex>
#include <stdexcept>
#include <thread>

// 极简线程安全日志
struct Logger {
    static std::mutex& mtx() {
        static std::mutex m;
        return m;
    }

    template <typename... Args>
    static void info(Args&&... args) {
        std::lock_guard<std::mutex> lock(mtx());
        std::cout << "[" << std::this_thread::get_id() << "] ";
        (std::cout << ... << std::forward<Args>(args));
        std::cout << "\n";
    }
};

int sched_failed = 0;
#define SCHED_CHECK(cond)                                                            \
    do {                                                                             \
        if (cond) {                                                                  \
            Logger::info("  [PASS] ", #cond);                                        \
        } else {                                                                     \
            Logger::info("  [FAIL] ", #cond, "  (line ", __LINE__, ")");             \
            sched_failed++;                                                          \
        }                                                                            \
    } while (0)

// 1. 注册任务 + 倍频触发 + 优先级排序 + 错峰
//
// ⚠️ 关键坑：任务 lambda 捕获的对象，生命周期必须长于"任务注册期"。
//    如果捕获函数局部变量的引用（如 std::atomic<int>&），函数返回后引用悬垂，
//    下一个场景再 Start() 就会踩到已销毁的对象（崩溃）。
//    这里统一用 shared_ptr 持有计数器，并在场景结束注销任务（双保险）。
void demo_sched_basic() {
    Logger::info("=== 调度 1. 注册任务 / 倍频触发 / 优先级 / 错峰 ===");

    auto& s = sched::PeriodicTaskScheduler::Instance();
    s.SetTickInterval(std::chrono::milliseconds(200));  // 演示加速：tick = 200ms
    s.SetWorkerCount(2);

    auto critical = std::make_shared<std::atomic<int>>(0);
    auto normal   = std::make_shared<std::atomic<int>>(0);
    auto low      = std::make_shared<std::atomic<int>>(0);

    // 每 tick 都执行，同步模式（短任务），优先级最高
    s.RegisterTask("heartbeat", 1, [critical] { (*critical)++; },
                   sched::TaskPriority::kCritical, sched::TaskExecutionMode::kSync);
    // 每 2 个 tick 执行一次，异步模式
    s.RegisterTask("log_upload", 2, [normal] { (*normal)++; },
                   sched::TaskPriority::kNormal, sched::TaskExecutionMode::kAsync);
    // 每 3 个 tick 执行一次，且前 1 个 tick 跳过（错峰）
    s.RegisterTask("firmware_check", 3, [low] { (*low)++; },
                   sched::TaskPriority::kLow, sched::TaskExecutionMode::kAsync,
                   /*initial_offset=*/1);

    s.Start();
    std::this_thread::sleep_for(std::chrono::milliseconds(2100));  // 约 10 个 tick
    s.Stop();

    uint64_t ticks = s.tick_count();
    Logger::info("  已发生 tick = ", ticks, "，heartbeat=", critical->load(),
                 " log_upload=", normal->load(), " firmware_check=", low->load());

    SCHED_CHECK(ticks >= 9);                       // 心跳累计
    SCHED_CHECK(critical->load() >= 9);            // 倍频 1：每 tick 都执行
    SCHED_CHECK(normal->load() >= 4);              // 倍频 2：约一半
    SCHED_CHECK(low->load() >= 2 && low->load() <= 4);  // 倍频 3 + 错峰 1 tick
    SCHED_CHECK(normal->load() < critical->load());  // 倍频越高执行越少

    s.UnregisterTask("heartbeat");
    s.UnregisterTask("log_upload");
    s.UnregisterTask("firmware_check");
}

// 2. 动态管理：改频率、禁用/启用、注销
void demo_sched_dynamic() {
    Logger::info("=== 调度 2. 动态改频率 / 禁用 / 注销 ===");

    auto& s = sched::PeriodicTaskScheduler::Instance();
    s.SetTickInterval(std::chrono::milliseconds(200));

    auto n = std::make_shared<std::atomic<int>>(0);
    s.RegisterTask("report", 1, [n] { (*n)++; }, sched::TaskPriority::kNormal,
                   sched::TaskExecutionMode::kSync);

    s.Start();
    std::this_thread::sleep_for(std::chrono::milliseconds(650));  // ~3 tick
    int before_disable = n->load();

    s.SetTaskEnabled("report", false);                            // 禁用
    std::this_thread::sleep_for(std::chrono::milliseconds(650));
    int after_disable = n->load();
    Logger::info("  禁用前执行=", before_disable, "，禁用后执行=", after_disable);
    SCHED_CHECK(before_disable >= 2);
    SCHED_CHECK(after_disable == before_disable);                 // 禁用后不再执行

    s.SetTaskEnabled("report", true);                             // 重新启用
    std::this_thread::sleep_for(std::chrono::milliseconds(450));
    SCHED_CHECK(n->load() > after_disable);                       // 恢复执行

    s.SetTaskMultiplier("report", 5);                             // 频率调低（每 5 tick）
    int before_slow = n->load();
    std::this_thread::sleep_for(std::chrono::milliseconds(650));
    SCHED_CHECK(n->load() - before_slow <= 2);                    // 明显变慢

    s.Stop();
    s.UnregisterTask("report");
}

// 3. 时间同步守卫：时间未同步时跳过敏感任务（可注入 = 可测试）
void demo_sched_time_guard() {
    Logger::info("=== 调度 3. 时间同步守卫（TimeSyncGuard 注入）===");

    auto& s = sched::PeriodicTaskScheduler::Instance();
    s.SetTickInterval(std::chrono::milliseconds(200));

    auto sensitive = std::make_shared<std::atomic<int>>(0);
    auto ordinary  = std::make_shared<std::atomic<int>>(0);
    auto time_synced = std::make_shared<std::atomic<bool>>(false);
    s.SetTimeSyncGuard([time_synced] { return time_synced->load(); });  // 模拟"时间未同步"

    s.RegisterTask("cert_refresh", 1, [sensitive] { (*sensitive)++; },
                   sched::TaskPriority::kCritical, sched::TaskExecutionMode::kSync,
                   0, /*requires_time_synced=*/true);
    s.RegisterTask("metrics", 1, [ordinary] { (*ordinary)++; },
                   sched::TaskPriority::kNormal, sched::TaskExecutionMode::kSync,
                   0, /*requires_time_synced=*/false);

    s.Start();
    std::this_thread::sleep_for(std::chrono::milliseconds(650));
    SCHED_CHECK(sensitive->load() == 0);      // 时间未同步 → 敏感任务全程跳过
    SCHED_CHECK(ordinary->load() >= 2);       // 普通任务不受影响

    time_synced->store(true);                  // 时间恢复同步
    std::this_thread::sleep_for(std::chrono::milliseconds(650));
    Logger::info("  时间同步后 cert_refresh 执行=", sensitive->load(), " 次");
    SCHED_CHECK(sensitive->load() >= 2);      // 恢复后开始执行

    s.Stop();
    s.UnregisterTask("cert_refresh");
    s.UnregisterTask("metrics");
}

// 4. 统计：执行次数 / 失败次数 / 耗时
void demo_sched_stats() {
    Logger::info("=== 调度 4. 任务统计（次数 / 失败 / 耗时）===");

    auto& s = sched::PeriodicTaskScheduler::Instance();
    s.SetTickInterval(std::chrono::milliseconds(200));

    s.RegisterTask("flaky_job", 1,
                   [] {
                       std::this_thread::sleep_for(std::chrono::milliseconds(10));
                       throw std::runtime_error("simulated failure");
                   },
                   sched::TaskPriority::kNormal, sched::TaskExecutionMode::kSync);

    s.Start();
    std::this_thread::sleep_for(std::chrono::milliseconds(650));
    s.Stop();

    auto st = s.GetStats("flaky_job");
    Logger::info("  flaky_job: 成功=", st.executions, " 失败=", st.failures,
                 " 总耗时=", st.total_ms, "ms 最大=", st.max_ms, "ms 最小=", st.min_ms, "ms");
    SCHED_CHECK(st.executions == 0);       // 抛异常的任务不计成功
    SCHED_CHECK(st.failures >= 2);         // 记为失败（不会拖垮调度器）
    SCHED_CHECK(st.max_ms >= 10);          // 耗时统计到

    s.UnregisterTask("flaky_job");
}

int main() {
    Logger::info("########## common::scheduler 用法示例 开始 ##########");
    demo_sched_basic();
    demo_sched_dynamic();
    demo_sched_time_guard();
    demo_sched_stats();
    Logger::info("########## common::scheduler 用法示例 ",
                 (sched_failed == 0 ? "ALL PASS" : "FAILED"), " ##########");
    return sched_failed == 0 ? 0 : 1;
}

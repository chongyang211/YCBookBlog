// common::Executor — 任务执行器使用示例（可直接运行）
//
// 演示：kSerial 严格 FIFO、延时任务与取消（cleanup 兜底）、kManual 宿主驱动、
//       空任务 / 队满 / 已关停的边界返回值
// 编译运行（在 common_core 目录下）：
//   cmake --preset min && cmake --build --preset min
//   ./build/min/examples/common_example_executor

#include "executor/executor.h"

#include <atomic>
#include <chrono>
#include <future>
#include <iostream>
#include <memory>
#include <mutex>
#include <thread>
#include <vector>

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
    using common::Executor;

    // -----------------------------------------------------------------------
    // 1. kSerial：同一执行器上的任务严格按投递顺序执行（免锁单线程模型）
    // -----------------------------------------------------------------------
    std::cout << "=== 1. kSerial 串行 FIFO ===\n";
    Executor::Options serial_opt;
    serial_opt.kind = Executor::Kind::kSerial;
    serial_opt.name = "demo-serial";
    std::unique_ptr<Executor> serial;
    CHECK(Executor::Create(serial_opt, &serial).ok());

    std::mutex order_mtx;
    std::vector<int> order;
    std::atomic<bool> all_in_current{true};
    std::promise<void> serial_done;
    for (int i = 0; i < 3; ++i) {
        serial->Post([&order, &order_mtx, &all_in_current, &serial, i] {
            if (!serial->IsCurrent()) all_in_current = false;  // 任务应跑在执行器线程上
            std::lock_guard<std::mutex> lk(order_mtx);
            order.push_back(i);
        });
    }
    serial->Post([&serial_done] { serial_done.set_value(); });
    CHECK(serial_done.get_future().wait_for(std::chrono::seconds(2)) == std::future_status::ready);
    {
        std::lock_guard<std::mutex> lk(order_mtx);
        CHECK(order.size() == 3 && order[0] == 0 && order[1] == 1 && order[2] == 2);
    }
    CHECK(all_in_current.load());

    // -----------------------------------------------------------------------
    // 2. 延时任务与取消：被取消的任务不执行，改为调用 cleanup
    // -----------------------------------------------------------------------
    std::cout << "=== 2. 延时与取消 ===\n";
    std::atomic<bool> cancelled_ran{false};
    std::atomic<bool> cancelled_cleaned{false};
    uint64_t task_id = 0;
    serial->PostDelayed(80, [&cancelled_ran] { cancelled_ran = true; },
                        [&cancelled_cleaned] { cancelled_cleaned = true; }, &task_id);
    CHECK(serial->Cancel(task_id).ok());
    std::this_thread::sleep_for(std::chrono::milliseconds(200));
    CHECK(!cancelled_ran.load());
    CHECK(cancelled_cleaned.load());  // 未执行的任务以 cleanup 收尾

    // 未取消的延时任务到期后正常执行
    std::promise<void> delayed_done;
    serial->PostDelayed(30, [&delayed_done] { delayed_done.set_value(); });
    CHECK(delayed_done.get_future().wait_for(std::chrono::seconds(2)) == std::future_status::ready);

    // -----------------------------------------------------------------------
    // 3. kManual：没有后台线程，宿主在自己的主循环里 RunPending 驱动
    // -----------------------------------------------------------------------
    std::cout << "=== 3. kManual 宿主驱动 ===\n";
    Executor::Options manual_opt;
    manual_opt.kind = Executor::Kind::kManual;
    manual_opt.max_queue = 2;  // 顺带用于第 4 节的队满边界
    std::unique_ptr<Executor> manual;
    CHECK(Executor::Create(manual_opt, &manual).ok());

    std::atomic<int> executed{0};
    manual->Post([&executed] { executed++; });
    manual->Post([&executed] { executed++; });
    CHECK(manual->PendingCount() == 2);  // 只排队，不执行
    CHECK(executed.load() == 0);
    int ran = -1;
    CHECK(manual->RunPending(500, &ran).ok());
    CHECK(ran == 2);
    CHECK(manual->PendingCount() == 0);
    CHECK(executed.load() == 2);

    // 未到期的延时任务：NextDueMs > 0，RunPending 不执行它
    std::atomic<bool> late_ran{false};
    uint64_t late_id = 0;
    manual->PostDelayed(60, [&late_ran] { late_ran = true; }, nullptr, &late_id);
    CHECK(manual->NextDueMs() > 0);
    ran = -1;
    manual->RunPending(100, &ran);
    CHECK(ran == 0);
    CHECK(!late_ran.load());
    std::this_thread::sleep_for(std::chrono::milliseconds(120));
    CHECK(manual->NextDueMs() == 0);  // 到期
    ran = -1;
    manual->RunPending(100, &ran);
    CHECK(ran == 1);
    CHECK(late_ran.load());

    // -----------------------------------------------------------------------
    // 4. 边界：空任务 kInvalidArg、队满 kBusy、未知任务 kNotFound、关停后 kState
    // -----------------------------------------------------------------------
    std::cout << "=== 4. 边界返回值 ===\n";
    CHECK(manual->Post(nullptr).code() == common::Errc::kInvalidArg);
    manual->Post([] {});  // max_queue=2：占满队列
    manual->Post([] {});
    CHECK(manual->Post([] {}).code() == common::Errc::kBusy);
    CHECK(manual->Cancel(424242).code() == common::Errc::kNotFound);
    manual->Shutdown(/*drain=*/false);  // 未执行的任务以 cleanup 收尾
    CHECK(manual->Post([] {}).code() == common::Errc::kState);

    // serial 析构 = Shutdown(true)：先执行完已到期的任务再退出
    serial.reset();
    manual.reset();

    std::cout << "########## common::executor 示例 " << (failed == 0 ? "ALL PASS" : "FAILED")
              << " ##########\n";
    return failed == 0 ? 0 : 1;
}

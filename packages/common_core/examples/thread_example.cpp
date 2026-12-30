// common::thread — 通用线程设施库使用示例（可直接运行）
//
// 核心模型：每个 Thread 内部有一个「任务队列」，Post() 把任务塞进队列，
// 线程主循环（RunCtx）不断取出并执行。于是：
//   - 投递到「同一个线程」的任务天然串行执行（FIFO），不需要加锁；
//   - 投递到「不同线程」的任务并行执行（各自跑各自的队列）。
//
// 编译运行（在 common 目录下）：
//   cmake -S . -B build -DCMAKE_BUILD_TYPE=Release && cmake --build build -j
//   ./build/examples/common_example_thread
//
// 主要 API 一览：
//   ThreadManager::IotThread()/NetworkThread()/...  -> 取全局命名线程
//   Thread::Post(callable)                    -> 把任务投递到该线程
//   Thread::GetName()/Name()/Id()             -> 线程标识
//   this_thread::Handle()                     -> 在任务内部拿到"当前线程"
//   this_thread::Post(callable)               -> 把任务排到当前线程队列尾部
//   ThreadManager::Pool()->Post(callable)          -> 投递任务到线程池（多工人线程并行）
//   ThreadManager::CreateThread(name)              -> 动态创建线程（调用方持有）
//   ThreadManager::CreateExtensibleThread(name)    -> 可扩展线程（支持任务后回调）
//   ExtensibleThread::SetPluginCtxHandler(fn) -> 设置"每执行完一个任务"的回调

#include "thread/thread_manager.h"

#include <atomic>
#include <chrono>
#include <future>
#include <iostream>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <utility>

// 极简线程安全日志
struct Logger {
    static std::mutex& mtx() {
        static std::mutex m;
        return m;
    }

    template <typename... Args>
    static void info(Args&&... args) {
        std::lock_guard<std::mutex> lock(mtx());          // 整行原子输出
        std::cout << "[" << std::this_thread::get_id() << "] ";
        (std::cout << ... << std::forward<Args>(args));   // C++17 折叠表达式
        std::cout << "\n";
    }
};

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

// 工具：把任务投递到 target（Thread 或 ThreadPool 均可），阻塞等待其完成并取回返回值。
// 原理：用 packaged_task 把"返回值回传"这件事故化，future.get() 负责等待。
template <typename Target, typename Func>
auto PostAndWait(Target* target, Func&& func) {
    using R = std::invoke_result_t<Func&>;
    auto task = std::make_shared<std::packaged_task<R()>>(std::forward<Func>(func));
    auto fut  = task->get_future();
    target->Post([task]() { (*task)(); });   // 任务体：执行 packaged_task
    return fut.get();                        // 阻塞直到目标线程执行完（异常也会在此重抛）
}

// ---------------------------------------------------------------------------
// 1. 全局命名线程：ThreadManager::XxxThread()->Post()
// ---------------------------------------------------------------------------
void demo_global_threads() {
    Logger::info("=== 1. 全局命名线程 ===");

    // 取到线程对象后可以查看它的名字和 id
    facility::Thread* iot = facility::ThreadManager::IotThread();
    Logger::info("Iot 线程: name=", iot->GetName(), ", id=", iot->Id());

    // 1.1 不同线程并行工作：任务最终在各自所属的线程上执行
    facility::ThreadManager::NetworkThread()->Post([]() {
        Logger::info("[network] 收到网络包，当前线程 = ", facility::this_thread::Handle()->Name());
    });
    facility::ThreadManager::HeartBeatThread()->Post([]() {
        Logger::info("[heartbeat] 发送心跳，当前线程 = ", facility::this_thread::Handle()->Name());
    });
    facility::ThreadManager::OtaInstallThread()->Post([]() {
        Logger::info("[ota_install] 开始安装固件，当前线程 = ", facility::this_thread::Handle()->Name());
    });

    // 1.2 同一线程串行：投递到 Iot 的 5 个任务严格按 FIFO 依次执行，
    //     所以这里不用任何锁，也不会有数据竞争（顺序一定是 1..5）
    for (int i = 1; i <= 5; ++i) {
        facility::ThreadManager::IotThread()->Post([i]() {
            Logger::info("[iot] 第 ", i, " 个任务");
        });
    }

    // 1.3 需要结果就用 PostAndWait：它等任务跑完并把返回值带回来
    int sum = PostAndWait(iot, []() {
        int s = 0;
        for (int i = 1; i <= 100; ++i) s += i;
        return s;
    });
    Logger::info("Iot 线程上计算 1+2+...+100 = ", sum);
    CHECK(sum == 5050);
}

// ---------------------------------------------------------------------------
// 2. this_thread：任务内部再投递任务（把后续动作排回当前线程）
// ---------------------------------------------------------------------------
void demo_this_thread() {
    Logger::info("=== 2. this_thread（当前线程上下文）===");

    auto              done = std::make_shared<std::promise<void>>();
    std::future<void> fut  = done->get_future();

    facility::ThreadManager::IotThread()->Post([done]() {
        Logger::info("[iot] 任务 A 开始，当前线程 = ", facility::this_thread::Handle()->Name());
        // 把任务 B 排到"当前线程"队列的尾部，等 A 结束后由同一个线程执行。
        // 这种写法常用于：把耗时的后续步骤拆开，避免长时间占住队列。
        facility::this_thread::Post([done]() {
            Logger::info("[iot] 任务 B（在 A 内排队，同一线程串行执行）");
            done->set_value();
        });
        Logger::info("[iot] 任务 A 结束（B 紧随其后）");
    });

    // 等 A、B 都执行完（最多等 2 秒，防止队列异常时示例卡死）
    CHECK(fut.wait_for(std::chrono::seconds(2)) == std::future_status::ready);
}

// ---------------------------------------------------------------------------
// 3. 线程池：ThreadManager::Pool()，多个工人线程并发消费同一个队列
// ---------------------------------------------------------------------------
void demo_thread_pool() {
    Logger::info("=== 3. 线程池 ===");

    facility::ThreadPool* pool = facility::ThreadManager::Pool();
    Logger::info("线程池工人线程数 = ", facility::ThreadPool::kInitalThreadsNum);

    const int         n       = 8;
    auto              pending = std::make_shared<std::atomic<int>>(n);
    auto              done    = std::make_shared<std::promise<void>>();
    std::future<void> fut     = done->get_future();

    // Post：投递无返回值的任务，8 个任务会被多个工人线程并发消费
    for (int i = 0; i < n; ++i) {
        pool->Post([i, pending, done]() {
            Logger::info("[pool] 任务 ", i, " 由线程 ", std::this_thread::get_id(), " 执行");
            std::this_thread::sleep_for(std::chrono::milliseconds(30));  // 模拟耗时
            if (pending->fetch_sub(1) == 1) done->set_value();           // 最后一个任务唤醒主线程
        });
    }
    // 等 8 个任务全部完成（最多等 5 秒）
    CHECK(fut.wait_for(std::chrono::seconds(5)) == std::future_status::ready);
    CHECK(pending->load() == 0);
    Logger::info("[pool] 8 个任务全部完成");
}

// ---------------------------------------------------------------------------
// 4. 动态创建线程：ThreadManager::CreateThread(name)
// ---------------------------------------------------------------------------
void demo_dynamic_thread() {
    Logger::info("=== 4. 动态创建线程 ===");

    // CreateThread 返回裸指针，所有权归调用方 —— 用 unique_ptr 托管，
    // 析构时会自动 Stop() + join()，不会泄漏。
    std::unique_ptr<facility::Thread> thr(facility::ThreadManager::CreateThread("worker"));
    Logger::info("已创建线程 name=", thr->GetName(), ", id=", thr->Id());

    thr->Post([]() { Logger::info("[worker] 任务 1"); });
    thr->Post([]() { Logger::info("[worker] 任务 2"); });

    int r = PostAndWait(thr.get(), []() { return 6 * 7; });
    Logger::info("[worker] 返回结果 = ", r);
    CHECK(r == 42);
}

// ---------------------------------------------------------------------------
// 5. 可扩展线程：ExtensibleThread + SetPluginCtxHandler
//    每执行完一个任务，框架回调 handler —— 适合做插件轮询 / 事件循环
// ---------------------------------------------------------------------------
void demo_extensible_thread() {
    Logger::info("=== 5. 可扩展线程（插件回调）===");

    // 注意：ExtensibleThread 的析构函数是 protected，所以要用基类指针 Thread*
    // 托管（Thread 是虚析构），才能被 unique_ptr 正确释放。
    facility::ExtensibleThread* ext = facility::ThreadManager::CreateExtensibleThread("plugin");
    std::unique_ptr<facility::Thread> thr(ext);
    auto ticks = std::make_shared<std::atomic<int>>(0);

    auto              done = std::make_shared<std::promise<void>>();
    std::future<void> fut  = done->get_future();

    ext->SetPluginCtxHandler([ticks, done]() {
        int n = ticks->fetch_add(1) + 1;
        Logger::info("[plugin] 任务后回调，tick=", n,
                     "，当前线程 = ", facility::this_thread::Handle()->Name());
        if (n == 3) done->set_value();
    });

    for (int i = 1; i <= 3; ++i) {
        ext->Post([i]() { Logger::info("[plugin] 执行业务任务 ", i); });
    }

    // 等 3 个任务 + 3 次回调执行完（最多等 5 秒）
    CHECK(fut.wait_for(std::chrono::seconds(5)) == std::future_status::ready);
    CHECK(ticks->load() == 3);
    Logger::info("[plugin] 演示结束");
}

int main() {
    Logger::info("########## common::thread 用法示例 开始 ##########");
    demo_global_threads();
    demo_this_thread();
    demo_thread_pool();
    demo_dynamic_thread();
    demo_extensible_thread();
    Logger::info("########## common::thread 用法示例 结束 ##########");
    std::cout << "########## common::thread 示例 " << (failed == 0 ? "ALL PASS" : "FAILED")
              << " ##########\n";
    return failed == 0 ? 0 : 1;
}

// ============================================================================
// 来源文档: packages/website/09.CodeX/02.Cpp入门到精通/01.入门教程/15.线程和锁.md
// 章节标题: 第 15 章 C++ 线程和锁
// 编译命令: clang++ -std=c++20 -Wall ch15_threads_and_locks.cpp -o ch15
// 用法说明:
//   ./ch15        进交互菜单（输入案例编号/序号运行，a 全量运行，q 退出）
//   ./ch15 15.2   直接跑指定案例（支持 id 前缀匹配，如 15.2 命中 15.2.2）
//
// 说明：本文档为《15.线程和锁.md》的配套可调试案例合集，每个案例对应文档
// 一个小节，函数编号与文档小节号一致。为满足"单文件可运行、全量运行 < 30 秒、
// 不崩溃不挂死"的要求，部分案例做了安全化改造（详见各案例注释）：
//   - 死锁 / 数据竞争等"故意写错"的教学示例：注释掉危险写法 + 打印解释，
//     或改用受控方式（std::lock 正解、atomic 对比）安全呈现；
//   - 所有线程必须 join（detach 案例用 promise 确认后台线程跑完再退出）；
//   - 文档中秒级 sleep 改为毫秒级（保留语义，避免全量运行超时）。
// ============================================================================

#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstdlib>
#include <functional>
#include <future>
#include <iostream>
#include <map>
#include <mutex>
#include <queue>
#include <shared_mutex>
#include <sstream>
#include <string>
#include <thread>
#include <vector>

// ----------------------------------------------------------------------------
// 文件级共享辅助（仅本文件可见，命名加 ch15 前缀，案例之间不互相调用）
// ----------------------------------------------------------------------------

// 15.2.8 综合案例的"运行多线程测试"辅助（文档原文为模板函数 runTest，
// 模板不能定义在函数内部，故提升到文件作用域并加前缀）
template <typename Func>
static void ch15RunTest(const std::string& name, Func func, int threadCount,
                        int perThread) {
    std::vector<std::thread> threads;
    auto start = std::chrono::high_resolution_clock::now();
    for (int i = 0; i < threadCount; i++) {
        threads.emplace_back(func, perThread);
    }
    for (auto& t : threads) {
        t.join();
    }
    auto end = std::chrono::high_resolution_clock::now();
    // 注：文档原文把毫秒数打印成 "us"，此处按实际单位打印为 ms
    auto duration =
        std::chrono::duration_cast<std::chrono::milliseconds>(end - start)
            .count();
    std::cout << name << " 耗时: " << duration << "ms" << std::endl;
}

// 15.4.5 综合案例的线程安全消息队列（文档原文为模板类 MessageQueue，
// 模板类不能定义在函数内部，故提升到文件作用域并加前缀）
template <typename T>
class Ch15MessageQueue {
    std::queue<T> queue_;
    std::mutex mtx_;
    std::condition_variable cv_notEmpty_;  // 队列非空时通知消费者
    std::condition_variable cv_notFull_;   // 队列不满时通知生产者
    size_t maxSize_;
    bool shutdown_ = false;

public:
    explicit Ch15MessageQueue(size_t maxSize = 5) : maxSize_(maxSize) {}

    // 生产者：放入消息（队列满时等待）
    bool push(const T& item) {
        std::unique_lock<std::mutex> lock(mtx_);
        // 带谓词的 wait：防止虚假唤醒
        cv_notFull_.wait(lock, [this] {
            return queue_.size() < maxSize_ || shutdown_;
        });
        if (shutdown_) return false;
        queue_.push(item);
        std::cout << "[生产] " << item
                  << " (队列大小: " << queue_.size() << ")" << std::endl;
        cv_notEmpty_.notify_one();  // 通知一个消费者
        return true;
    }

    // 消费者：取出消息（队列空时等待，支持超时）
    bool pop(T& item, int timeoutMs = 2000) {
        std::unique_lock<std::mutex> lock(mtx_);
        // 带超时的等待
        bool hasData = cv_notEmpty_.wait_for(
            lock, std::chrono::milliseconds(timeoutMs),
            [this] { return !queue_.empty() || shutdown_; });

        if (!hasData || (queue_.empty() && shutdown_)) return false;
        item = queue_.front();
        queue_.pop();
        std::cout << "[消费] " << item << " (剩余: " << queue_.size() << ")"
                  << std::endl;
        cv_notFull_.notify_one();  // 通知一个生产者
        return true;
    }

    void close() {
        std::lock_guard<std::mutex> lock(mtx_);
        shutdown_ = true;
        cv_notEmpty_.notify_all();  // 唤醒所有消费者
        cv_notFull_.notify_all();   // 唤醒所有生产者
    }
};

// ----------------------------------------------------------------------------
// 案例函数（每个案例自包含，互不调用）
// ----------------------------------------------------------------------------

// 15.1.2.1 使用函数创建线程
static void case_15_1_2_1() {
    std::cout << "\n===== 15.1.2.1 使用函数创建线程 =====\n";
    using namespace std;
    // 文档原文定义了文件级函数 threadFunction，此处改为函数内 lambda 保持自包含
    auto threadFunction = [] {
        cout << "Hello from thread!" << endl;
    };

    thread t(threadFunction);  // 创建线程
    t.join();                  // 等待线程结束
    cout << "Main thread finished." << endl;

    cout << "背后的五件事:\n";
    cout << "  1. std::thread t(fn) 向 OS 申请新线程并立即执行 fn，主线程继续跑\n";
    cout << "  2. 新线程拥有独立栈，与主线程共享堆、全局变量、文件描述符\n";
    cout << "  3. t.join() 阻塞等待子线程跑完；不 join 会触发 std::terminate\n";
    cout << "  4. 两个 cout 的输出顺序不确定——取决于操作系统调度\n";
    cout << "  5. 本质上 std::thread 是对 pthread_create/CreateThread 的 RAII 封装\n";
}

// 15.1.2.2 Lambda表达式创建线程
static void case_15_1_2_2() {
    std::cout << "\n===== 15.1.2.2 Lambda表达式创建线程 =====\n";
    using namespace std;
    thread t([] {
        cout << "Hello from Lambda thread!" << endl;
    });
    t.join();
    cout << "Main thread finished." << endl;

    cout << "Lambda 三件套: [捕获列表](参数列表) { 函数体 }\n";
    cout << "  [] 决定\"我能看见外面的谁\"，() 决定\"调用我时给我什么\"，\n";
    cout << "  {} 决定\"我具体干什么\"。空 [] 不捕获任何外部变量。\n";
}

// 15.1.2.3 传递参数给线程函数
static void case_15_1_2_3() {
    std::cout << "\n===== 15.1.2.3 传递参数给线程函数 =====\n";
    using namespace std;
    // 核心原理：std::thread 构造函数会将所有参数按值拷贝到新线程的栈上
    auto printMessage = [](int a, const string& s) {
        cout << "值传递参数: a=" << a << ", s=" << s << endl;
    };
    auto modify = [](int& x) {
        x += 100;
        cout << "引用传递: x 修改为 " << x << endl;
    };

    // 值传递：直接传递（"Hello" 建议提前显式转成 string 再传入）
    thread t1(printMessage, 42, string("Hello"));
    t1.join();

    // 引用传递：用 std::ref 穿透默认拷贝
    int value = 0;
    thread t2(modify, std::ref(value));
    t2.join();
    cout << "主线程看到 value = " << value << endl;
}

// 15.1.3 等待线程结束
static void case_15_1_3() {
    std::cout << "\n===== 15.1.3 等待线程结束 =====\n";
    using namespace std;
    auto threadFunction = [] {
        cout << "子线程工作中..." << endl;
    };

    thread t(threadFunction);
    t.join();  // 阻塞当前线程，直到目标线程执行完毕
    cout << "join() 返回，主线程继续。" << endl;

    cout << "join() 的三大作用:\n";
    cout << "  1. 等待线程完成  2. 释放线程资源  3. 确保线程安全\n";
    cout << "  （不 join 也不 detach，thread 对象析构时会 std::terminate）\n";
}

// 15.1.4 分离线程
// 安全化改造：文档示例 detach 后主线程直接退出，后台线程输出可能被截断甚至
// 是未定义行为。这里让分离线程通过 promise 通知"我跑完了"，主线程等到确认后
// 再退出，既演示 detach 语义，又保证安全。
static void case_15_1_4() {
    std::cout << "\n===== 15.1.4 分离线程 =====\n";
    using namespace std;
    promise<void> done;
    auto backgroundWork = [&done] {
        for (int i = 0; i < 3; ++i) {
            this_thread::sleep_for(chrono::milliseconds(50));
            cout << "[后台线程] 独立工作 第" << i + 1 << "步" << endl;
        }
        done.set_value();  // 通知主线程：后台工作已完成
    };

    thread t(backgroundWork);
    t.detach();  // 分离线程：对象不再管理它，资源由 OS 回收
    cout << "detach 后 joinable = " << boolalpha << t.joinable() << endl;
    cout << "主线程继续做自己的事..." << endl;

    done.get_future().wait();  // 等后台线程确认完成（安全化改造）
    cout << "后台线程已完成，安全退出。" << endl;

    cout << "join 与 detach 的区别:\n";
    cout << "  join:   阻塞等待完成，thread 对象管理线程\n";
    cout << "  detach: 不阻塞，所有权移交 OS，分离后不可再 join\n";
}

// 15.1.5 检查线程
static void case_15_1_5() {
    std::cout << "\n===== 15.1.5 检查线程 =====\n";
    using namespace std;
    auto threadFunction = [] {
        this_thread::sleep_for(chrono::milliseconds(30));
    };

    thread t(threadFunction);
    cout << "创建后 joinable = " << boolalpha << t.joinable() << endl;
    if (t.joinable()) {
        t.join();
    }
    cout << "join 后 joinable = " << t.joinable() << endl;

    // 默认构造的 thread 不关联任何线程
    thread empty;
    cout << "默认构造 joinable = " << empty.joinable() << endl;

    cout << "joinable()==false 的三种情况: 默认构造 / 已 join / 已 detach\n";
    cout << "对 !joinable() 的对象调用 join/detect 会抛 std::system_error\n";
}

// 15.1.6 线程休眠
// 安全化改造：文档示例用 seconds(2) / hours(1) 演示，这里改用毫秒级，
// 保留两种休眠方式的语义，避免全量运行超时。
static void case_15_1_6() {
    std::cout << "\n===== 15.1.6 线程休眠 =====\n";
    using namespace std;
    using namespace std::chrono;  // 文档风格：直接写 seconds(2) 等后缀类型

    // sleep_for: 休眠固定时长（文档为 2 秒，此处改 200ms 演示）
    cout << "sleep_for 前: " << steady_clock::now().time_since_epoch().count()
         << endl;
    this_thread::sleep_for(milliseconds(200));
    cout << "sleep_for 200ms 完成" << endl;

    // sleep_until: 休眠到指定时刻（文档为 1 小时后，此处改 100ms 后）
    auto target = steady_clock::now() + milliseconds(100);
    this_thread::sleep_until(target);
    cout << "sleep_until 到 100ms 后的时间点完成" << endl;

    cout << "注意: sleep_for 实际休眠可能比指定值更长（调度精度限制）\n";
}

// 15.1.10 综合案例与思考：多线程下载模拟器
// 注：文档原例中 `if (i == steps)` 永远不成立（循环条件是 i < steps），
// "下载完成 100%" 永远打印不出来。此处把完成提示移到循环结束后，其余保持原意。
static void case_15_1_10() {
    std::cout << "\n===== 15.1.10 综合案例与思考：多线程下载模拟器 =====\n";
    using namespace std;

    // 模拟下载任务（文档原为文件级函数，此处改为 lambda 保持自包含）
    auto downloadFile = [](const string& fileName, int sizeMB) {
        auto tid = this_thread::get_id();
        cout << "[线程" << tid << "] 开始下载: " << fileName << " ("
             << sizeMB << "MB)" << endl;
        // 模拟下载耗时：每 10MB 休眠 50ms（文档为每 100MB 休眠 100ms，等比缩短）
        int steps = sizeMB / 10;
        for (int i = 0; i < steps; ++i) {
            this_thread::sleep_for(chrono::milliseconds(50));
        }
        // 安全化修正：文档的 if (i == steps) 永远不成立，移到循环外打印
        cout << "[线程" << tid << "] " << fileName << " 下载完成 100%" << endl;
    };

    // 后台日志线程（分离线程，缩短为 3 次 × 80ms）
    auto backgroundLogger = [] {
        for (int i = 0; i < 3; ++i) {
            this_thread::sleep_for(chrono::milliseconds(80));
            cout << "[后台日志] 系统运行正常 #" << i + 1 << endl;
        }
    };

    cout << "主线程ID: " << this_thread::get_id() << endl;
    cout << "硬件并发数: " << thread::hardware_concurrency() << endl;
    // 1. 创建并分离后台日志线程（detach）
    thread logThread(backgroundLogger);
    logThread.detach();
    cout << "日志线程已分离, joinable=" << boolalpha << logThread.joinable()
         << endl;
    // 2. 创建多个下载线程并等待完成（join）
    vector<thread> workers;
    vector<pair<string, int>> tasks = {
        {"video.mp4", 50}, {"image.zip", 30}, {"doc.pdf", 20}};
    for (auto& [name, size] : tasks) {
        workers.emplace_back(downloadFile, name, size);
    }
    // 3. 使用 Lambda 创建一个额外线程
    workers.emplace_back([] {
        cout << "[Lambda线程" << this_thread::get_id()
             << "] 校验文件完整性..." << endl;
        this_thread::sleep_for(chrono::milliseconds(200));
        cout << "[Lambda线程] 校验完成" << endl;
    });
    // 4. 等待所有工作线程完成
    for (auto& t : workers) {
        if (t.joinable()) {
            t.join();
        }
    }
    // 给 detach 的日志线程一点时间输出
    this_thread::sleep_for(chrono::milliseconds(300));
    cout << "所有下载任务完成" << endl;

    cout << "\n思考题:\n";
    cout << "  1. 主线程 detach 后立即退出，后台日志输出会被截断甚至丢失\n";
    cout << "  2. 忘记 join/detect，thread 析构时调用 std::terminate 崩溃\n";
    cout << "  3. std::ref 传真引用可修改原变量；传值则各自一份拷贝\n";
}

// 15.2.2 创建多线程
static void case_15_2_2() {
    std::cout << "\n===== 15.2.2 创建多线程 =====\n";
    using namespace std;
    thread t1([] { cout << "Thread 1\n"; });
    thread t2([] { cout << "Thread 2\n"; });
    t1.join();
    t2.join();
    cout << "Main done.\n";
    cout << "多线程并发执行，输出顺序由操作系统调度决定，每次运行可能不同。\n";
}

// 15.2.3 多线程数据竞争
// 安全化改造：文档只展示了加锁后的正确版本；这里额外用较小规模跑一次
// "不加锁"的错误计数（纯演示对比，不会崩溃），再加锁跑出正确结果。
static void case_15_2_3() {
    std::cout << "\n===== 15.2.3 多线程数据竞争 =====\n";
    using namespace std;

    int counter = 0;      // 共享变量（文档原为全局，此处改为函数内局部）
    mutex mtx;

    auto incrementUnsafe = [&counter](int n) {
        for (int i = 0; i < n; ++i) {
            ++counter;  // 不加锁：数据竞争！结果不可重现
        }
    };
    auto increment = [&counter, &mtx](int n) {
        for (int i = 0; i < n; ++i) {
            lock_guard<mutex> lock(mtx);  // 出作用域自动解锁
            ++counter;
        }
    };

    // 对比：不加锁（文档正文说明的竞争场景，缩小到 100000 次做演示）
    counter = 0;
    thread u1(incrementUnsafe, 100000);
    thread u2(incrementUnsafe, 100000);
    u1.join();
    u2.join();
    cout << "不加锁结果: " << counter << " (期望 200000，可能更小)" << endl;

    // 文档原例：mutex + lock_guard 把读写变成串行
    counter = 0;
    thread t1(increment, 100000);
    thread t2(increment, 100000);
    t1.join();
    t2.join();
    cout << counter << endl;  // 始终 200000
    cout << "核心原理: mutex 保证互斥；lock_guard 是 RAII 包装，杜绝忘记 unlock\n";
}

// 15.2.4 死锁
// 安全化改造：文档的反例（两个转账函数按相反顺序加锁）会真实死锁挂死程序，
// 不能执行。这里把危险写法整段注释掉并打印解释，只实际运行 std::lock 正解。
static void case_15_2_4() {
    std::cout << "\n===== 15.2.4 死锁 =====\n";
    using namespace std;

    cout << "--- ❌ 反例（文档原代码，注释掉以免真实死锁）---\n";
    cout << "线程1: lock(alice) -> 睡 1ms -> 等 lock(bob)\n";
    cout << "线程2: lock(bob) -> 等 lock(alice)\n";
    cout << "两线程各持一把锁互相等待 —— 互不相让，永久卡死。\n";
    // ===== 以下是文档的危险原代码（切勿取消注释直接运行）=====
    // mutex mx_alice, mx_bob;
    // // 线程1：alice → bob 转 100
    // auto transfer_1 = [&] {
    //     lock_guard<mutex> g1(mx_alice);
    //     this_thread::sleep_for(chrono::milliseconds(1));
    //     lock_guard<mutex> g2(mx_bob);   // 等 bob 的锁，但被线程2占着 → 死锁
    // };
    // // 线程2：bob → alice 转 200 — 加锁顺序相反
    // auto transfer_2 = [&] {
    //     lock_guard<mutex> g2(mx_bob);
    //     lock_guard<mutex> g1(mx_alice); // 等 alice 的锁，但被线程1占着 → 死锁
    // };

    cout << "\n--- ✅ 正解：std::lock 原子锁定（要么全拿到，要么全拿不到）---\n";
    mutex mx_alice, mx_bob;
    auto goodTransfer = [&](int id) {
        std::lock(mx_alice, mx_bob);  // ① 一次性全拿到，杜绝「拿 A 等 B」窗口
        lock_guard<mutex> g1(mx_alice, std::adopt_lock);  // ② 接管已锁的锁
        lock_guard<mutex> g2(mx_bob, std::adopt_lock);    // ③ 同上
        cout << "转账线程" << id << " 同时拿到两把锁，安全完成转账" << endl;
    };  // ④ 作用域结束，两把锁自动释放

    thread t1(goodTransfer, 1);
    thread t2(goodTransfer, 2);
    t1.join();
    t2.join();
    cout << "std::lock 内部用死锁避免算法（try-and-back-off），"
            "adopt_lock 告诉 lock_guard \"锁已拿下，别重复锁\"。\n";
}

// 15.2.5 虚假唤醒
// 安全化改造：文档只给了 wait 的正误写法片段。这里实际运行"带谓词的正确写法"，
// 错误写法（不带谓词的裸 wait）注释掉并解释危害。
static void case_15_2_5() {
    std::cout << "\n===== 15.2.5 虚假唤醒 =====\n";
    using namespace std;

    mutex mtx;
    condition_variable cv;
    bool ready = false;

    // 等待线程：使用正确写法 cv.wait(lock, pred)
    thread waiter([&] {
        unique_lock<mutex> lock(mtx);
        // 正确写法：wait 自带谓词检查，等价于 while (!ready) cv.wait(lock);
        cv.wait(lock, [&] { return ready; });
        cout << "[等待线程] 被唤醒且 ready==true，安全继续执行" << endl;
    });

    // 通知线程：修改条件必须持锁，改完再通知
    thread notifier([&] {
        this_thread::sleep_for(chrono::milliseconds(100));
        {
            lock_guard<mutex> lock(mtx);
            ready = true;
        }
        cv.notify_one();
        cout << "[通知线程] ready 已置 true 并通知" << endl;
    });

    waiter.join();
    notifier.join();

    cout << "--- 错误写法（文档原代码，注释掉以防条件未成立就往下跑）---\n";
    // cv.wait(lock);  // ❌ 醒来后 ready 可能仍是 false（虚假唤醒或通知丢失）
    cout << "原理: 带谓词的 wait 在唤醒后会重新检查条件，不满足就继续睡。\n";
    cout << "危害: 条件未成立就继续执行，可能读到半成品数据或对空队列 pop()，\n";
    cout << "      且虚假唤醒属概率事件、极难复现。永远用带谓词的重载。\n";
}

// 15.2.6 线程局部存储
static void case_15_2_6() {
    std::cout << "\n===== 15.2.6 线程局部存储 =====\n";
    using namespace std;
    // thread_local 让每个线程拥有一份独立的变量副本——免锁访问，天然线程安全
    // （文档原为全局变量，块作用域的 thread_local 语义相同，保持自包含）
    static thread_local int id = 0;  // 每个线程一份

    auto worker = [](int n) {
        id = n;
        // 再自增几次验证各线程副本互不影响
        for (int i = 0; i < 3; ++i) ++id;
        cout << "Thread " << id << "（各自独立副本）" << endl;
    };

    vector<thread> ts;
    for (int i = 1; i <= 3; ++i) {
        ts.emplace_back(worker, i);
    }
    for (auto& t : ts) t.join();

    cout << "原理: thread_local 变量存在线程的 TLS 区，创建时自动分配、\n";
    cout << "销毁时自动释放。适合线程专属缓存、随机数引擎等场景。\n";
}

// 15.2.8 综合案例与思考：多线程计数器对比
// 注：文档原例 safeIncrement 的注释「数据竞争!」有误——lock_guard 在循环外层，
// 整个循环被串行化，结果反而是正确的，本例保留该结构并修正注释。
static void case_15_2_8() {
    std::cout << "\n===== 15.2.8 综合案例与思考：多线程计数器对比 =====\n";
    using namespace std;

    const int THREADS = 4;
    const int COUNT = 100000;

    int unsafeCounter = 0;   // 演示 1：不加锁的计数器（数据竞争！）
    int safeCounter = 0;     // 演示 2：mutex 保护
    mutex mtx;               // 保护 safeCounter 的互斥锁
    atomic<int> atomicCounter(0);  // 演示 3：atomic（无锁）
    static thread_local int localSum = 0;  // 演示 4：thread_local 变量

    auto unsafeIncrement = [&](int n) {
        for (int i = 0; i < n; ++i) {
            ++unsafeCounter;  // 数据竞争！
        }
    };
    auto safeIncrement = [&](int n) {
        // 文档原结构：锁在循环外，整段循环串行执行（正确但粒度粗）
        lock_guard<mutex> lock(mtx);
        for (int i = 0; i < n; ++i) {
            ++safeCounter;
        }
    };
    auto atomicIncrement = [&](int n) {
        for (int i = 0; i < n; ++i) {
            atomicCounter.fetch_add(1, memory_order_relaxed);
        }
    };
    auto localIncrement = [](int id, int n) {
        localSum = 0;  // 每个线程有自己独立的 localSum
        for (int i = 0; i < n; ++i) {
            ++localSum;
        }
        cout << "线程" << id << " localSum=" << localSum << endl;
    };

    // 测试 1：数据竞争
    ch15RunTest("不加锁", unsafeIncrement, THREADS, COUNT);
    cout << "不加锁结果: " << unsafeCounter << " (期望: " << THREADS * COUNT
         << ")" << endl;
    // 测试 2：mutex 保护
    ch15RunTest("mutex锁", safeIncrement, THREADS, COUNT);
    cout << "mutex结果: " << safeCounter << " (期望: " << THREADS * COUNT << ")"
         << endl;
    // 测试3：atomic 无锁
    ch15RunTest("atomic", atomicIncrement, THREADS, COUNT);
    cout << "atomic结果: " << atomicCounter << " (期望: " << THREADS * COUNT
         << ")" << endl;
    // 测试 4：thread_local
    cout << "\n--- thread_local 演示 ---" << endl;
    vector<thread> tlThreads;
    for (int i = 0; i < 4; ++i) {
        tlThreads.emplace_back(localIncrement, i, 1000);
    }
    for (auto& t : tlThreads) t.join();
}

// 15.3.2 lock和unlock
// 安全化改造：文档的示例每轮循环都在锁内打印慢 I/O（1000 次 × 多线程输出过多），
// 此处把循环次数缩小到 200 次、只打印若干采样值，并演示"慢 I/O 移出锁外"的
// 优化写法。
static void case_15_3_2() {
    std::cout << "\n===== 15.3.2 lock和unlock =====\n";
    using namespace std;

    mutex mtx;
    int counter = 0;  // 共享资源

    auto incrementCounter = [&](int id) {
        for (int i = 0; i < 200; ++i) {
            mtx.lock();   // 手动加锁
            int value = ++counter;  // 只锁真正的共享资源（不会抛异常）
            mtx.unlock();  // 手动解锁
            // 慢 I/O 移出锁外（文档"优化提示"的写法）；只打印少量采样避免刷屏
            if (i % 100 == 0) {
                cout << "Thread " << id << " incremented counter to " << value
                     << endl;
            }
        }
    };

    thread t1(incrementCounter, 1);
    thread t2(incrementCounter, 2);
    t1.join();
    t2.join();
    cout << "最终 counter = " << counter << " (期望 400)" << endl;

    cout << "注意事项:\n";
    cout << "  1. 避免死锁: lock/unlock 之间抛异常会导致锁不释放 → 用 RAII\n";
    cout << "  2. 性能: 频繁 lock/unlock 有开销，减少锁粒度或换更高效的同步机制\n";
}

// 15.3.3 lock_guard
static void case_15_3_3() {
    std::cout << "\n===== 15.3.3 lock_guard =====\n";
    using namespace std;

    int counter = 0;  // 共享资源
    mutex mtx;

    auto incrementCounter = [&](int id) {
        for (int i = 0; i < 1000; ++i) {
            lock_guard<mutex> lock(mtx);  // 加锁（RAII）
            ++counter;                    // 修改共享资源
            // 慢 I/O 放锁内会成串行瓶颈，这里仅采样打印
            if (i % 500 == 0) {
                cout << "Thread " << id << " incremented counter to "
                     << counter << endl;
            }
        }
    };

    const int numThreads = 10;  // 线程数量
    vector<thread> threads;
    for (int i = 0; i < numThreads; ++i) {
        threads.emplace_back(incrementCounter, i);
    }
    for (auto& t : threads) {
        t.join();
    }
    cout << "Final counter value: " << counter << endl;  // 1000 * numThreads

    cout << "lock_guard 局限性: 作用域限制（不能手动释放）、不可移动。\n";
    cout << "核心是 RAII：构造时加锁、析构时解锁，异常时锁也一定释放。\n";
}

// 15.3.4 unique_lock
static void case_15_3_4() {
    std::cout << "\n===== 15.3.4 unique_lock =====\n";
    using namespace std;

    mutex mtx;
    int counter = 0;

    // ── 能力 1：延迟加锁 + 手动控制（可提前释放，不必等析构）──
    auto manualDemo = [&] {
        unique_lock<mutex> lock(mtx, defer_lock);  // 构造时不加锁
        // ...这里可以干点别的，暂时不需要锁...
        lock.lock();    // 真正需要时才手动加锁
        ++counter;
        lock.unlock();  // 手动解锁，提前释放
    };

    // ── 能力 2：尝试加锁（拿不到锁不阻塞，先去干别的）──
    auto tryDemo = [&] {
        unique_lock<mutex> lock(mtx, defer_lock);
        if (lock.try_lock()) {
            ++counter;
            cout << "拿到锁，counter = " << counter << endl;
        } else {
            cout << "锁正忙，先去做别的事" << endl;
        }
    };

    // ── 能力 3：移动语义转移锁的所有权 ──
    auto takeOwnership = [](unique_lock<mutex> lock) {
        cout << "锁的所有权已转移到本函数" << endl;
        // 函数结束时，lock 析构，自动解锁
    };
    auto moveDemo = [&] {
        unique_lock<mutex> lock(mtx);
        takeOwnership(std::move(lock));  // 所有权转移
        // 此后 lock 不再持有锁，不能再对 lock 做 lock/unlock
    };

    manualDemo();  // 能力 1：延迟加锁 + 手动控制
    tryDemo();     // 能力 2：尝试加锁（此时锁空闲，会成功）
    moveDemo();    // 能力 3：所有权转移

    cout << "与 lock_guard 的区别: unique_lock 支持延迟/尝试加锁、手动控制、\n";
    cout << "所有权转移、配合条件变量；代价是稍重。默认优先用 lock_guard。\n";
}

// 15.3.5 adopt_lock
// 安全化改造：文档的反例（badTransfer1/2 按相反顺序加锁）会真实死锁，改为
// 注释掉危险写法 + 打印解释；只实际运行 std::lock + adopt_lock 的正解。
static void case_15_3_5() {
    std::cout << "\n===== 15.3.5 adopt_lock =====\n";
    using namespace std;

    cout << "--- ❌ 反例（文档原代码，注释掉以免真实死锁）---\n";
    // ===== 危险原代码：两线程按相反顺序加锁，程序永久卡住 =====
    // mutex mtx1, mtx2;
    // auto badTransfer1 = [&] {
    //     mtx1.lock();                    // 线程1 先拿 mtx1
    //     this_thread::sleep_for(chrono::milliseconds(1));
    //     mtx2.lock();                    // 再等 mtx2 —— 被线程2占着 → 死锁
    //     mtx2.unlock();
    //     mtx1.unlock();
    // };
    // auto badTransfer2 = [&] {
    //     mtx2.lock();                    // 线程2 先拿 mtx2
    //     mtx1.lock();                    // 再等 mtx1 —— 被线程1占着 → 死锁
    //     mtx1.unlock();
    //     mtx2.unlock();
    // };
    cout << "运行输出会是: 线程1 拿到 mtx1，等待 mtx2... / 线程2 拿到 mtx2，\n";
    cout << "等待 mtx1... 然后永久卡住 —— 这就是死锁。\n";
    cout << "根因: 两把锁是分开、先后拿的，中间有「拿了 A 等 B」的窗口。\n\n";

    cout << "--- ✅ 正解：std::lock 原子锁定 + adopt_lock 接管 ---\n";
    mutex mtx1, mtx2;
    int sharedData = 0;
    auto goodTransfer = [&](int id) {
        std::lock(mtx1, mtx2);  // ① 一次性全拿到，杜绝「拿 A 等 B」窗口
        lock_guard<mutex> lock1(mtx1, adopt_lock);  // ② 接管 mtx1：别再加锁
        lock_guard<mutex> lock2(mtx2, adopt_lock);  // ③ 接管 mtx2：同上
        ++sharedData;  // ④ 安全访问共享资源（锁已由 lock_guard 托管）
        cout << "Thread " << id << " 同时拿到两把锁，sharedData = "
             << sharedData << endl;
    };  // ⑤ 作用域结束，两把锁自动释放

    thread t1(goodTransfer, 1);
    thread t2(goodTransfer, 2);
    t1.join();
    t2.join();
    cout << "最终 sharedData = " << sharedData << endl;
    cout << "一句话记忆: std::lock 负责「原子拿锁」，adopt_lock 负责「让 RAII 接管」。\n";
}

// 15.3.6 recursive_mutex（文档目录误写为 15.1.6，按上下文实为 15.3 节内容）
// 安全化改造：普通 mutex 的递归反例会"自己锁自己"真实死锁，注释掉并解释；
// 只实际运行 recursive_mutex 正例。
static void case_15_3_6() {
    std::cout << "\n===== 15.3.6 recursive_mutex =====\n";
    using namespace std;

    cout << "--- ❌ 反例（文档原代码，注释掉以免真实死锁）---\n";
    // ===== 危险原代码：普通 mutex 在递归里加锁 → 自己锁自己 =====
    // mutex mtx;
    // auto badRecursive = [&](int n) {
    //     lock_guard<mutex> lock(mtx);  // 第 1 层加锁成功
    //     cout << "n = " << n << endl;
    //     if (n > 0) badRecursive(n - 1);  // 下一层再 lock → 永久阻塞 → 死锁
    // };
    // badRecursive(3);
    cout << "运行只会打印 n = 3 就永久卡住：普通 mutex 不区分「是谁在加锁」，\n";
    cout << "同一线程第二次 lock() 自己等自己 → 死锁。\n\n";

    cout << "--- ✅ 正解：recursive_mutex（同线程可重入，跨线程仍互斥）---\n";
    recursive_mutex rmtx;  // 递归互斥锁
    // 递归函数用 std::function 承载（lambda 无法在自己初始化器里引用自己）
    std::function<void(int)> goodRecursive = [&](int n) {
        lock_guard<recursive_mutex> lock(rmtx);  // 每层加锁
        cout << "n = " << n << endl;
        if (n > 0) {
            goodRecursive(n - 1);  // recursive_mutex 识别出「还是同一线程」→ 计数+1
        }
        // 每层离开作用域计数 -1，直到归 0 才真正释放
    };
    goodRecursive(3);
    cout << "结束" << endl;  // 这次能正常输出
    cout << "同一个逻辑，只换一个锁类型，死锁就消失了。\n";
}

// 15.3.8 综合案例与思考：线程安全的日志系统
static void case_15_3_8() {
    std::cout << "\n===== 15.3.8 综合案例与思考：线程安全的日志系统 =====\n";
    using namespace std;

    // ❌ 无锁日志（对比用）：多线程并发写时，日志会交错、计数可能丢失更新
    // 注意：真实代码里"无锁 push_back 共享 vector"属于数据竞争（UB），可能直接崩溃，
    // 因此这里改用非原子计数器演示"丢失更新"（同 15.2.3 的经典示例），输出交错用 cout 呈现。
    class UnsafeLogger {
    public:
        void log(const string& level, const string& msg) {
            string entry = "[" + level + "] " + msg;
            ++counter_;              // 无锁：非原子自增 → 可能丢失更新
            cout << entry << endl;   // 无锁：cout 输出会交错
        }
        int counter() const { return counter_; }

    private:
        int counter_ = 0;  // 故意不加锁：演示丢失更新；共享容器场景必须加锁
    };

    // ✅ 有锁日志：用不同锁保证线程安全
    class Logger {
    public:
        // 方式1：lock_guard（最简单，适合简单加锁场景）
        void log(const string& level, const string& msg) {
            lock_guard<mutex> lock(mtx_);
            string entry = timestamp() + " " + level + ": " + msg;
            logs_.push_back(entry);
            cout << entry << endl;
        }

        // 方式2：unique_lock + 延迟加锁（适合需要灵活控制锁的场景）
        void logWithCheck(const string& msg) {
            unique_lock<mutex> lock(mtx_, defer_lock);
            string processed = ">> " + msg;  // 做一些不需要锁的预处理
            lock.lock();                     // 需要写入时才加锁
            logs_.push_back(processed);
            cout << processed << endl;
            lock.unlock();  // 解锁后可以做不需要锁的后处理
        }

        // 方式3：recursive_mutex（支持递归调用）
        void logRecursive(const string& msg, int depth = 0) {
            lock_guard<recursive_mutex> lock(rmtx_);
            string indent(depth * 2, ' ');
            cout << indent << "递归日志[" << depth << "]: " << msg << endl;
            if (depth < 2) {
                logRecursive(msg + " (子)", depth + 1);  // 递归调用不会死锁
            }
        }

        // 方式4：std::lock + adopt_lock（同时锁定多个互斥锁）
        void mergeFrom(Logger& other) {
            lock(mtx_, other.mtx_);  // 同时锁定两个 mutex，避免死锁
            lock_guard<mutex> lock1(mtx_, adopt_lock);
            lock_guard<mutex> lock2(other.mtx_, adopt_lock);

            cout << "合并 " << other.logs_.size() << " 条日志" << endl;
            logs_.insert(logs_.end(), other.logs_.begin(), other.logs_.end());
            other.logs_.clear();
        }

        size_t size() {
            lock_guard<mutex> lock(mtx_);
            return logs_.size();
        }

    private:
        // 获取时间戳字符串
        static string timestamp() {
            auto now = chrono::system_clock::now();
            auto ms = chrono::duration_cast<chrono::milliseconds>(
                          now.time_since_epoch()).count() % 10000;
            return "[" + to_string(ms) + "ms]";
        }
        mutex mtx_;             // 普通互斥锁
        recursive_mutex rmtx_;  // 递归互斥锁
        vector<string> logs_;
    };

    // ============ 对比 1：无锁 vs 有锁（多线程并发写日志）============
    cout << "=== 无锁 UnsafeLogger：3 线程各写 3 条 ===" << endl;
    size_t unsafeCount = 0;
    {
        UnsafeLogger unsafeLog;
        vector<thread> ts;
        for (int i = 0; i < 3; ++i) {
            ts.emplace_back([&unsafeLog, i] {
                for (int j = 0; j < 3; ++j) {
                    unsafeLog.log("INFO",
                                  "线程" + to_string(i) + "消息" + to_string(j));
                }
            });
        }
        for (auto& t : ts) t.join();
        unsafeCount = unsafeLog.counter();
        cout << "无锁日志计数: " << unsafeCount << "（应为 9，可能丢失更新）" << endl;
    }

    cout << "\n=== 有锁 Logger：3 线程各写 3 条 ===" << endl;
    Logger mainLogger;
    {
        vector<thread> ts;
        for (int i = 0; i < 3; ++i) {
            ts.emplace_back([&mainLogger, i] {
                for (int j = 0; j < 3; ++j) {
                    mainLogger.log("INFO",
                                   "线程" + to_string(i) + "消息" + to_string(j));
                }
            });
        }
        for (auto& t : ts) t.join();
        cout << "有锁日志条数: " << mainLogger.size()
             << "（正好 9，一条不少）" << endl;
    }

    // ============ 对比 2：4 种锁的用法 ============
    cout << "\n=== unique_lock 延迟加锁 ===" << endl;
    mainLogger.logWithCheck("延迟加锁测试消息");

    cout << "\n=== recursive_mutex 递归加锁 ===" << endl;
    mainLogger.logRecursive("顶层消息");

    cout << "\n=== adopt_lock 合并日志 ===" << endl;
    Logger tempLogger;
    tempLogger.log("WARN", "临时日志1");
    tempLogger.log("ERROR", "临时日志2");
    mainLogger.mergeFrom(tempLogger);

    cout << "\n主日志总数: " << mainLogger.size() << endl;
    cout << "临时日志总数: " << tempLogger.size() << endl;
    (void)unsafeCount;  // 仅用于展示无锁计数结果
}

// 15.4.3 案例展示：wait_for 的两种结果
static void case_15_4_3() {
    std::cout << "\n===== 15.4.3 案例展示：wait_for 的两种结果 =====\n";
    using namespace std;

    mutex mtx;
    condition_variable cv;
    bool ready = false;

    auto waitForReady = [&] {
        cout << "[等待线程] 进入 waitForReady，准备上锁等待\n";
        unique_lock<mutex> lock(mtx);
        cout << "[等待线程] 已持锁，调用 wait_for（最多等 2 秒）\n";
        // wait_for：最多等 2 秒；ready 提前为 true 返回 true，否则超时返回 false
        if (cv.wait_for(lock, chrono::seconds(2), [&] { return ready; })) {
            cout << "[等待线程] 被唤醒，ready=true，条件达成 - 提前执行任务\n";
        } else {
            cout << "[等待线程] 2 秒超时，ready 仍为 false，强制唤醒执行\n";
        }
        cout << "[等待线程] 执行完毕，退出（unique_lock 析构自动解锁）\n";
    };

    auto setReady = [&] {
        cout << "[通知线程] 进入 setReady，开始模拟 1 秒耗时准备\n";
        this_thread::sleep_for(chrono::seconds(1));  // 模拟耗时准备
        {
            lock_guard<mutex> lock(mtx);
            cout << "[通知线程] 已持锁，把 ready 置为 true\n";
            ready = true;  // 修改条件必须持锁
        }
        cout << "[通知线程] 释放锁，调用 notify_one 唤醒等待线程\n";
        cv.notify_one();  // 唤醒一个等待线程
        cout << "[通知线程] 通知完成，退出\n";
    };

    cout << "[主线程] 启动，创建两个子线程\n";
    thread t1(waitForReady);
    thread t2(setReady);
    cout << "[主线程] 子线程已创建，等待它们结束（join）\n";
    t1.join();
    t2.join();
    cout << "[主线程] 两个子线程都结束，程序退出\n";

    cout << "关键点: wait_for 返回谓词结果；谓词防虚假唤醒；\n";
    cout << "wait 必须用 unique_lock（等待期间要释放锁）；改条件持锁、再通知。\n";
    cout << "若把 setReady 的睡眠改成 3 秒，等待线程会在 2 秒处超时返回 false。\n";
}

// 15.4.5 综合案例与思考：生产者-消费者队列
static void case_15_4_5() {
    std::cout << "\n===== 15.4.5 综合案例与思考：生产者-消费者队列 =====\n";
    using namespace std;

    Ch15MessageQueue<string> mq(3);  // 最大容量 3

    // 生产者线程
    thread producer([&mq] {
        for (int i = 1; i <= 6; ++i) {
            mq.push("消息" + to_string(i));
            this_thread::sleep_for(chrono::milliseconds(100));
        }
        mq.close();
    });

    // 消费者线程（处理较慢）
    thread consumer1([&mq] {
        string msg;
        while (mq.pop(msg)) {
            this_thread::sleep_for(chrono::milliseconds(300));  // 模拟处理耗时
        }
        cout << "消费者1 退出" << endl;
    });

    thread consumer2([&mq] {
        string msg;
        while (mq.pop(msg)) {
            this_thread::sleep_for(chrono::milliseconds(250));  // 模拟处理耗时
        }
        cout << "消费者2 退出" << endl;
    });

    producer.join();
    consumer1.join();
    consumer2.join();
    cout << "所有线程结束" << endl;

    cout << "要点: 带谓词 wait 防虚假唤醒；wait_for 超时避免永久阻塞；\n";
    cout << "双条件变量分别控制生产者/消费者；close 用 notify_all 唤醒所有人。\n";
}

// 15.5.3 使用示例：atomic 线程安全计数器
static void case_15_5_3() {
    std::cout << "\n===== 15.5.3 使用示例：atomic 线程安全计数器 =====\n";
    using namespace std;

    atomic<int> counter(0);

    const int n = 10;     // 线程数
    const int m = 10000;  // 每线程累加次数
    vector<thread> threads;
    for (int i = 0; i < n; ++i)
        threads.emplace_back([&] {
            for (int j = 0; j < m; ++j) ++counter;
        });

    for (auto& t : threads) t.join();
    cout << counter << endl;  // 输出 100000

    cout << "常用操作: load/store/exchange/compare_exchange/fetch_add 等\n";
    cout << "内存顺序: relaxed(只保原子性) < acquire/release < seq_cst(默认最严)\n";
}

// 15.5.6 综合案例与思考：无锁任务分配器
static void case_15_5_6() {
    std::cout << "\n===== 15.5.6 综合案例与思考：无锁任务分配器 =====\n";
    using namespace std;

    // 无锁任务分配器：使用 CAS 实现无锁的任务 ID 分配
    class TaskAllocator {
    public:
        // 分配任务 ID（CAS 操作保证唯一性）
        int allocate() {
            int current = nextId_.load(memory_order_relaxed);
            while (!nextId_.compare_exchange_weak(
                current, current + 1, memory_order_release,
                memory_order_relaxed)) {
                // CAS 失败则重试，current 自动更新为最新值
            }
            return current;
        }

        // 简化版：使用 fetch_add（底层也是原子操作）
        int allocateSimple() {
            return nextId_.fetch_add(1, memory_order_relaxed);
        }

        // 标记完成
        void markComplete() {
            completedCount_.fetch_add(1, memory_order_release);
        }

        // 读取完成数
        int getCompletedCount() const {
            return completedCount_.load(memory_order_acquire);
        }

        // 停止信号
        void stop() { shutdown_.store(true, memory_order_release); }
        bool isStopped() const { return shutdown_.load(memory_order_acquire); }

    private:
        atomic<int> nextId_{1};          // 下一个可用 ID
        atomic<int> completedCount_{0};  // 已完成任务数
        atomic<bool> shutdown_{false};   // 停止标志
    };

    // 自旋锁示例（基于 atomic_flag）
    class SpinLock {
    public:
        void lock() {
            while (flag_.test_and_set(memory_order_acquire)) {
                // 自旋等待
            }
        }
        void unlock() { flag_.clear(memory_order_release); }

    private:
        atomic_flag flag_ = ATOMIC_FLAG_INIT;
    };

    TaskAllocator allocator;

    // 测试 1：多线程无锁分配任务 ID
    cout << "=== 无锁任务分配 ===" << endl;
    vector<thread> workers;
    vector<vector<int>> threadIds(4);

    for (int i = 0; i < 4; ++i) {
        workers.emplace_back([&allocator, &threadIds, i] {
            for (int j = 0; j < 5; ++j) {
                int id = allocator.allocateSimple();
                threadIds[i].push_back(id);
                allocator.markComplete();
            }
        });
    }
    for (auto& t : workers) t.join();

    // 验证：所有 ID 唯一
    cout << "分配的 ID:" << endl;
    for (int i = 0; i < 4; ++i) {
        cout << "  线程" << i << ": ";
        for (int id : threadIds[i]) cout << id << " ";
        cout << endl;
    }
    cout << "已完成任务数: " << allocator.getCompletedCount() << endl;

    // 测试 2：自旋锁保护共享资源
    cout << "\n=== 自旋锁 ===" << endl;
    SpinLock spinlock;
    int sharedValue = 0;
    vector<thread> spinWorkers;

    for (int i = 0; i < 4; ++i) {
        spinWorkers.emplace_back([&] {
            for (int j = 0; j < 10000; ++j) {
                spinlock.lock();
                ++sharedValue;
                spinlock.unlock();
            }
        });
    }
    for (auto& t : spinWorkers) t.join();
    cout << "自旋锁保护结果: " << sharedValue << " (期望: 40000)" << endl;

    // 测试 3：exchange 用于状态切换
    cout << "\n=== atomic exchange ===" << endl;
    atomic<int> state(0);
    int old = state.exchange(1);
    cout << "旧状态: " << old << ", 新状态: " << state.load() << endl;
    (void)allocator.stop();      // 演示 stop / isStopped 接口
    (void)allocator.isStopped();
}

// 15.6.3 简单案例：async + future
static void case_15_6_3() {
    std::cout << "\n===== 15.6.3 简单案例：async + future =====\n";
    using namespace std;

    // 一个简单的函数，计算两个数的和（文档用 2 秒模拟耗时，保留原值）
    auto add = [](int a, int b) -> int {
        this_thread::sleep_for(chrono::seconds(2));  // 模拟耗时操作
        return a + b;
    };

    // 使用 std::async 启动异步任务
    future<int> result = async(launch::async, add, 10, 20);
    cout << "Calculating the sum..." << endl;
    // 获取异步任务的结果（如果结果未准备好，会阻塞当前线程）
    int sum = result.get();
    cout << "The sum is: " << sum << endl;

    cout << "关键点: launch::async 强制新线程 / launch::deferred 延迟到 get()；\n";
    cout << "get() 只能调用一次；异步任务抛出的异常会在 get() 处重新抛出。\n";
}

// 15.6.4 多个异步任务
static void case_15_6_4() {
    std::cout << "\n===== 15.6.4 多个异步任务 =====\n";
    using namespace std;

    // 计算一个数的平方（文档每个任务睡 1 秒，5 个任务并发执行约 1 秒）
    auto square = [](int x) -> int {
        this_thread::sleep_for(chrono::seconds(1));  // 模拟耗时操作
        return x * x;
    };

    vector<future<int>> futures;
    // 启动多个异步任务
    for (int i = 1; i <= 5; ++i) {
        futures.push_back(async(launch::async, square, i));
    }
    // 获取所有任务的结果
    for (auto& future : futures) {
        cout << "Result: " << future.get() << endl;
    }
}

// 15.6.5 promise与future
static void case_15_6_5() {
    std::cout << "\n===== 15.6.5 promise与future =====\n";
    using namespace std;

    // ── 场景 1：正常投递结果 ──
    promise<int> prom;
    future<int> fut = prom.get_future();  // ③ 建立通道（必须在 set 之前）

    auto produceData = [](promise<int> p) {
        cout << "[后台] 开始处理数据..." << endl;
        this_thread::sleep_for(chrono::seconds(2));  // 模拟耗时计算
        int result = 42;
        p.set_value(result);  // ① 把结果塞给 future
        cout << "[后台] 结果已投递" << endl;
    };

    thread worker(produceData, std::move(prom));  // ④ promise 所有权移交线程
    cout << "[主] 线程已启动，先干点别的..." << endl;
    this_thread::sleep_for(chrono::milliseconds(500));

    int value = fut.get();  // ⑤ 阻塞等待结果
    cout << "[主] 收到结果：" << value << endl;
    worker.join();

    // ── 场景 2：投递异常 ──
    promise<int> prom2;
    future<int> fut2 = prom2.get_future();
    auto produceError = [](promise<int> p) {
        try {
            throw runtime_error("数据处理失败");
        } catch (...) {
            p.set_exception(std::current_exception());  // ② 把异常塞给 future
        }
    };
    thread worker2(produceError, std::move(prom2));
    worker2.join();
    try {
        int v = fut2.get();  // ⑥ get() 会重新抛出 promise 里的异常
        cout << v << endl;
    } catch (const exception& e) {
        cout << "[主] 捕获异常：" << e.what() << endl;
    }

    cout << "async 帮你开线程，promise 帮你传结果。\n";
}

// 15.7.2 简单案例：shared_mutex 读写锁
static void case_15_7_2() {
    std::cout << "\n===== 15.7.2 简单案例：shared_mutex 读写锁 =====\n";
    using namespace std;

    shared_mutex rw_mutex;  // 读写锁
    int shared_data = 0;    // 共享数据

    // 读线程函数
    auto read_data = [&](int id) {
        shared_lock<shared_mutex> lock(rw_mutex);  // 共享锁（允许多个读线程）
        cout << "Reader " << id << " reads data: " << shared_data << endl;
        this_thread::sleep_for(chrono::milliseconds(100));  // 模拟读取操作
    };

    // 写线程函数
    auto write_data = [&](int id) {
        unique_lock<shared_mutex> lock(rw_mutex);  // 独占锁（只允许一个写线程）
        ++shared_data;
        cout << "Writer " << id << " writes data: " << shared_data << endl;
        this_thread::sleep_for(chrono::milliseconds(100));  // 模拟写入操作
    };

    vector<thread> readers;
    vector<thread> writers;

    // 创建 5 个读线程
    for (int i = 0; i < 5; ++i) {
        readers.emplace_back(read_data, i);
    }
    // 创建 2 个写线程
    for (int i = 0; i < 2; ++i) {
        writers.emplace_back(write_data, i);
    }

    for (auto& reader : readers) reader.join();
    for (auto& writer : writers) writer.join();

    cout << "shared_mutex 允许多个读线程同时读取，但写线程独占。\n";
    cout << "应用场景: 缓存系统 / 配置文件管理 / 数据库连接池（读多写少）。\n";
}

// 15.7.5 综合案例与思考：线程安全的配置中心
static void case_15_7_5() {
    std::cout << "\n===== 15.7.5 综合案例与思考：线程安全的配置中心 =====\n";
    using namespace std;

    // 线程安全的配置中心：读多写少场景
    class ConfigCenter {
    public:
        // 读操作：共享锁，多个线程可以同时读
        string get(const string& key) const {
            shared_lock<shared_mutex> lock(rwMutex_);
            auto it = configs_.find(key);
            return (it != configs_.end()) ? it->second : "";
        }

        // 写操作：独占锁，同一时间只能有一个写
        void set(const string& key, const string& value) {
            unique_lock<shared_mutex> lock(rwMutex_);
            configs_[key] = value;
        }

        // 批量读取（共享锁）
        map<string, string> getAll() const {
            shared_lock<shared_mutex> lock(rwMutex_);
            return configs_;  // 返回副本
        }

        // 批量更新（独占锁）
        void update(const map<string, string>& newConfigs) {
            unique_lock<shared_mutex> lock(rwMutex_);
            for (const auto& [key, value] : newConfigs) {
                configs_[key] = value;
            }
        }

        size_t size() const {
            shared_lock<shared_mutex> lock(rwMutex_);
            return configs_.size();
        }

    private:
        map<string, string> configs_;
        mutable shared_mutex rwMutex_;  // 读写锁（mutable 使 const 方法中也能加锁）
    };

    ConfigCenter config;
    // 初始化配置
    config.set("host", "localhost");
    config.set("port", "8080");
    config.set("timeout", "30");

    atomic<int> totalReads(0), totalWrites(0);

    auto start = chrono::high_resolution_clock::now();

    // 创建多个读线程（高频读取）
    vector<thread> readers;
    for (int i = 0; i < 5; ++i) {
        readers.emplace_back([&config, &totalReads, i] {
            for (int j = 0; j < 1000; ++j) {
                string val = config.get("port");
                (void)val;
                totalReads.fetch_add(1);
            }
            cout << "读线程" << i << " 完成" << endl;
        });
    }

    // 创建少量写线程（低频更新）
    vector<thread> writers;
    for (int i = 0; i < 2; ++i) {
        writers.emplace_back([&config, &totalWrites, i] {
            for (int j = 0; j < 100; ++j) {
                config.set("counter_" + to_string(i), to_string(j));
                totalWrites.fetch_add(1);
                this_thread::sleep_for(chrono::microseconds(100));
            }
            cout << "写线程" << i << " 完成" << endl;
        });
    }

    for (auto& t : readers) t.join();
    for (auto& t : writers) t.join();

    auto end = chrono::high_resolution_clock::now();
    auto ms = chrono::duration_cast<chrono::milliseconds>(end - start).count();

    cout << "\n总读次数: " << totalReads.load()
         << ", 总写次数: " << totalWrites.load()
         << ", 配置项数: " << config.size() << ", 耗时: " << ms << "ms" << endl;

    // 打印最终配置
    auto all = config.getAll();
    cout << "最终配置:" << endl;
    for (const auto& [k, v] : all) {
        cout << "  " << k << " = " << v << endl;
    }
}

// ----------------------------------------------------------------------------
// main：交互菜单
// ----------------------------------------------------------------------------

struct CaseItem {
    const char* id;
    const char* title;
    void (*fn)();
};

static const CaseItem kCases[] = {
    {"15.1.2.1", "使用函数创建线程", case_15_1_2_1},
    {"15.1.2.2", "Lambda表达式创建线程", case_15_1_2_2},
    {"15.1.2.3", "传递参数给线程函数", case_15_1_2_3},
    {"15.1.3", "等待线程结束 join", case_15_1_3},
    {"15.1.4", "分离线程 detach", case_15_1_4},
    {"15.1.5", "检查线程 joinable", case_15_1_5},
    {"15.1.6", "线程休眠 sleep_for/sleep_until", case_15_1_6},
    {"15.1.10", "综合案例：多线程下载模拟器", case_15_1_10},
    {"15.2.2", "创建多线程", case_15_2_2},
    {"15.2.3", "多线程数据竞争", case_15_2_3},
    {"15.2.4", "死锁（安全演示）", case_15_2_4},
    {"15.2.5", "虚假唤醒", case_15_2_5},
    {"15.2.6", "线程局部存储 thread_local", case_15_2_6},
    {"15.2.8", "综合案例：多线程计数器对比", case_15_2_8},
    {"15.3.2", "mutex 的 lock 和 unlock", case_15_3_2},
    {"15.3.3", "lock_guard", case_15_3_3},
    {"15.3.4", "unique_lock", case_15_3_4},
    {"15.3.5", "adopt_lock 与 std::lock", case_15_3_5},
    {"15.3.6", "recursive_mutex（文档误标 15.1.6）", case_15_3_6},
    {"15.3.8", "综合案例：线程安全的日志系统", case_15_3_8},
    {"15.4.3", "案例展示：wait_for 两种结果", case_15_4_3},
    {"15.4.5", "综合案例：生产者-消费者队列", case_15_4_5},
    {"15.5.3", "atomic 使用示例", case_15_5_3},
    {"15.5.6", "综合案例：无锁任务分配器", case_15_5_6},
    {"15.6.3", "async 和 future 简单案例", case_15_6_3},
    {"15.6.4", "多个异步任务", case_15_6_4},
    {"15.6.5", "promise 与 future", case_15_6_5},
    {"15.7.2", "shared_mutex 读写锁", case_15_7_2},
    {"15.7.5", "综合案例：线程安全的配置中心", case_15_7_5},
};

static void printMenu() {
    std::cout << "\n========== 第 15 章 线程和锁 案例菜单 ==========\n";
    for (size_t i = 0; i < sizeof(kCases) / sizeof(kCases[0]); ++i) {
        std::cout << "  [" << i + 1 << "] " << kCases[i].id << "  "
                  << kCases[i].title << "\n";
    }
    std::cout << "输入编号/序号运行案例，a=全部运行, q=退出: \n";
}

int main(int argc, char** argv) {
    // 1) 有命令行参数：把 argv[1] 与 kCases[].id 做前缀匹配，命中即运行该案例
    if (argc > 1) {
        std::string arg = argv[1];
        for (const auto& c : kCases) {
            if (arg == c.id ||
                (arg.size() >= 1 && std::string(c.id).rfind(arg, 0) == 0)) {
                std::cout << "---------- 案例 " << c.id << " " << c.title
                          << " ----------\n";
                c.fn();
                return 0;
            }
        }
        std::cout << "未找到匹配 \"" << arg << "\" 的案例。可用案例:\n";
        printMenu();
        return 1;
    }

    // 2) 无参数：交互菜单
    printMenu();
    std::string line;
    while (std::cout << "> ", std::getline(std::cin, line)) {
        if (line == "q") break;
        if (line == "a") {
            for (const auto& c : kCases) {
                std::cout << "---------- 案例 " << c.id << " " << c.title
                          << " ----------\n";
                c.fn();
            }
            std::cout << "全部案例运行完毕。\n";
            printMenu();
            continue;
        }
        bool matched = false;
        if (!line.empty()) {
            // 支持序号或 id（含前缀）匹配
            for (size_t i = 0; i < sizeof(kCases) / sizeof(kCases[0]); ++i) {
                std::string idx = std::to_string(i + 1);
                if (line == idx || line == kCases[i].id ||
                    std::string(kCases[i].id).rfind(line, 0) == 0) {
                    std::cout << "---------- 案例 " << kCases[i].id << " "
                              << kCases[i].title << " ----------\n";
                    kCases[i].fn();
                    matched = true;
                    break;
                }
            }
        }
        if (!matched) {
            std::cout << "无效输入。\n";
            printMenu();
        }
    }
    std::cout << "再见。\n";
    return 0;
}

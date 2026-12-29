// common::log — 日志库使用示例（可直接运行）
//
// 演示：分级输出、宏用法、多线程并发写、文件落盘与按大小滚动、动态调级别、Flush
// 编译运行（在 common 目录下）：
//   cmake -S . -B build -DCMAKE_BUILD_TYPE=Release && cmake --build build -j
//   ./build/examples/common_example_log

#include "log/log.h"

#include <atomic>
#include <chrono>
#include <fstream>
#include <iostream>
#include <thread>
#include <vector>

// 文件系统遍历：用来统计/读取滚动产生的日志文件
#include <filesystem>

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
    namespace fs = std::filesystem;
    const std::string dir = "/tmp/common_log_demo";      // 演示用日志目录（临时区）
    const std::string path = dir + "/app.log";

    fs::remove_all(dir);                                 // 先清掉上次运行留下的文件，保证断言干净

    // -----------------------------------------------------------------------
    // 1. 初始化：控制台 + 文件双输出，文件上限 4KB、最多留 3 个滚动档（演示加速）
    // -----------------------------------------------------------------------
    std::cout << "=== 1. 初始化与分级输出 ===\n";
    clog::LogConfig cfg;
    cfg.level        = clog::LogLevel::Trace;            // 全级别放行
    cfg.console      = true;                             // 同时打到控制台
    cfg.file_enabled = true;                             // 写文件
    cfg.file_path    = path;                             // 日志文件位置
    cfg.max_file_size = 4 * 1024;                        // 4KB 就滚动（真实项目一般 10MB）
    cfg.max_files    = 3;                                // 最多 3 个历史档
    clog::Logger::Instance().Init(cfg);

    // 五个级别的宏用法：流式拼接，自动带文件名与行号
    CLOG_TRACE("这是 Trace，最细的流程跟踪");
    CLOG_DEBUG("这是 Debug，调试信息 count=" << 42);
    CLOG_INFO("这是 Info，程序正常推进");
    CLOG_WARN("这是 Warn，有隐患但不致命，重试次数=" << 2);
    CLOG_ERROR("这是 Error，本次操作失败 err=" << -1);

    clog::Logger::Instance().Flush();                    // 等队列全部落盘
    CHECK(fs::exists(path));                             // 文件已经产生

    // -----------------------------------------------------------------------
    // 2. 多线程并发打日志：行不串、行数不少
    // -----------------------------------------------------------------------
    std::cout << "=== 2. 多线程并发写 ===\n";
    {
        constexpr int kThreads = 4;                      // 4 个线程
        constexpr int kPerThread = 100;                  // 每线程 100 条
        std::vector<std::thread> workers;
        for (int t = 0; t < kThreads; ++t) {
            workers.emplace_back([t] {                   // 各线程并发投递日志
                for (int i = 0; i < kPerThread; ++i) {
                    CLOG_DEBUG("worker=" << t << " seq=" << i);
                }
            });
        }
        for (auto& w : workers) w.join();                // 等所有投递完成
    }
    clog::Logger::Instance().Flush();                    // 等后台线程写完（断言文件的前提）

    // 统计所有滚动文件的总行数：滚动会删最老的档，存得下的只有
    // "当前 + 3 个历史档"约 4 x 4KB 的内容，按每行约 70 字节估算下限 150 行
    int total_lines = 0;
    for (const auto& e : fs::directory_iterator(dir)) {  // 遍历目录里的所有日志文件
        std::ifstream in(e.path());
        std::string line;
        while (std::getline(in, line)) total_lines++;    // 逐行计数
    }
    CHECK(total_lines >= 150);                           // 容量内的日志一条不少
    std::cout << "  日志总行数 = " << total_lines << "（滚动删除了更早的超量日志，属预期行为）\n";

    // -----------------------------------------------------------------------
    // 3. 按大小滚动：4KB 上限 + 400 条日志必然滚出多个档；且档数不超过 max_files+1
    // -----------------------------------------------------------------------
    std::cout << "=== 3. 滚动清理 ===\n";
    int file_count = 0;
    for (const auto& e : fs::directory_iterator(dir)) {
        (void)e;
        file_count++;
    }
    std::cout << "  日志文件数 = " << file_count << "（当前 1 个 + 滚动 3 个上限）\n";
    CHECK(file_count >= 2);                              // 确实滚动过
    CHECK(file_count <= cfg.max_files + 1);              // 没超上限（老的被自动清掉）

    // -----------------------------------------------------------------------
    // 4. 动态调级别：调到 Warn 后 Trace/Debug 被过滤
    // -----------------------------------------------------------------------
    std::cout << "=== 4. 动态调整级别 ===\n";
    clog::Logger::Instance().SetLevel(clog::LogLevel::Warn);
    CHECK(!clog::Logger::Instance().Enabled(clog::LogLevel::Debug));  // Debug 被关
    CHECK(clog::Logger::Instance().Enabled(clog::LogLevel::Error));   // Error 仍开
    CLOG_DEBUG("这条 Debug 不应该出现（已被级别过滤）");
    CLOG_WARN("调级后 Warn 仍然输出");
    clog::Logger::Instance().Flush();

    std::cout << "########## common::log 示例 " << (failed == 0 ? "ALL PASS" : "FAILED")
              << " ##########\n";
    return failed == 0 ? 0 : 1;
}

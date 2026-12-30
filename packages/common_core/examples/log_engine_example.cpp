// clog::LogEngine — 进程级结构化日志引擎使用示例（可直接运行）
//
// 演示：Configure 配置、sink 回调收集日志、级别过滤、注销 sink、
//       文件按大小滚动、非法配置的边界返回值
// 编译运行（在 common_core 目录下）：
//   cmake --preset min && cmake --build --preset min
//   ./build/min/examples/common_example_log_engine

#include "log/log_engine.h"

#include <algorithm>
#include <cstdio>
#include <iostream>
#include <mutex>
#include <string>
#include <vector>

#include "base/platform.h"
#include "base/status.h"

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
    using clog::LogEngine;
    using clog::LogEngineConfig;
    using clog::LogLevel;
    using common::Errc;
    namespace platform = common::platform;

    // 每次运行用独立目录，避免上次运行的滚动文件干扰断言
    const std::string dir = "/tmp/common_log_engine_demo_" + std::to_string(platform::wall_ms());
    platform::make_dirs(dir);

    // -----------------------------------------------------------------------
    // 1. Configure + sink：写三条日志，sink 按序收到（同步模式，时序确定）
    // -----------------------------------------------------------------------
    std::cout << "=== 1. sink 收集日志 ===\n";
    LogEngineConfig cfg;
    cfg.level = LogLevel::Debug;
    cfg.console = false;  // 示例不刷屏
    cfg.file_path = "";   // 本节不写文件
    cfg.async = false;    // 同步落盘：sink 在调用线程执行，断言时序确定
    CHECK(LogEngine::Instance().Configure(cfg).ok());

    std::mutex records_mtx;
    std::vector<std::string> records;  // "level|message"
    uint64_t sink_id = LogEngine::Instance().AddSink([&](const clog::LogRecord& r) {
        std::lock_guard<std::mutex> lk(records_mtx);
        records.push_back(std::to_string(static_cast<int>(r.level)) + "|" + r.message);
    });
    CHECK(sink_id >= 1);

    LogEngine::Instance().Writef(LogLevel::Info, "demo", __FILE__, __LINE__, "hello %s", "world");
    LogEngine::Instance().Write(LogLevel::Warn, "demo", __FILE__, __LINE__, "disk almost full");
    LogEngine::Instance().Write(LogLevel::Error, "demo", nullptr, 0, "boom");
    CHECK(LogEngine::Instance().Flush(2000).ok());  // 等全部记录交给 sink/文件
    CHECK(records.size() == 3);
    CHECK(records[0] == "2|hello world");       // Info
    CHECK(records[1] == "3|disk almost full");  // Warn
    CHECK(records[2] == "4|boom");              // Error

    // -----------------------------------------------------------------------
    // 2. 级别过滤：级别调到 Warn 后 Info 被丢弃，Warn 照常
    // -----------------------------------------------------------------------
    std::cout << "=== 2. 级别过滤 ===\n";
    LogEngine::Instance().SetLevel(LogLevel::Warn);
    LogEngine::Instance().Write(LogLevel::Info, "demo", __FILE__, __LINE__, "you cannot see me");
    LogEngine::Instance().Flush(2000);
    {
        std::lock_guard<std::mutex> lk(records_mtx);
        CHECK(records.size() == 3);  // Info 被 Filter 掉
        CHECK(records.back() == "4|boom");  // 原有三条未受影响
    }
    LogEngine::Instance().Write(LogLevel::Warn, "demo", __FILE__, __LINE__, "still visible");
    LogEngine::Instance().Flush(2000);
    {
        std::lock_guard<std::mutex> lk(records_mtx);
        CHECK(records.size() == 4);
        CHECK(records.back() == "3|still visible");
    }
    LogEngine::Instance().SetLevel(LogLevel::Debug);  // 恢复

    // -----------------------------------------------------------------------
    // 3. 注销 sink：RemoveSink 后不再收到；重复注销返回 kNotFound
    // -----------------------------------------------------------------------
    std::cout << "=== 3. 注销 sink ===\n";
    CHECK(LogEngine::Instance().RemoveSink(sink_id).ok());
    CHECK(LogEngine::Instance().RemoveSink(sink_id).code() == Errc::kNotFound);
    LogEngine::Instance().Write(LogLevel::Info, "demo", __FILE__, __LINE__, "after remove");
    LogEngine::Instance().Flush(2000);
    {
        std::lock_guard<std::mutex> lk(records_mtx);
        CHECK(records.size() == 4);  // 计数不变：sink 已注销
    }

    // -----------------------------------------------------------------------
    // 4. 文件与按大小滚动：超限后出现 run.log.1 / run.log.2（max_files=2）
    // -----------------------------------------------------------------------
    std::cout << "=== 4. 文件滚动 ===\n";
    LogEngineConfig roll_cfg;
    roll_cfg.level = LogLevel::Debug;
    roll_cfg.console = false;
    roll_cfg.file_path = dir + "/run.log";
    roll_cfg.max_file_bytes = 256;
    roll_cfg.max_files = 2;
    roll_cfg.async = false;
    CHECK(LogEngine::Instance().Configure(roll_cfg).ok());
    for (int i = 0; i < 30; ++i) {
        LogEngine::Instance().Writef(LogLevel::Info, "roll", __FILE__, __LINE__,
                                     "line %02d 012345678901234567890123456789", i);
    }
    LogEngine::Instance().Flush(2000);
    CHECK(platform::file_exists(dir + "/run.log"));
    CHECK(platform::file_exists(dir + "/run.log.1"));
    CHECK(platform::file_exists(dir + "/run.log.2"));

    // -----------------------------------------------------------------------
    // 5. 边界：级别越界返回 kInvalidArg；文件打不开返回 kIo
    // -----------------------------------------------------------------------
    std::cout << "=== 5. 边界返回值 ===\n";
    LogEngineConfig bad_level;
    bad_level.level = static_cast<LogLevel>(99);
    CHECK(LogEngine::Instance().Configure(bad_level).code() == Errc::kInvalidArg);

    // 先造一个普通文件，再拿它当"父目录"，文件必然打不开
    const std::string block_file = dir + "/not_a_dir";
    if (std::FILE* f = platform::fopen_utf8(block_file, "w")) {
        std::fputs("x", f);
        std::fclose(f);
    }
    LogEngineConfig bad_file;
    bad_file.level = LogLevel::Info;
    bad_file.console = false;
    bad_file.file_path = block_file + "/sub/run.log";
    CHECK(LogEngine::Instance().Configure(bad_file).code() == Errc::kIo);

    // 退出前恢复未配置状态（实例永不析构，需要显式 Shutdown）
    CHECK(LogEngine::Instance().Shutdown().ok());

    std::cout << "########## common::log_engine 示例 " << (failed == 0 ? "ALL PASS" : "FAILED")
              << " ##########\n";
    return failed == 0 ? 0 : 1;
}

// yc.log — clog::Logger 分级 / 并发 / 滚动 / 级别调整单元测试
#include "log/log.h"

#include <filesystem>
#include <fstream>
#include <string>
#include <thread>
#include <vector>

#include "yc_test.h"

YC_TEST(log, init_levels_and_file_output) {
  namespace fs = std::filesystem;
  const std::string dir = "/tmp/common_log_test";
  const std::string path = dir + "/app.log";
  fs::remove_all(dir);

  clog::LogConfig cfg;
  cfg.level = clog::LogLevel::Trace;
  cfg.console = false;
  cfg.file_enabled = true;
  cfg.file_path = path;
  cfg.max_file_size = 4 * 1024;
  cfg.max_files = 3;
  clog::Logger::Instance().Init(cfg);

  CLOG_TRACE("trace line");
  CLOG_DEBUG("debug line");
  CLOG_INFO("info line");
  CLOG_WARN("warn line");
  CLOG_ERROR("error line");
  clog::Logger::Instance().Flush();
  YC_EXPECT_TRUE(fs::exists(path));

  // 多线程并发写：行不串、Flush 后总数不少（滚动会删最老的档，只断下限）
  constexpr int kThreads = 4;
  constexpr int kPerThread = 100;
  std::vector<std::thread> workers;
  for (int t = 0; t < kThreads; ++t) {
    workers.emplace_back([t] {
      for (int i = 0; i < kPerThread; ++i) CLOG_DEBUG("worker=" << t << " seq=" << i);
    });
  }
  for (auto& w : workers) w.join();
  clog::Logger::Instance().Flush();
  int total_lines = 0;
  for (const auto& e : fs::directory_iterator(dir)) {
    std::ifstream in(e.path());
    std::string line;
    while (std::getline(in, line)) total_lines++;
  }
  YC_EXPECT_GE(total_lines, 150);
}

YC_TEST(log, rolling_caps_file_count) {
  namespace fs = std::filesystem;
  const std::string dir = "/tmp/common_log_test";
  int file_count = 0;
  for (const auto& e : fs::directory_iterator(dir)) {
    (void)e;
    file_count++;
  }
  YC_EXPECT_GE(file_count, 2);   // 确实滚动过
  YC_EXPECT_LE(file_count, 4);   // 当前 1 个 + max_files 3 个上限
}

YC_TEST(log, set_level_filters) {
  auto& logger = clog::Logger::Instance();
  logger.SetLevel(clog::LogLevel::Warn);
  YC_EXPECT_FALSE(logger.Enabled(clog::LogLevel::Debug));
  YC_EXPECT_TRUE(logger.Enabled(clog::LogLevel::Error));
  CLOG_DEBUG("filtered");
  CLOG_WARN("kept");
  logger.Flush();
}

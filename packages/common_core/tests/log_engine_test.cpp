// yc.log_engine — clog::LogEngine sink / 级别 / 滚动 / 边界单元测试
// 注意：LogEngine 是进程级单例，用例间通过独立目录 + 每次 Configure 隔离
#include "base/platform.h"
#include "base/status.h"
#include "log/log_engine.h"

#include <cstdio>
#include <mutex>
#include <string>
#include <vector>

#include "yc_test.h"

namespace {
// 供 UniqueDir 区分同毫秒内的多个用例（测试进程内单调递增即可）
int CaseSeq() {
  static int n = 0;
  return ++n;
}
std::string UniqueDir() {
  return "/tmp/common_log_engine_test_" + std::to_string(common::platform::wall_ms()) + "_" +
         std::to_string(CaseSeq());
}
}  // namespace

YC_TEST(log_engine, sink_receives_records_in_order) {
  auto& engine = clog::LogEngine::Instance();
  clog::LogEngineConfig cfg;
  cfg.level = clog::LogLevel::Debug;
  cfg.console = false;
  cfg.async = false;
  YC_EXPECT_TRUE(engine.Configure(cfg).ok());

  std::mutex mtx;
  std::vector<std::string> records;
  const uint64_t sink_id = engine.AddSink([&](const clog::LogRecord& r) {
    std::lock_guard<std::mutex> lk(mtx);
    records.push_back(std::to_string(static_cast<int>(r.level)) + "|" + r.message);
  });
  YC_EXPECT_GE(sink_id, 1u);

  engine.Writef(clog::LogLevel::Info, "t", __FILE__, __LINE__, "hello %s", "world");
  engine.Write(clog::LogLevel::Error, "t", nullptr, 0, "boom");
  YC_EXPECT_TRUE(engine.Flush(2000).ok());
  YC_EXPECT_EQ(records.size(), 2u);
  YC_ASSERT_EQ(records[0], "2|hello world");
  YC_ASSERT_EQ(records[1], "4|boom");

  // 级别过滤：调到 Warn 后 Info 不再送达
  engine.SetLevel(clog::LogLevel::Warn);
  engine.Write(clog::LogLevel::Info, "t", __FILE__, __LINE__, "filtered");
  engine.Flush(2000);
  YC_EXPECT_EQ(records.size(), 2u);
  engine.SetLevel(clog::LogLevel::Debug);

  // 注销后不再收到；重复注销 kNotFound
  YC_EXPECT_TRUE(engine.RemoveSink(sink_id).ok());
  YC_EXPECT_TRUE(engine.RemoveSink(sink_id).code() == common::Errc::kNotFound);
  engine.Write(clog::LogLevel::Info, "t", __FILE__, __LINE__, "after remove");
  engine.Flush(2000);
  YC_EXPECT_EQ(records.size(), 2u);
}

YC_TEST(log_engine, file_rolling) {
  auto& engine = clog::LogEngine::Instance();
  const std::string dir = UniqueDir();
  common::platform::make_dirs(dir);
  clog::LogEngineConfig cfg;
  cfg.level = clog::LogLevel::Debug;
  cfg.console = false;
  cfg.file_path = dir + "/run.log";
  cfg.max_file_bytes = 256;
  cfg.max_files = 2;
  cfg.async = false;
  YC_EXPECT_TRUE(engine.Configure(cfg).ok());
  for (int i = 0; i < 30; ++i) {
    engine.Writef(clog::LogLevel::Info, "roll", __FILE__, __LINE__,
                  "line %02d 012345678901234567890123456789", i);
  }
  YC_EXPECT_TRUE(engine.Flush(2000).ok());
  YC_EXPECT_TRUE(common::platform::file_exists(dir + "/run.log"));
  YC_EXPECT_TRUE(common::platform::file_exists(dir + "/run.log.1"));
  YC_EXPECT_TRUE(common::platform::file_exists(dir + "/run.log.2"));
  engine.Shutdown();
}

YC_TEST(log_engine, config_boundaries) {
  auto& engine = clog::LogEngine::Instance();
  clog::LogEngineConfig bad_level;
  bad_level.level = static_cast<clog::LogLevel>(99);
  YC_EXPECT_TRUE(engine.Configure(bad_level).code() == common::Errc::kInvalidArg);

  const std::string dir = UniqueDir();
  common::platform::make_dirs(dir);
  const std::string block_file = dir + "/not_a_dir";
  if (std::FILE* f = common::platform::fopen_utf8(block_file, "w")) {
    std::fputs("x", f);
    std::fclose(f);
  }
  clog::LogEngineConfig bad_file;
  bad_file.level = clog::LogLevel::Info;
  bad_file.console = false;
  bad_file.file_path = block_file + "/sub/run.log";
  YC_EXPECT_TRUE(engine.Configure(bad_file).code() == common::Errc::kIo);
  YC_EXPECT_TRUE(engine.Shutdown().ok());
}

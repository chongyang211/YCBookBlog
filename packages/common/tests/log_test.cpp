// log 测试：级别过滤、sink、文件滚动、异步 flush、sink 内写日志不递归
//
// 日志是进程级状态：每个用例结束前恢复成 main.cpp 设定的同步 WARN 配置。
#include <atomic>
#include <filesystem>
#include <fstream>
#include <mutex>
#include <sstream>
#include <string>
#include <thread>
#include <vector>

#include "test_util.h"
#include "yc_test.h"

namespace {

struct SinkLog {
  std::mutex mu;
  std::vector<std::string> messages;
  std::vector<int32_t> levels;
  std::vector<std::string> tags;
  std::vector<std::string> files;
  std::atomic<int> n{0};
  static void YC_CALL on(const yc_log_record* r, void* u) {
    auto* s = static_cast<SinkLog*>(u);
    {
      std::lock_guard<std::mutex> g(s->mu);
      s->messages.emplace_back(r->message);
      s->levels.push_back(r->level);
      s->tags.emplace_back(r->tag);
      s->files.emplace_back(r->file);
    }
    s->n++;
  }
};

void configure(int32_t level, int32_t async, const char* file = nullptr, uint64_t max_bytes = 0, int32_t max_files = 3) {
  yc_log_config cfg;
  yc_log_config_init(&cfg);
  cfg.level = level;
  cfg.async = async;
  cfg.console = 0;
  cfg.file_path = file;
  cfg.max_file_bytes = max_bytes;
  cfg.max_files = max_files;
  yc_log_init(&cfg);
}

void restore() {
  yc_log_shutdown();
  yc_log_config cfg;
  yc_log_config_init(&cfg);
  cfg.level = YC_LOG_WARN;
  cfg.async = 0;
  yc_log_init(&cfg);
}

std::string read_all(const std::string& path) {
  std::ifstream f(path, std::ios::binary);
  std::stringstream ss;
  ss << f.rdbuf();
  return ss.str();
}

}  // namespace

YC_TEST(log, config_defaults_and_validation) {
  yc_log_config cfg;
  yc_log_config_init(&cfg);
  YC_EXPECT_EQ(cfg.struct_size, uint32_t(sizeof(cfg)));
  YC_EXPECT_EQ(cfg.level, YC_LOG_INFO);
  YC_EXPECT_EQ(cfg.console, 1);
  YC_EXPECT_EQ(cfg.max_files, 5);
  YC_EXPECT_EQ(cfg.async, 1);
  cfg.level = 99;
  YC_EXPECT_EQ(yc_log_init(&cfg), YC_E_INVALID_ARG);
  yc_log_config_init(&cfg);
  cfg.struct_size = 8;
  YC_EXPECT_EQ(yc_log_init(&cfg), YC_E_INVALID_ARG);
  YC_EXPECT_EQ(yc_log_set_level(-1), YC_E_INVALID_ARG);
  YC_EXPECT_EQ(yc_log_set_level(6), YC_E_INVALID_ARG);
  YC_EXPECT_EQ(yc_log_add_sink(nullptr, nullptr, nullptr), YC_E_INVALID_ARG);
  YC_EXPECT_EQ(yc_log_remove_sink(987654), YC_E_NOT_FOUND);
}

YC_TEST(log, level_filter_and_sink_fields) {
  configure(YC_LOG_INFO, 0);
  SinkLog s;
  uint64_t id = 0;
  YC_ASSERT_EQ(yc_log_add_sink(SinkLog::on, &s, &id), YC_OK);
  yc_log_write(YC_LOG_DEBUG, "t", "/a/b/x.cpp", 1, "hidden");
  yc_log_write(YC_LOG_INFO, "tag", "/a/b/x.cpp", 42, "line1\nline2");
  YC_LOGW("w", "fmt %d %s", 7, "ok");
  yc_log_write(YC_LOG_ERROR, nullptr, nullptr, 0, nullptr);
  yc_log_write(YC_LOG_OFF, "t", nullptr, 0, "off is not a level");
  yc_log_write(77, "t", nullptr, 0, "bad level");
  YC_ASSERT_EQ(s.n.load(), 3);
  YC_EXPECT_EQ(s.messages[0], std::string("line1 line2"));
  YC_EXPECT_EQ(s.tags[0], std::string("tag"));
  YC_EXPECT_EQ(s.files[0], std::string("x.cpp"));
  YC_EXPECT_EQ(s.messages[1], std::string("fmt 7 ok"));
  YC_EXPECT_EQ(s.levels[1], YC_LOG_WARN);
  YC_EXPECT_EQ(s.tags[2], std::string());
  YC_EXPECT_EQ(s.messages[2], std::string());
  YC_EXPECT_EQ(yc_log_set_level(YC_LOG_ERROR), YC_OK);
  YC_EXPECT_EQ(yc_log_get_level(), YC_LOG_ERROR);
  yc_log_write(YC_LOG_WARN, "t", nullptr, 0, "filtered");
  YC_EXPECT_EQ(s.n.load(), 3);
  YC_EXPECT_EQ(yc_log_remove_sink(id), YC_OK);
  yc_log_write(YC_LOG_ERROR, "t", nullptr, 0, "after remove");
  YC_EXPECT_EQ(s.n.load(), 3);
  restore();
}

YC_TEST(log, long_message_formatting) {
  configure(YC_LOG_INFO, 0);
  SinkLog s;
  uint64_t id = 0;
  yc_log_add_sink(SinkLog::on, &s, &id);
  const std::string big(5000, 'x');
  yc_log_writef(YC_LOG_INFO, "t", nullptr, 0, "[%s]", big.c_str());
  YC_ASSERT_EQ(s.n.load(), 1);
  YC_EXPECT_EQ(s.messages[0].size(), big.size() + 2);
  yc_log_remove_sink(id);
  restore();
}

YC_TEST(log, file_output_and_rotation) {
  yc_test::TempDir dir;
  const std::string path = dir.file("logs/app.log");
  configure(YC_LOG_INFO, 0, path.c_str(), 2000, 2);
  for (int i = 0; i < 200; ++i) yc_log_writef(YC_LOG_INFO, "rot", nullptr, 0, "record %03d padding padding", i);
  YC_EXPECT_EQ(yc_log_flush(1000), YC_OK);
  YC_EXPECT_TRUE(std::filesystem::exists(path));
  YC_EXPECT_TRUE(std::filesystem::exists(path + ".1"));
  YC_EXPECT_TRUE(std::filesystem::exists(path + ".2"));
  YC_EXPECT_FALSE(std::filesystem::exists(path + ".3"));
  YC_EXPECT_LE(std::filesystem::file_size(path), uintmax_t(2000));
  const std::string last = read_all(path);
  YC_EXPECT_TRUE(last.find("record 199") != std::string::npos);
  YC_EXPECT_TRUE(last.find("[rot]") != std::string::npos);
  restore();
}

YC_TEST(log, bad_file_path_returns_io_but_keeps_other_config) {
  yc_test::TempDir dir;
  const std::string blocker = dir.file("blocker");
  { std::ofstream f(blocker); f << "x"; }
  yc_log_config cfg;
  yc_log_config_init(&cfg);
  cfg.async = 0;
  cfg.console = 0;
  cfg.level = YC_LOG_DEBUG;
  const std::string bad = blocker + "/sub/app.log";  // 父路径是文件，无法创建
  cfg.file_path = bad.c_str();
  YC_EXPECT_EQ(yc_log_init(&cfg), YC_E_IO);
  YC_EXPECT_EQ(yc_log_get_level(), YC_LOG_DEBUG);
  restore();
}

#ifndef YC_TEST_NO_THREADS
YC_TEST(log, async_flush_delivers_everything_from_many_threads) {
  yc_test::TempDir dir;
  const std::string path = dir.file("async.log");
  configure(YC_LOG_INFO, 1, path.c_str());
  SinkLog s;
  uint64_t id = 0;
  yc_log_add_sink(SinkLog::on, &s, &id);
  std::vector<std::thread> ts;
  for (int t = 0; t < 4; ++t) {
    ts.emplace_back([t] {
      for (int i = 0; i < 500; ++i) yc_log_writef(YC_LOG_INFO, "mt", nullptr, 0, "t%d i%d", t, i);
    });
  }
  for (auto& t : ts) t.join();
  YC_EXPECT_EQ(yc_log_flush(5000), YC_OK);
  YC_EXPECT_EQ(s.n.load(), 2000);
  const std::string text = read_all(path);
  size_t lines = 0;
  for (char c : text) lines += c == '\n';
  YC_EXPECT_EQ(lines, size_t(2000));
  yc_log_remove_sink(id);
  restore();
}

YC_TEST(log, async_sink_runs_on_background_thread) {
  configure(YC_LOG_INFO, 1);
  struct Ctx {
    std::thread::id caller = std::this_thread::get_id();
    std::atomic<int> on_caller{0};
    std::atomic<int> n{0};
  } ctx;
  auto fn = [](const yc_log_record*, void* u) {
    auto* c = static_cast<Ctx*>(u);
    if (std::this_thread::get_id() == c->caller) c->on_caller++;
    c->n++;
  };
  uint64_t id = 0;
  yc_log_add_sink(fn, &ctx, &id);
  for (int i = 0; i < 10; ++i) yc_log_write(YC_LOG_INFO, "a", nullptr, 0, "m");
  YC_EXPECT_EQ(yc_log_flush(-1), YC_OK);
  YC_EXPECT_EQ(ctx.n.load(), 10);
  YC_EXPECT_EQ(ctx.on_caller.load(), 0);
  yc_log_remove_sink(id);
  restore();
}

YC_TEST(log, remove_sink_waits_for_inflight_call) {
  configure(YC_LOG_INFO, 0);
  struct Ctx {
    std::atomic<bool> entered{false};
    std::atomic<bool> done{false};
  } ctx;
  auto slow = [](const yc_log_record*, void* u) {
    auto* c = static_cast<Ctx*>(u);
    c->entered = true;
    std::this_thread::sleep_for(std::chrono::milliseconds(80));
    c->done = true;
  };
  uint64_t id = 0;
  yc_log_add_sink(slow, &ctx, &id);
  std::thread t([] { yc_log_write(YC_LOG_INFO, "s", nullptr, 0, "slow"); });
  YC_ASSERT_TRUE(yc_test::wait_until([&] { return ctx.entered.load(); }));
  YC_EXPECT_EQ(yc_log_remove_sink(id), YC_OK);
  YC_EXPECT_TRUE(ctx.done.load());
  t.join();
  restore();
}
#endif

YC_TEST(log, logging_inside_sink_does_not_recurse) {
  configure(YC_LOG_INFO, 0);
  struct Ctx {
    std::atomic<int> n{0};
    int32_t init_rc = 0;
  } ctx;
  auto fn = [](const yc_log_record*, void* u) {
    auto* c = static_cast<Ctx*>(u);
    c->n++;
    yc_log_write(YC_LOG_INFO, "inner", nullptr, 0, "from sink");  // 不应再转发给 sink
    c->init_rc = yc_log_init(nullptr);                            // sink 内禁止重配
  };
  uint64_t id = 0;
  yc_log_add_sink(fn, &ctx, &id);
  yc_log_write(YC_LOG_INFO, "outer", nullptr, 0, "trigger");
  YC_EXPECT_EQ(ctx.n.load(), 1);
  YC_EXPECT_EQ(ctx.init_rc, YC_E_STATE);
  yc_log_remove_sink(id);
  restore();
}

YC_TEST(log, remove_self_inside_sink) {
  configure(YC_LOG_INFO, 0);
  struct Ctx {
    uint64_t id = 0;
    int calls = 0;
    int32_t rc = 1;
  } ctx;
  auto fn = [](const yc_log_record*, void* u) {
    auto* c = static_cast<Ctx*>(u);
    c->calls++;
    c->rc = yc_log_remove_sink(c->id);
  };
  yc_log_add_sink(fn, &ctx, &ctx.id);
  yc_log_write(YC_LOG_INFO, "x", nullptr, 0, "1");
  yc_log_write(YC_LOG_INFO, "x", nullptr, 0, "2");
  YC_EXPECT_EQ(ctx.calls, 1);
  YC_EXPECT_EQ(ctx.rc, YC_OK);
  restore();
}

YC_TEST(log, shutdown_removes_sinks_and_resets_level) {
  configure(YC_LOG_DEBUG, 0);
  SinkLog s;
  uint64_t id = 0;
  yc_log_add_sink(SinkLog::on, &s, &id);
  yc_log_shutdown();
  YC_EXPECT_EQ(yc_log_get_level(), YC_LOG_INFO);
  yc_log_set_level(YC_LOG_OFF);  // 未初始化状态默认写 stderr，这里关掉避免刷屏
  yc_log_write(YC_LOG_ERROR, "x", nullptr, 0, "after shutdown");
  YC_EXPECT_EQ(s.n.load(), 0);
  YC_EXPECT_EQ(yc_log_remove_sink(id), YC_E_NOT_FOUND);
  restore();
}

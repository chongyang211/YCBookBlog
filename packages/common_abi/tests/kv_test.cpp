// kv 测试：读写、持久化、前缀遍历、整理、损坏尾部恢复、重复打开
#include <filesystem>
#include <fstream>
#include <string>
#include <thread>
#include <vector>

#include "test_util.h"
#include "yc_test.h"

namespace {

std::string kv_get(yc_kv* kv, const std::string& k) {
  void* p = nullptr;
  size_t n = 0;
  if (yc_kv_get(kv, k.c_str(), &p, &n) != YC_OK) return "<none>";
  std::string s(static_cast<const char*>(p), n);
  yc_free(p);
  return s;
}

int32_t kv_put(yc_kv* kv, const std::string& k, const std::string& v) {
  return yc_kv_put(kv, k.c_str(), v.data(), v.size());
}

uintmax_t log_size(const yc_test::TempDir& d) { return std::filesystem::file_size(d.file("yc_kv.log")); }

}  // namespace

YC_TEST(kv, put_get_remove_and_reopen) {
  yc_test::TempDir dir;
  yc_kv* kv = nullptr;
  YC_ASSERT_EQ(yc_kv_open(dir.path().c_str(), &kv), YC_OK);
  YC_EXPECT_EQ(kv_put(kv, "a", "1"), YC_OK);
  YC_EXPECT_EQ(kv_put(kv, "b", std::string("\0bin\xff", 5)), YC_OK);
  YC_EXPECT_EQ(kv_put(kv, "empty", ""), YC_OK);
  YC_EXPECT_EQ(kv_put(kv, "a", "2"), YC_OK);
  YC_EXPECT_EQ(kv_put(kv, "del", "x"), YC_OK);
  YC_EXPECT_EQ(yc_kv_remove(kv, "del"), YC_OK);
  YC_EXPECT_EQ(yc_kv_remove(kv, "del"), YC_E_NOT_FOUND);
  YC_EXPECT_EQ(yc_kv_count(kv), 3);
  YC_EXPECT_EQ(yc_kv_close(kv), YC_OK);

  YC_ASSERT_EQ(yc_kv_open(dir.path().c_str(), &kv), YC_OK);
  YC_EXPECT_EQ(kv_get(kv, "a"), std::string("2"));
  YC_EXPECT_EQ(kv_get(kv, "b"), std::string("\0bin\xff", 5));
  YC_EXPECT_EQ(kv_get(kv, "empty"), std::string());
  YC_EXPECT_EQ(kv_get(kv, "del"), std::string("<none>"));
  YC_EXPECT_EQ(yc_kv_contains(kv, "a"), 1);
  YC_EXPECT_EQ(yc_kv_contains(kv, "del"), 0);
  char* text = nullptr;
  YC_EXPECT_EQ(yc_kv_get_string(kv, "a", &text), YC_OK);
  YC_EXPECT_STREQ(text, "2");
  yc_free(text);
  YC_EXPECT_EQ(yc_kv_get_string(kv, "nope", &text), YC_E_NOT_FOUND);
  YC_EXPECT_TRUE(text == nullptr);
  YC_EXPECT_EQ(yc_kv_sync(kv), YC_OK);
  yc_kv_close(kv);
}

YC_TEST(kv, invalid_arguments) {
  yc_test::TempDir dir;
  yc_kv* kv = nullptr;
  YC_EXPECT_EQ(yc_kv_open(nullptr, &kv), YC_E_INVALID_ARG);
  YC_EXPECT_EQ(yc_kv_open("", &kv), YC_E_INVALID_ARG);
  YC_ASSERT_EQ(yc_kv_open(dir.path().c_str(), &kv), YC_OK);
  YC_EXPECT_EQ(kv_put(kv, "", "x"), YC_E_INVALID_ARG);
  YC_EXPECT_EQ(kv_put(kv, std::string(1025, 'k'), "x"), YC_E_INVALID_ARG);
  YC_EXPECT_EQ(kv_put(kv, std::string(1024, 'k'), "x"), YC_OK);
  YC_EXPECT_EQ(yc_kv_put(kv, "k", nullptr, 3), YC_E_INVALID_ARG);
  YC_EXPECT_EQ(yc_kv_put(nullptr, "k", "v", 1), YC_E_INVALID_ARG);
  YC_EXPECT_EQ(yc_kv_count(nullptr), YC_E_INVALID_ARG);
  YC_EXPECT_EQ(yc_kv_contains(kv, nullptr), YC_E_INVALID_ARG);
  YC_EXPECT_EQ(yc_kv_close(nullptr), YC_E_INVALID_ARG);
  yc_kv_close(kv);
}

YC_TEST(kv, same_dir_cannot_open_twice) {
  yc_test::TempDir dir;
  yc_kv* a = nullptr;
  yc_kv* b = nullptr;
  YC_ASSERT_EQ(yc_kv_open(dir.path().c_str(), &a), YC_OK);
  YC_EXPECT_EQ(yc_kv_open(dir.path().c_str(), &b), YC_E_STATE);
  YC_EXPECT_EQ(yc_kv_open((dir.path() + "/").c_str(), &b), YC_E_STATE);  // 路径规范化
  yc_kv_close(a);
  YC_EXPECT_EQ(yc_kv_open(dir.path().c_str(), &b), YC_OK);
  yc_kv_close(b);
}

YC_TEST(kv, foreach_prefix_sorted_and_stop) {
  yc_test::TempDir dir;
  yc_kv* kv = nullptr;
  YC_ASSERT_EQ(yc_kv_open(dir.path().c_str(), &kv), YC_OK);
  for (const char* k : {"song.3", "song.1", "album.1", "song.2", "songx"}) kv_put(kv, k, k);
  struct Ctx {
    std::vector<std::string> keys;
    size_t limit = 100;
    yc_kv* kv;
  } ctx;
  ctx.kv = kv;
  auto visit = [](const char* key, const void*, size_t, void* u) -> int32_t {
    auto* c = static_cast<Ctx*>(u);
    c->keys.emplace_back(key);
    kv_put(c->kv, std::string("visited.") + key, "1");  // 回调里写库不死锁
    return c->keys.size() >= c->limit ? 1 : 0;
  };
  YC_EXPECT_EQ(yc_kv_foreach(kv, "song.", visit, &ctx), YC_OK);
  YC_ASSERT_EQ(ctx.keys.size(), size_t(3));
  YC_EXPECT_EQ(ctx.keys[0], std::string("song.1"));
  YC_EXPECT_EQ(ctx.keys[2], std::string("song.3"));
  ctx.keys.clear();
  ctx.limit = 2;
  YC_EXPECT_EQ(yc_kv_foreach(kv, nullptr, visit, &ctx), YC_OK);
  YC_EXPECT_EQ(ctx.keys.size(), size_t(2));
  YC_EXPECT_EQ(ctx.keys[0], std::string("album.1"));
  yc_kv_close(kv);
}

YC_TEST(kv, compact_shrinks_file_and_keeps_data) {
  yc_test::TempDir dir;
  yc_kv* kv = nullptr;
  YC_ASSERT_EQ(yc_kv_open(dir.path().c_str(), &kv), YC_OK);
  const std::string big(1000, 'v');
  for (int i = 0; i < 200; ++i) kv_put(kv, "same", big + std::to_string(i));
  kv_put(kv, "other", "o");
  const auto before = log_size(dir);
  YC_EXPECT_EQ(yc_kv_compact(kv), YC_OK);
  const auto after = log_size(dir);
  YC_EXPECT_LT(after, before / 10);
  YC_EXPECT_EQ(kv_get(kv, "same"), big + "199");
  kv_put(kv, "after", "compact");  // 整理后仍可追加
  yc_kv_close(kv);
  YC_ASSERT_EQ(yc_kv_open(dir.path().c_str(), &kv), YC_OK);
  YC_EXPECT_EQ(kv_get(kv, "same"), big + "199");
  YC_EXPECT_EQ(kv_get(kv, "after"), std::string("compact"));
  YC_EXPECT_EQ(yc_kv_count(kv), 3);
  yc_kv_close(kv);
}

YC_TEST(kv, auto_compact_when_garbage_dominates) {
  yc_test::TempDir dir;
  yc_kv* kv = nullptr;
  YC_ASSERT_EQ(yc_kv_open(dir.path().c_str(), &kv), YC_OK);
  const std::string big(64 * 1024, 'g');
  for (int i = 0; i < 40; ++i) kv_put(kv, "hot", big);  // 约 2.5MB 写入，垃圾 > 1MB 且过半
  yc_kv_close(kv);
  YC_EXPECT_LT(log_size(dir), uintmax_t(1) << 20);
}

YC_TEST(kv, damaged_tail_is_discarded) {
  yc_test::TempDir dir;
  yc_kv* kv = nullptr;
  YC_ASSERT_EQ(yc_kv_open(dir.path().c_str(), &kv), YC_OK);
  kv_put(kv, "good1", "a");
  kv_put(kv, "good2", "b");
  yc_kv_close(kv);
  const auto good_size = log_size(dir);
  {
    // 模拟崩溃：追加半条记录
    std::ofstream f(dir.file("yc_kv.log"), std::ios::binary | std::ios::app);
    const char half[] = {0x11, 0x22, 0x33, 0x44, 0x01, 0x05, 0x00};
    f.write(half, sizeof(half));
  }
  const int32_t saved = yc_log_get_level();
  yc_log_set_level(YC_LOG_OFF);  // 抑制预期中的 WARN
  YC_ASSERT_EQ(yc_kv_open(dir.path().c_str(), &kv), YC_OK);
  yc_log_set_level(saved);
  YC_EXPECT_EQ(kv_get(kv, "good1"), std::string("a"));
  YC_EXPECT_EQ(kv_get(kv, "good2"), std::string("b"));
  YC_EXPECT_EQ(log_size(dir), good_size);
  kv_put(kv, "good3", "c");
  yc_kv_close(kv);
  YC_ASSERT_EQ(yc_kv_open(dir.path().c_str(), &kv), YC_OK);
  YC_EXPECT_EQ(yc_kv_count(kv), 3);
  yc_kv_close(kv);
}

YC_TEST(kv, foreign_file_is_rejected) {
  yc_test::TempDir dir;
  {
    std::ofstream f(dir.file("yc_kv.log"), std::ios::binary);
    f << "this is not a kv file";
  }
  yc_kv* kv = nullptr;
  YC_EXPECT_EQ(yc_kv_open(dir.path().c_str(), &kv), YC_E_FORMAT);
  YC_EXPECT_TRUE(kv == nullptr);
  // 失败后目录占用应已释放：换成合法文件可以打开
  std::filesystem::remove(dir.file("yc_kv.log"));
  YC_EXPECT_EQ(yc_kv_open(dir.path().c_str(), &kv), YC_OK);
  yc_kv_close(kv);
}

YC_TEST(kv, utf8_directory_and_keys) {
  yc_test::TempDir dir;
  const std::string sub = dir.file("中文目录/数据");
  yc_kv* kv = nullptr;
  YC_ASSERT_EQ(yc_kv_open(sub.c_str(), &kv), YC_OK);
  YC_EXPECT_EQ(kv_put(kv, "歌曲.晴天", "周杰伦"), YC_OK);
  yc_kv_close(kv);
  YC_ASSERT_EQ(yc_kv_open(sub.c_str(), &kv), YC_OK);
  YC_EXPECT_EQ(kv_get(kv, "歌曲.晴天"), std::string("周杰伦"));
  yc_kv_close(kv);
}

#ifndef YC_TEST_NO_THREADS
YC_TEST(kv, concurrent_writers) {
  yc_test::TempDir dir;
  yc_kv* kv = nullptr;
  YC_ASSERT_EQ(yc_kv_open(dir.path().c_str(), &kv), YC_OK);
  std::vector<std::thread> ts;
  for (int t = 0; t < 4; ++t) {
    ts.emplace_back([kv, t] {
      for (int i = 0; i < 250; ++i) kv_put(kv, "t" + std::to_string(t) + "." + std::to_string(i), "v");
    });
  }
  for (auto& t : ts) t.join();
  YC_EXPECT_EQ(yc_kv_count(kv), 1000);
  yc_kv_close(kv);
  YC_ASSERT_EQ(yc_kv_open(dir.path().c_str(), &kv), YC_OK);
  YC_EXPECT_EQ(yc_kv_count(kv), 1000);
  yc_kv_close(kv);
}
#endif

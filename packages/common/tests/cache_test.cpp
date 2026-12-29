// cache 测试：LRU、双重容量、TTL、淘汰回调、统计、存盘读盘
#include <cstdio>
#include <fstream>
#include <string>
#include <thread>
#include <vector>

#include "test_util.h"
#include "yc_test.h"

namespace {

yc_cache* make_cache(uint32_t max_entries, uint64_t max_bytes = 0, int64_t ttl = 0) {
  yc_cache_config cfg;
  yc_cache_config_init(&cfg);
  cfg.max_entries = max_entries;
  cfg.max_bytes = max_bytes;
  cfg.default_ttl_ms = ttl;
  yc_cache* c = nullptr;
  yc_cache_create(&cfg, &c);
  return c;
}

int32_t put(yc_cache* c, const std::string& k, const std::string& v, int64_t ttl = YC_CACHE_TTL_DEFAULT) {
  return yc_cache_put(c, k.c_str(), v.data(), v.size(), ttl);
}

std::string get(yc_cache* c, const std::string& k) {
  void* p = nullptr;
  size_t n = 0;
  if (yc_cache_get(c, k.c_str(), &p, &n) != YC_OK) return "<miss>";
  std::string s(static_cast<const char*>(p), n);
  yc_free(p);
  return s;
}

struct EvictLog {
  std::vector<std::pair<std::string, int32_t>> items;
  static void YC_CALL on(const char* key, const void*, size_t, int32_t reason, void* u) {
    static_cast<EvictLog*>(u)->items.emplace_back(key, reason);
  }
};

}  // namespace

YC_TEST(cache, basic_put_get_erase) {
  yc_cache* c = make_cache(10);
  YC_ASSERT_TRUE(c != nullptr);
  YC_EXPECT_EQ(put(c, "a", "1"), YC_OK);
  YC_EXPECT_EQ(put(c, "empty", ""), YC_OK);
  YC_EXPECT_EQ(get(c, "a"), std::string("1"));
  YC_EXPECT_EQ(get(c, "empty"), std::string());
  YC_EXPECT_EQ(get(c, "zzz"), std::string("<miss>"));
  YC_EXPECT_EQ(yc_cache_contains(c, "a"), 1);
  YC_EXPECT_EQ(yc_cache_erase(c, "a"), YC_OK);
  YC_EXPECT_EQ(yc_cache_erase(c, "a"), YC_E_NOT_FOUND);
  YC_EXPECT_EQ(yc_cache_contains(c, "a"), 0);
  YC_EXPECT_EQ(yc_cache_contains(nullptr, "a"), YC_E_INVALID_ARG);
  YC_EXPECT_EQ(yc_cache_put(c, nullptr, "x", 1, 0), YC_E_INVALID_ARG);
  YC_EXPECT_EQ(yc_cache_put(c, "k", nullptr, 1, 0), YC_E_INVALID_ARG);
  YC_EXPECT_EQ(yc_cache_put(c, "k", "x", 1, -2), YC_E_INVALID_ARG);
  yc_cache_destroy(c);
  yc_cache_destroy(nullptr);
}

YC_TEST(cache, lru_eviction_by_entries) {
  yc_cache* c = make_cache(3);
  EvictLog log;
  yc_cache_set_evict_callback(c, EvictLog::on, &log);
  put(c, "a", "1");
  put(c, "b", "2");
  put(c, "c", "3");
  YC_EXPECT_EQ(get(c, "a"), std::string("1"));  // a 变为最近使用
  put(c, "d", "4");                               // 淘汰最久未使用的 b
  YC_EXPECT_EQ(get(c, "b"), std::string("<miss>"));
  YC_EXPECT_EQ(yc_cache_contains(c, "a"), 1);
  YC_ASSERT_EQ(log.items.size(), size_t(1));
  YC_EXPECT_EQ(log.items[0].first, std::string("b"));
  YC_EXPECT_EQ(log.items[0].second, YC_CACHE_EVICT_CAPACITY);
  put(c, "a", "new");
  YC_EXPECT_EQ(log.items.back().second, YC_CACHE_EVICT_REPLACED);
  yc_cache_clear(c);
  YC_EXPECT_EQ(log.items.back().second, YC_CACHE_EVICT_REMOVED);
  yc_cache_destroy(c);
}

YC_TEST(cache, lru_eviction_by_bytes) {
  yc_cache* c = make_cache(0, 10);
  YC_EXPECT_EQ(put(c, "k1", "aaaa"), YC_OK);  // 6 字节
  YC_EXPECT_EQ(put(c, "k2", "bbbb"), YC_OK);  // 共 12 > 10，淘汰 k1
  YC_EXPECT_EQ(yc_cache_contains(c, "k1"), 0);
  YC_EXPECT_EQ(yc_cache_contains(c, "k2"), 1);
  YC_EXPECT_EQ(put(c, "big", "0123456789"), YC_E_INVALID_ARG);  // 单条超限
  yc_cache_stats st;
  st.struct_size = sizeof(st);
  YC_ASSERT_EQ(yc_cache_get_stats(c, &st), YC_OK);
  YC_EXPECT_EQ(st.entries, 1u);
  YC_EXPECT_EQ(st.bytes, 6u);
  YC_EXPECT_EQ(st.evicted, 1u);
  yc_cache_destroy(c);
}

YC_TEST(cache, ttl_expiry_and_purge) {
  yc_cache* c = make_cache(100, 0, 30);
  EvictLog log;
  yc_cache_set_evict_callback(c, EvictLog::on, &log);
  put(c, "default_ttl", "x");
  put(c, "never", "x", YC_CACHE_TTL_NEVER);
  put(c, "short", "x", 10);
  YC_EXPECT_EQ(yc_cache_contains(c, "short"), 1);
  std::this_thread::sleep_for(std::chrono::milliseconds(60));
  YC_EXPECT_EQ(yc_cache_contains(c, "short"), 0);
  YC_EXPECT_EQ(get(c, "short"), std::string("<miss>"));
  uint64_t removed = 0;
  YC_EXPECT_EQ(yc_cache_purge_expired(c, &removed), YC_OK);
  YC_EXPECT_EQ(removed, 1u);  // default_ttl；short 已在 get 时清除
  YC_EXPECT_EQ(get(c, "never"), std::string("x"));
  yc_cache_stats st;
  st.struct_size = sizeof(st);
  yc_cache_get_stats(c, &st);
  YC_EXPECT_EQ(st.expired, 2u);
  YC_EXPECT_EQ(st.entries, 1u);
  YC_EXPECT_EQ(log.items.size(), size_t(2));
  for (const auto& e : log.items) YC_EXPECT_EQ(e.second, YC_CACHE_EVICT_EXPIRED);
  yc_cache_destroy(c);
}

YC_TEST(cache, stats_hits_and_misses_and_short_struct) {
  yc_cache* c = make_cache(10);
  put(c, "a", "1");
  get(c, "a");
  get(c, "a");
  get(c, "nope");
  yc_cache_stats st;
  st.struct_size = sizeof(st);
  yc_cache_get_stats(c, &st);
  YC_EXPECT_EQ(st.hits, 2u);
  YC_EXPECT_EQ(st.misses, 1u);
  // 新版本调用方（结构体更长）对接本库：库只写自己认识的字节，并回填实际 struct_size
  struct NewerStats {
    yc_cache_stats v1;
    uint64_t future_field;
  } newer;
  std::memset(&newer, 0xAB, sizeof(newer));
  newer.v1.struct_size = static_cast<uint32_t>(sizeof(newer));
  YC_EXPECT_EQ(yc_cache_get_stats(c, &newer.v1), YC_OK);
  YC_EXPECT_EQ(newer.v1.struct_size, uint32_t(sizeof(yc_cache_stats)));
  YC_EXPECT_EQ(newer.v1.hits, 2u);
  YC_EXPECT_EQ(newer.future_field, 0xABABABABABABABABull);
  yc_cache_stats tiny;
  tiny.struct_size = 2;
  YC_EXPECT_EQ(yc_cache_get_stats(c, &tiny), YC_E_INVALID_ARG);
  yc_cache_destroy(c);
}

YC_TEST(cache, callback_can_reenter_cache) {
  yc_cache* c = make_cache(1);
  struct Ctx {
    yc_cache* c;
    int calls = 0;
  } ctx{c};
  auto fn = [](const char*, const void*, size_t, int32_t reason, void* u) {
    auto* x = static_cast<Ctx*>(u);
    x->calls++;
    if (reason == YC_CACHE_EVICT_CAPACITY) yc_cache_contains(x->c, "b");  // 不死锁
  };
  yc_cache_set_evict_callback(c, fn, &ctx);
  put(c, "a", "1");
  put(c, "b", "2");
  YC_EXPECT_EQ(ctx.calls, 1);
  yc_cache_destroy(c);
}

YC_TEST(cache, save_and_load_roundtrip) {
  yc_test::TempDir dir;
  const std::string path = dir.file("sub/cache.bin");
  {
    yc_cache* c = make_cache(10);
    put(c, "old", "1");
    put(c, "bin", std::string("\0\x01\xff", 3));
    put(c, "ttl", "t", 60000);
    put(c, "gone", "g", 5);
    std::this_thread::sleep_for(std::chrono::milliseconds(20));
    YC_ASSERT_EQ(yc_cache_save(c, path.c_str()), YC_OK);
    yc_cache_destroy(c);
  }
  yc_cache* c = make_cache(10);
  put(c, "bin", "will be overwritten");
  YC_ASSERT_EQ(yc_cache_load(c, path.c_str()), YC_OK);
  YC_EXPECT_EQ(get(c, "old"), std::string("1"));
  YC_EXPECT_EQ(get(c, "bin"), std::string("\0\x01\xff", 3));
  YC_EXPECT_EQ(get(c, "ttl"), std::string("t"));
  YC_EXPECT_EQ(yc_cache_contains(c, "gone"), 0);
  YC_EXPECT_EQ(yc_cache_load(c, dir.file("missing").c_str()), YC_E_NOT_FOUND);
  yc_cache_destroy(c);
}

YC_TEST(cache, load_rejects_corrupted_file_without_changes) {
  yc_test::TempDir dir;
  const std::string path = dir.file("c.bin");
  yc_cache* c = make_cache(10);
  put(c, "k", "v");
  YC_ASSERT_EQ(yc_cache_save(c, path.c_str()), YC_OK);
  {
    std::fstream f(path, std::ios::in | std::ios::out | std::ios::binary);
    f.seekp(10);
    f.put('\x7f');
  }
  yc_cache_clear(c);
  put(c, "keep", "me");
  YC_EXPECT_EQ(yc_cache_load(c, path.c_str()), YC_E_FORMAT);
  YC_EXPECT_EQ(get(c, "keep"), std::string("me"));
  YC_EXPECT_EQ(yc_cache_contains(c, "k"), 0);
  {
    std::ofstream f(path, std::ios::binary | std::ios::trunc);
    f << "garbage";
  }
  YC_EXPECT_EQ(yc_cache_load(c, path.c_str()), YC_E_FORMAT);
  yc_cache_destroy(c);
}

YC_TEST(cache, config_struct_size_validation) {
  yc_cache_config cfg;
  yc_cache_config_init(&cfg);
  yc_cache* c = nullptr;
  cfg.struct_size = 4;
  YC_EXPECT_EQ(yc_cache_create(&cfg, &c), YC_E_INVALID_ARG);
  YC_EXPECT_TRUE(c == nullptr);
  yc_cache_config_init(&cfg);
  cfg.default_ttl_ms = -5;
  YC_EXPECT_EQ(yc_cache_create(&cfg, &c), YC_E_INVALID_ARG);
  YC_EXPECT_EQ(yc_cache_create(nullptr, &c), YC_OK);  // NULL 配置 = 默认值
  yc_cache_destroy(c);
}

// yc.cache — LruTtlCache（header-only 模板）单元测试
#include "cache/lru_cache.h"

#include <chrono>
#include <filesystem>
#include <string>
#include <thread>
#include <vector>

#include "yc_test.h"

YC_TEST(cache, put_get_miss) {
  cache::LruTtlCache<std::string, std::string> cache(100);
  cache.Put("name", "CoSpec");
  auto v = cache.Get("name");
  YC_EXPECT_TRUE(v.has_value());
  YC_EXPECT_EQ(*v, "CoSpec");
  YC_EXPECT_FALSE(cache.Get("missing").has_value());
  YC_EXPECT_EQ(cache.Size(), 1u);
}

YC_TEST(cache, lru_evicts_least_recently_used) {
  cache::LruTtlCache<std::string, int> lru(2);
  std::vector<std::string> evicted;
  lru.SetEvictCallback([&evicted](const std::string& k, int) { evicted.push_back(k); });
  lru.Put("k1", 1);
  lru.Put("k2", 2);
  lru.Get("k1");      // k1 变最近
  lru.Put("k3", 3);   // 淘汰 k2
  YC_EXPECT_TRUE(lru.Get("k1").has_value());
  YC_EXPECT_FALSE(lru.Get("k2").has_value());
  YC_EXPECT_TRUE(lru.Get("k3").has_value());
  YC_EXPECT_EQ(evicted.size(), 1u);
  YC_EXPECT_EQ(evicted[0], "k2");
  YC_EXPECT_EQ(lru.GetStats().evicted, 1u);
}

YC_TEST(cache, ttl_expires_and_never_entries_survive) {
  cache::LruTtlCache<std::string, int> cache(10);
  cache.Put("temp", 7, std::chrono::milliseconds(80));
  YC_EXPECT_EQ(cache.Get("temp").value_or(0), 7);
  std::this_thread::sleep_for(std::chrono::milliseconds(150));
  YC_EXPECT_FALSE(cache.Get("temp").has_value());
  YC_EXPECT_EQ(cache.GetStats().expired, 1u);
  cache.Put("forever", 1);  // 无 TTL：一直有效
  std::this_thread::sleep_for(std::chrono::milliseconds(50));
  YC_EXPECT_TRUE(cache.Get("forever").has_value());
}

YC_TEST(cache, dump_and_restore) {
  namespace fs = std::filesystem;
  const std::string path = "/tmp/common_cache_test.json";
  fs::remove(path);
  cache::LruTtlCache<std::string, std::string> src(10);
  src.Put("persist", "hello");
  src.Put("session", "token-1", std::chrono::milliseconds(10000));
  YC_EXPECT_TRUE(src.Dump(path));
  YC_EXPECT_TRUE(fs::exists(path));
  cache::LruTtlCache<std::string, std::string> restored(10);
  YC_EXPECT_TRUE(restored.Load(path));
  YC_EXPECT_TRUE(restored.Get("persist").has_value());
  YC_EXPECT_EQ(*restored.Get("persist"), "hello");
  YC_EXPECT_EQ(restored.Get("session").value_or(""), "token-1");
}

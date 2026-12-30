// yc.byte_cache — LRU 双限淘汰 / TTL / Save-Load 单元测试
#include "base/platform.h"
#include "base/status.h"
#include "cache/byte_cache.h"

#include <cstdio>
#include <memory>
#include <string>
#include <thread>
#include <utility>
#include <vector>

#include "yc_test.h"

YC_TEST(byte_cache, basic_get_put_and_stats) {
  std::unique_ptr<common::ByteCache> cache;
  YC_EXPECT_TRUE(common::ByteCache::Create(common::ByteCache::Options{}, &cache).ok());
  YC_EXPECT_TRUE(cache->Put("k", "v").ok());
  std::string out;
  YC_EXPECT_TRUE(cache->Get("k", &out).ok());
  YC_EXPECT_EQ(out, "v");
  YC_EXPECT_TRUE(cache->Get("missing", &out).code() == common::Errc::kNotFound);
  const common::ByteCache::Stats st = cache->GetStats();
  YC_EXPECT_EQ(st.hits, 1u);
  YC_EXPECT_EQ(st.misses, 1u);
  YC_EXPECT_EQ(st.bytes, 2u);  // 键 1 + 值 1
  YC_EXPECT_TRUE(cache->Erase("k").ok());
  YC_EXPECT_TRUE(cache->Erase("k").code() == common::Errc::kNotFound);
  YC_EXPECT_EQ(cache->GetStats().entries, 0u);
}

YC_TEST(byte_cache, lru_eviction_by_entries_and_bytes) {
  common::ByteCache::Options entry_opts;
  entry_opts.max_entries = 2;
  std::unique_ptr<common::ByteCache> lru;
  YC_EXPECT_TRUE(common::ByteCache::Create(entry_opts, &lru).ok());
  std::vector<std::pair<std::string, int>> evicted;
  lru->SetEvictCallback([&evicted](const std::string& key, const std::string&,
                                   common::ByteCache::EvictReason reason) {
    evicted.emplace_back(key, static_cast<int>(reason));
  });
  std::string out;
  lru->Put("k1", "1");
  lru->Put("k2", "2");
  lru->Get("k1", &out);  // k1 变最近，k2 最久未用
  lru->Put("k3", "3");
  YC_EXPECT_TRUE(lru->Contains("k1"));
  YC_EXPECT_FALSE(lru->Contains("k2"));
  YC_EXPECT_EQ(evicted.size(), 1u);
  YC_EXPECT_EQ(evicted[0].first, "k2");
  YC_EXPECT_EQ(evicted[0].second, static_cast<int>(common::ByteCache::EvictReason::kCapacity));

  common::ByteCache::Options byte_opts;
  byte_opts.max_bytes = 100;
  std::unique_ptr<common::ByteCache> bytewise;
  YC_EXPECT_TRUE(common::ByteCache::Create(byte_opts, &bytewise).ok());
  bytewise->Put("big1", std::string(60, 'a'));
  bytewise->Put("big2", std::string(60, 'b'));  // 64+64 > 100：淘汰 big1
  YC_EXPECT_TRUE(bytewise->Contains("big2"));
  YC_EXPECT_FALSE(bytewise->Contains("big1"));
}

YC_TEST(byte_cache, ttl_default_never_and_invalid) {
  common::ByteCache::Options opts;
  opts.default_ttl_ms = 80;
  std::unique_ptr<common::ByteCache> cache;
  YC_EXPECT_TRUE(common::ByteCache::Create(opts, &cache).ok());
  std::string out;
  cache->Put("t1", "x");  // 默认 TTL 80ms
  YC_EXPECT_TRUE(cache->Get("t1", &out).ok());
  std::this_thread::sleep_for(std::chrono::milliseconds(150));
  YC_EXPECT_TRUE(cache->Get("t1", &out).code() == common::Errc::kNotFound);
  YC_EXPECT_EQ(cache->GetStats().expired, 1u);

  cache->Put("t2", "y", common::ByteCache::kTtlNever);
  cache->Put("t3", "z", 50);
  std::this_thread::sleep_for(std::chrono::milliseconds(120));
  YC_EXPECT_TRUE(cache->Contains("t2"));
  YC_EXPECT_FALSE(cache->Contains("t3"));
  YC_EXPECT_EQ(cache->PurgeExpired(), 1u);
  YC_EXPECT_TRUE(cache->Put("neg", "v", -5).code() == common::Errc::kInvalidArg);
}

YC_TEST(byte_cache, save_load_and_corrupt_file) {
  const std::string path = "/tmp/common_byte_cache_test.bin";
  common::platform::remove_file(path);
  std::unique_ptr<common::ByteCache> src;
  YC_ASSERT_TRUE(common::ByteCache::Create(common::ByteCache::Options{}, &src).ok());
  YC_EXPECT_TRUE(src->Put("persist", "survives").ok());
  YC_EXPECT_TRUE(src->Save(path).ok());

  std::unique_ptr<common::ByteCache> dst;
  YC_EXPECT_TRUE(common::ByteCache::Create(common::ByteCache::Options{}, &dst).ok());
  YC_EXPECT_TRUE(dst->Load(path).ok());
  std::string out;
  YC_EXPECT_TRUE(dst->Get("persist", &out).ok());
  YC_EXPECT_EQ(out, "survives");

  common::platform::remove_file(path);
  YC_EXPECT_TRUE(dst->Load(path).code() == common::Errc::kNotFound);
  if (std::FILE* f = common::platform::fopen_utf8(path, "w")) {
    std::fputs("garbage", f);
    std::fclose(f);
  }
  YC_EXPECT_TRUE(dst->Load(path).code() == common::Errc::kFormat);
  YC_EXPECT_TRUE(dst->Get("persist", &out).ok());  // 损坏文件不改动当前内容
  YC_EXPECT_TRUE(dst->Save("").code() == common::Errc::kInvalidArg);
}

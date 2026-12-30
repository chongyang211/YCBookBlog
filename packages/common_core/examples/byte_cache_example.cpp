// common::ByteCache — LRU + TTL 字节缓存使用示例（可直接运行）
//
// 演示：基本读写与命中统计、条目数 / 字节数双限 LRU 淘汰、TTL 过期与
//       PurgeExpired、Save / Load 二进制存盘往返、损坏文件与缺失文件的边界
// 编译运行（在 common_core 目录下）：
//   cmake --preset min && cmake --build --preset min
//   ./build/min/examples/common_example_byte_cache

#include "cache/byte_cache.h"

#include <chrono>
#include <cstdio>
#include <iostream>
#include <memory>
#include <string>
#include <thread>
#include <utility>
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
    using common::ByteCache;
    using common::Errc;
    namespace platform = common::platform;

    // -----------------------------------------------------------------------
    // 1. 基本读写与命中统计
    // -----------------------------------------------------------------------
    std::cout << "=== 1. 基本读写 ===\n";
    std::unique_ptr<ByteCache> cache;
    CHECK(ByteCache::Create(ByteCache::Options{}, &cache).ok());
    CHECK(cache->Put("cover:1", "jpeg-bytes").ok());
    std::string out;
    CHECK(cache->Get("cover:1", &out).ok());
    CHECK(out == "jpeg-bytes");
    CHECK(cache->Get("missing", &out).code() == Errc::kNotFound);
    ByteCache::Stats st = cache->GetStats();
    CHECK(st.hits == 1 && st.misses == 1);
    CHECK(st.entries == 1);
    CHECK(st.bytes == 17);  // 键长 7 + 值长 10
    CHECK(cache->Erase("cover:1").ok());
    CHECK(cache->Erase("cover:1").code() == Errc::kNotFound);
    CHECK(cache->GetStats().entries == 0);

    // -----------------------------------------------------------------------
    // 2. 条目数上限：容量 2 时淘汰最久未使用的 k2，回调如实通知
    // -----------------------------------------------------------------------
    std::cout << "=== 2. 条目数 LRU 淘汰 ===\n";
    ByteCache::Options entry_opts;
    entry_opts.max_entries = 2;
    std::unique_ptr<ByteCache> lru;
    CHECK(ByteCache::Create(entry_opts, &lru).ok());
    std::vector<std::pair<std::string, int>> evicted;  // (key, reason)
    lru->SetEvictCallback([&evicted](const std::string& key, const std::string&,
                                     ByteCache::EvictReason reason) {
        evicted.emplace_back(key, static_cast<int>(reason));
    });
    lru->Put("k1", "1");
    lru->Put("k2", "2");
    lru->Get("k1", &out);        // 访问 k1：k2 变成最久未使用
    lru->Put("k3", "3");         // 容量满：淘汰 k2
    CHECK(lru->Contains("k1"));
    CHECK(!lru->Contains("k2"));
    CHECK(lru->Contains("k3"));
    CHECK(evicted.size() == 1 && evicted[0].first == "k2" &&
          evicted[0].second == static_cast<int>(ByteCache::EvictReason::kCapacity));
    CHECK(lru->GetStats().evicted == 1);

    // -----------------------------------------------------------------------
    // 3. 字节数上限：键长 + 值长计入字节数，超限同样按 LRU 淘汰
    // -----------------------------------------------------------------------
    std::cout << "=== 3. 字节数上限 ===\n";
    ByteCache::Options byte_opts;
    byte_opts.max_bytes = 100;
    std::unique_ptr<ByteCache> bytewise;
    CHECK(ByteCache::Create(byte_opts, &bytewise).ok());
    bytewise->Put("big1", std::string(60, 'a'));  // 4 + 60 = 64 字节
    bytewise->Put("big2", std::string(60, 'b'));  // 64 + 64 > 100：淘汰 big1
    CHECK(bytewise->Contains("big2"));
    CHECK(!bytewise->Contains("big1"));

    // -----------------------------------------------------------------------
    // 4. TTL：默认 TTL 过期读取失败；kTtlNever 永不过期；负数 TTL 非法
    // -----------------------------------------------------------------------
    std::cout << "=== 4. TTL 过期 ===\n";
    ByteCache::Options ttl_opts;
    ttl_opts.default_ttl_ms = 80;  // 未显式给 TTL 的条目活 80ms
    std::unique_ptr<ByteCache> ttl_cache;
    CHECK(ByteCache::Create(ttl_opts, &ttl_cache).ok());
    CHECK(ttl_cache->Put("t1", "x").ok());  // 使用默认 TTL
    CHECK(ttl_cache->Get("t1", &out).ok());
    std::this_thread::sleep_for(std::chrono::milliseconds(150));
    CHECK(ttl_cache->Get("t1", &out).code() == Errc::kNotFound);
    CHECK(ttl_cache->GetStats().expired == 1);
    CHECK(ttl_cache->Put("t2", "y", ByteCache::kTtlNever).ok());  // 永不过期
    CHECK(ttl_cache->Put("t3", "z", 50).ok());                    // 显式 50ms
    std::this_thread::sleep_for(std::chrono::milliseconds(120));
    CHECK(ttl_cache->Contains("t2"));                 // kTtlNever 还在
    CHECK(!ttl_cache->Contains("t3"));                // t3 已过期（惰性）
    CHECK(ttl_cache->PurgeExpired() == 1);            // 主动清除过期条目
    CHECK(ttl_cache->Put("neg", "v", -5).code() == Errc::kInvalidArg);  // 非法 TTL

    // -----------------------------------------------------------------------
    // 5. Save / Load：二进制存盘往返（新缓存实例合并读入）
    // -----------------------------------------------------------------------
    std::cout << "=== 5. 存盘与读盘 ===\n";
    const std::string save_path = "/tmp/common_byte_cache_demo.bin";
    platform::remove_file(save_path);
    CHECK(cache->Put("persist", "survives").ok());
    CHECK(cache->Save(save_path).ok());

    std::unique_ptr<ByteCache> reloaded;
    CHECK(ByteCache::Create(ByteCache::Options{}, &reloaded).ok());
    CHECK(reloaded->Load(save_path).ok());
    CHECK(reloaded->Get("persist", &out).ok());
    CHECK(out == "survives");

    // 文件不存在 → kNotFound；文件损坏 → kFormat 且不改动当前内容
    platform::remove_file(save_path);
    CHECK(reloaded->Load(save_path).code() == Errc::kNotFound);
    if (std::FILE* f = platform::fopen_utf8(save_path, "w")) {
        std::fputs("garbage-not-a-cache-file", f);
        std::fclose(f);
    }
    CHECK(reloaded->Get("persist", &out).ok());  // 读损坏文件前内容完好
    CHECK(reloaded->Load(save_path).code() == Errc::kFormat);
    CHECK(reloaded->Get("persist", &out).ok());  // 损坏文件不改动当前内容
    CHECK(reloaded->Save("").code() == Errc::kInvalidArg);

    std::cout << "########## common::byte_cache 示例 " << (failed == 0 ? "ALL PASS" : "FAILED")
              << " ##########\n";
    return failed == 0 ? 0 : 1;
}

// common::cache — LRU + TTL 缓存使用示例（可直接运行）
//
// 演示：基本读写、LRU 容量淘汰顺序、TTL 过期、淘汰回调、命中统计、JSON 落盘与恢复
// 编译运行（在 common 目录下）：
//   cmake -S . -B build -DCMAKE_BUILD_TYPE=Release && cmake --build build -j
//   ./build/examples/common_example_cache

#include "cache/lru_cache.h"

#include <chrono>
#include <filesystem>
#include <iostream>
#include <string>
#include <thread>
#include <vector>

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
    const std::string dump_path = "/tmp/common_cache_demo.json";
    fs::remove(dump_path);                               // 清理上次运行的落盘文件

    // -----------------------------------------------------------------------
    // 1. 基本读写：Put 进去的东西 Get 得回来，没有的返回空
    // -----------------------------------------------------------------------
    std::cout << "=== 1. 基本读写 ===\n";
    cache::LruTtlCache<std::string, std::string> cache(100);   // 容量 100
    cache.Put("name", "CoSpec");
    cache.Put("lang", "cpp");
    auto v = cache.Get("name");                          // 命中：拿到拷贝
    CHECK(v && *v == "CoSpec");
    CHECK(!cache.Get("missing"));                        // 未命中：nullopt
    CHECK(cache.Size() == 2);

    // -----------------------------------------------------------------------
    // 2. LRU 容量淘汰：容量 2 时，最久没被"使用"的那个被挤出去
    // -----------------------------------------------------------------------
    std::cout << "=== 2. LRU 容量淘汰 ===\n";
    cache::LruTtlCache<std::string, int> lru(2);               // 只装 2 条
    std::vector<std::string> evicted;                          // 记录淘汰通知
    lru.SetEvictCallback([&evicted](const std::string& k, int) {
        evicted.push_back(k);                                  // 每次淘汰记一笔
    });

    lru.Put("k1", 1);
    lru.Put("k2", 2);
    lru.Get("k1");                       // 访问 k1：k1 变成"最近使用"，k2 变成最久未用
    lru.Put("k3", 3);                    // 容量满：淘汰最久未用的 k2
    CHECK(lru.Get("k1").has_value());    // k1 幸存（刚被访问过）
    CHECK(!lru.Get("k2").has_value());   // k2 被挤出去了
    CHECK(lru.Get("k3").has_value());    // 新来的当然在
    CHECK(evicted.size() == 1 && evicted[0] == "k2");          // 回调也如实通知了

    auto st = lru.GetStats();            // 看统计：上面 Get 共 4 次（k1 两次、k2 miss、k3）
    CHECK(st.hits == 3 && st.misses == 1);
    CHECK(st.evicted == 1);              // 一次容量淘汰

    // -----------------------------------------------------------------------
    // 3. TTL 过期：100ms 后失效；Get 不再返回，且计入 expired
    // -----------------------------------------------------------------------
    std::cout << "=== 3. TTL 过期 ===\n";
    cache::LruTtlCache<std::string, int> ttl_cache(10);
    ttl_cache.Put("temp", 7, std::chrono::milliseconds(100));  // 活 100ms
    CHECK(ttl_cache.Get("temp").value_or(0) == 7);             // 没过期前能读到
    std::this_thread::sleep_for(std::chrono::milliseconds(150));
    CHECK(!ttl_cache.Get("temp"));                             // 过期了：读不到
    CHECK(ttl_cache.GetStats().expired == 1);                  // 过期被计数

    // 永不过期（不传 ttl）的对照条目
    ttl_cache.Put("forever", 1);
    std::this_thread::sleep_for(std::chrono::milliseconds(50));
    CHECK(ttl_cache.Get("forever").has_value());               // 无 TTL：一直有效

    // -----------------------------------------------------------------------
    // 4. 持久化：Dump 到 JSON 文件，新缓存 Load 回来数据还在；TTL 也按剩余时间恢复
    // -----------------------------------------------------------------------
    std::cout << "=== 4. 落盘与恢复 ===\n";
    cache::LruTtlCache<std::string, std::string> src(10);
    src.Put("persist", "hello");                               // 永不过期条目
    src.Put("session", "token-1", std::chrono::milliseconds(10 * 1000));  // 10s TTL
    CHECK(src.Dump(dump_path));                                // 落盘成功
    CHECK(fs::exists(dump_path));

    cache::LruTtlCache<std::string, std::string> restored(10);
    CHECK(restored.Load(dump_path));                           // 恢复成功
    CHECK(restored.Get("persist").value_or("") == "hello");    // 值原样回来
    CHECK(restored.Get("session").value_or("") == "token-1");  // 带 TTL 的也回来了（还在有效期内）

    std::cout << "########## common::cache 示例 " << (failed == 0 ? "ALL PASS" : "FAILED")
              << " ##########\n";
    return failed == 0 ? 0 : 1;
}

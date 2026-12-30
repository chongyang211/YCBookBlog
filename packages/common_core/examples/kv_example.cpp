// common::KvStore — 持久化键值存储使用示例（可直接运行）
//
// 演示：Open / Put / Get / Remove / ForEach / Count、同键覆盖、
//       键长上限与重复打开的边界返回值、Compact / Sync / Close
// 编译运行（在 common_core 目录下）：
//   cmake --preset min && cmake --build --preset min
//   ./build/min/examples/common_example_kv

#include "kv/kv_store.h"

#include <iostream>
#include <memory>
#include <string>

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
    using common::Errc;
    using common::KvStore;
    namespace platform = common::platform;

    // 每次运行用独立目录，保证 Count 等断言从空库开始
    const std::string dir = "/tmp/common_kv_demo_" + std::to_string(platform::wall_ms());

    // -----------------------------------------------------------------------
    // 1. Open：目录不存在会自动创建；同一进程重复打开同一目录返回 kState
    // -----------------------------------------------------------------------
    std::cout << "=== 1. Open 与重复打开 ===\n";
    std::unique_ptr<KvStore> kv;
    CHECK(KvStore::Open(dir, &kv).ok());
    std::unique_ptr<KvStore> dup;
    CHECK(KvStore::Open(dir, &dup).code() == Errc::kState);

    // -----------------------------------------------------------------------
    // 2. Put / Get / Contains / Count：基本读写
    // -----------------------------------------------------------------------
    std::cout << "=== 2. 基本读写 ===\n";
    CHECK(kv->Put("user:1:name", "糖果充").ok());
    CHECK(kv->Put("user:1:score", "100").ok());
    std::string out;
    CHECK(kv->Get("user:1:name", &out).ok());
    CHECK(out == "糖果充");
    CHECK(kv->Contains("user:1:score"));
    CHECK(!kv->Contains("user:2"));
    CHECK(kv->Count() == 2);
    CHECK(kv->Get("missing", &out).code() == Errc::kNotFound);

    // -----------------------------------------------------------------------
    // 3. 同键覆盖与删除
    // -----------------------------------------------------------------------
    std::cout << "=== 3. 覆盖与删除 ===\n";
    CHECK(kv->Put("cfg", "v1").ok());
    CHECK(kv->Put("cfg", "v2").ok());  // 同键 Put 覆盖旧值
    CHECK(kv->Get("cfg", &out).ok());
    CHECK(out == "v2");
    CHECK(kv->Count() == 3);
    CHECK(kv->Remove("cfg").ok());
    CHECK(kv->Get("cfg", &out).code() == Errc::kNotFound);
    CHECK(kv->Remove("cfg").code() == Errc::kNotFound);  // 再删一次：不存在
    CHECK(kv->Count() == 2);

    // -----------------------------------------------------------------------
    // 4. ForEach：按 key 字节序遍历前缀匹配的快照，返回 false 提前停止
    // -----------------------------------------------------------------------
    std::cout << "=== 4. 前缀遍历 ===\n";
    int visited = 0;
    kv->ForEach("user:1:", [&](const std::string& key, const std::string&) {
        ++visited;
        CHECK(key.rfind("user:1:", 0) == 0);
        return true;
    });
    CHECK(visited == 2);
    int early_stop = 0;
    kv->ForEach("user:1:", [&](const std::string&, const std::string&) {
        ++early_stop;
        return false;  // 第一个就停
    });
    CHECK(early_stop == 1);

    // -----------------------------------------------------------------------
    // 5. 边界：空键 / 超长键返回 kInvalidArg
    // -----------------------------------------------------------------------
    std::cout << "=== 5. 边界返回值 ===\n";
    CHECK(kv->Put("", "v").code() == Errc::kInvalidArg);
    const std::string long_key(KvStore::kMaxKeySize + 1, 'k');  // 上限 1024 字节
    CHECK(kv->Put(long_key, "v").code() == Errc::kInvalidArg);
    CHECK(kv->Put(std::string(KvStore::kMaxKeySize, 'k'), "ok").ok());  // 恰好 1024 合法

    // -----------------------------------------------------------------------
    // 6. Compact / Sync / Close：Close 幂等；关闭后不应再读写
    // -----------------------------------------------------------------------
    std::cout << "=== 6. 整理与落盘 ===\n";
    CHECK(kv->Compact().ok());
    CHECK(kv->Sync().ok());
    CHECK(kv->Close().ok());
    CHECK(kv->Close().ok());  // 幂等

    std::cout << "########## common::kv 示例 " << (failed == 0 ? "ALL PASS" : "FAILED")
              << " ##########\n";
    return failed == 0 ? 0 : 1;
}

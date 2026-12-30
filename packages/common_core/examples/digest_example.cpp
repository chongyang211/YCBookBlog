// common::digest — 摘要算法使用示例（可直接运行）
//
// 演示：CRC32 / MD5 / SHA-1 / SHA-256 已知答案校验、流式 Hasher 分段输入与
//       一次性 Compute 结果一致、算法识别与摘要长度
// 编译运行（在 common_core 目录下）：
//   cmake --preset min && cmake --build --preset min
//   ./build/min/examples/common_example_digest

#include "codec/codec.h"
#include "digest/digest.h"

#include <cstdint>
#include <iostream>
#include <string>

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
    using namespace common;
    using namespace common::digest;

    // -----------------------------------------------------------------------
    // 1. 算法识别与摘要长度（用于校验来自 C 侧的整数取值）
    // -----------------------------------------------------------------------
    std::cout << "=== 1. 算法识别与摘要长度 ===\n";
    CHECK(IsKnown(static_cast<int32_t>(Algorithm::kCrc32)));
    CHECK(IsKnown(static_cast<int32_t>(Algorithm::kMd5)));
    CHECK(IsKnown(static_cast<int32_t>(Algorithm::kSha1)));
    CHECK(IsKnown(static_cast<int32_t>(Algorithm::kSha256)));
    CHECK(!IsKnown(0));
    CHECK(!IsKnown(99));
    CHECK(DigestSize(Algorithm::kCrc32) == 4);
    CHECK(DigestSize(Algorithm::kMd5) == 16);
    CHECK(DigestSize(Algorithm::kSha1) == 20);
    CHECK(DigestSize(Algorithm::kSha256) == 32);
    CHECK(kMaxDigestSize == 64);

    // -----------------------------------------------------------------------
    // 2. 已知答案："abc" 与 CRC32 标准测试向量 "123456789"
    // -----------------------------------------------------------------------
    std::cout << "=== 2. 已知答案校验 ===\n";
    const std::string abc = "abc";
    CHECK(ComputeHex(Algorithm::kCrc32, "123456789", 9) == "cbf43926");
    CHECK(ComputeHex(Algorithm::kMd5, abc.data(), abc.size()) ==
          "900150983cd24fb0d6963f7d28e17f72");
    CHECK(ComputeHex(Algorithm::kSha1, abc.data(), abc.size()) ==
          "a9993e364706816aba3e25717850c26c9cd0d89d");
    CHECK(ComputeHex(Algorithm::kSha256, abc.data(), abc.size()) ==
          "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad");
    // 空输入的 SHA-256（全零摘要的对照）
    CHECK(ComputeHex(Algorithm::kSha256, "", 0) ==
          "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855");

    // -----------------------------------------------------------------------
    // 3. 流式 Hasher：分段 Update 与一次性 Compute 结果一致；Reset 复用
    // -----------------------------------------------------------------------
    std::cout << "=== 3. 流式摘要 ===\n";
    Hasher hasher(Algorithm::kSha256);
    CHECK(hasher.algorithm() == Algorithm::kSha256);
    CHECK(hasher.digest_size() == 32);
    hasher.Update("ab", 2);   // 模拟分片下载：先到 2 字节
    hasher.Update("c", 1);    // 再到 1 字节
    uint8_t digest[64] = {0};
    hasher.Final(digest);
    std::string streamed_hex = codec::HexEncode(digest, hasher.digest_size());
    std::string once_hex = ComputeHex(Algorithm::kSha256, abc.data(), abc.size());
    CHECK(streamed_hex == once_hex);
    // Final 之后想继续算新内容，必须先 Reset
    hasher.Reset();
    hasher.Update(abc.data(), abc.size());
    hasher.Final(digest);
    CHECK(codec::HexEncode(digest, hasher.digest_size()) == once_hex);

    // -----------------------------------------------------------------------
    // 4. Compute 原始字节：长度与 DigestSize 一致，内容与 ComputeHex 对得上
    // -----------------------------------------------------------------------
    std::cout << "=== 4. Compute 原始摘要 ===\n";
    std::string raw = Compute(Algorithm::kCrc32, "123456789", 9);
    CHECK(raw.size() == 4);
    CHECK(codec::HexEncode(raw.data(), raw.size()) == "cbf43926");

    std::cout << "########## common::digest 示例 " << (failed == 0 ? "ALL PASS" : "FAILED")
              << " ##########\n";
    return failed == 0 ? 0 : 1;
}

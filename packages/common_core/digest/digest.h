// ============================================================================
// digest/digest.h — common::digest 摘要算法：CRC32 / MD5 / SHA-1 / SHA-256
//
// 功能：一次性计算与流式计算，纯 C++ 实现、无外部依赖
// 使用场景：文件完整性校验、缓存键、下载分片校验、接口签名的兼容摘要
// 约定：CRC32 为 IEEE 802.3 多项式，按大端序输出 4 字节（"123456789" → cbf43926）；
//       MD5 与 SHA-1 仅用于校验与兼容场景，不要用于安全用途；
//       Hasher 不可在多个线程上同时使用
// ============================================================================
#ifndef COMMON_DIGEST_DIGEST_H_
#define COMMON_DIGEST_DIGEST_H_

#include <cstddef>
#include <cstdint>
#include <string>

namespace common {
namespace digest {

// 数值与 C ABI 的 YC_HASH_* 一致
enum class Algorithm : int32_t {
  kCrc32 = 1,   // 4 字节
  kMd5 = 2,     // 16 字节
  kSha1 = 3,    // 20 字节
  kSha256 = 4,  // 32 字节
};

constexpr size_t kMaxDigestSize = 64;

// 是否为已知算法（用于校验来自 C 侧的整数取值）
bool IsKnown(int32_t algo);

// 摘要字节数；未知算法返回 0
size_t DigestSize(Algorithm algo);

// 流式摘要
class Hasher {
 public:
  explicit Hasher(Algorithm algo);

  Algorithm algorithm() const { return algo_; }
  size_t digest_size() const { return DigestSize(algo_); }

  void Update(const void* data, size_t len);
  // 把摘要写入 out（至少 digest_size() 字节）；之后再 Update 前需要 Reset
  void Final(uint8_t* out);
  void Reset();

 private:
  void Block(const uint8_t* p);
  void Absorb(const uint8_t* p, size_t n);

  Algorithm algo_;
  uint32_t crc_ = 0;
  uint32_t h_[8] = {0};
  uint64_t total_ = 0;  // 已输入字节数
  uint8_t buf_[64] = {0};
  size_t buf_len_ = 0;
};

// 一次性计算：返回原始摘要字节
std::string Compute(Algorithm algo, const void* data, size_t len);

// 一次性计算并转小写十六进制
std::string ComputeHex(Algorithm algo, const void* data, size_t len);

}  // namespace digest
}  // namespace common

#endif  // COMMON_DIGEST_DIGEST_H_

// hash.cpp —— CRC32 / MD5 / SHA-1 / SHA-256（纯 C++ 实现，无外部依赖）
//
// 参考：RFC 1321（MD5）、FIPS 180-4（SHA-1 / SHA-256）、IEEE 802.3（CRC32）。
#include <yc/yc_hash.h>

#include <cstring>

#include "../internal/yc_internal.h"

namespace {

using namespace yc;

inline uint32_t rotl(uint32_t x, int n) { return (x << n) | (x >> (32 - n)); }
inline uint32_t rotr(uint32_t x, int n) { return (x >> n) | (x << (32 - n)); }

/* ---------------- CRC32 ---------------- */
struct Crc32Table {
  uint32_t t[256];
  Crc32Table() {
    for (uint32_t i = 0; i < 256; ++i) {
      uint32_t c = i;
      for (int k = 0; k < 8; ++k) c = (c & 1) ? (0xEDB88320u ^ (c >> 1)) : (c >> 1);
      t[i] = c;
    }
  }
};
const Crc32Table& crc_table() {
  static const Crc32Table tbl;
  return tbl;
}

/* ---------------- 分组哈希通用结构（64 字节块） ---------------- */
struct BlockState {
  uint64_t total = 0;  // 已输入字节数
  uint8_t buf[64];
  size_t buf_len = 0;
};

/* ---------------- MD5 ---------------- */
const uint32_t kMd5K[64] = {
    0xd76aa478, 0xe8c7b756, 0x242070db, 0xc1bdceee, 0xf57c0faf, 0x4787c62a, 0xa8304613, 0xfd469501,
    0x698098d8, 0x8b44f7af, 0xffff5bb1, 0x895cd7be, 0x6b901122, 0xfd987193, 0xa679438e, 0x49b40821,
    0xf61e2562, 0xc040b340, 0x265e5a51, 0xe9b6c7aa, 0xd62f105d, 0x02441453, 0xd8a1e681, 0xe7d3fbc8,
    0x21e1cde6, 0xc33707d6, 0xf4d50d87, 0x455a14ed, 0xa9e3e905, 0xfcefa3f8, 0x676f02d9, 0x8d2a4c8a,
    0xfffa3942, 0x8771f681, 0x6d9d6122, 0xfde5380c, 0xa4beea44, 0x4bdecfa9, 0xf6bb4b60, 0xbebfbc70,
    0x289b7ec6, 0xeaa127fa, 0xd4ef3085, 0x04881d05, 0xd9d4d039, 0xe6db99e5, 0x1fa27cf8, 0xc4ac5665,
    0xf4292244, 0x432aff97, 0xab9423a7, 0xfc93a039, 0x655b59c3, 0x8f0ccc92, 0xffeff47d, 0x85845dd1,
    0x6fa87e4f, 0xfe2ce6e0, 0xa3014314, 0x4e0811a1, 0xf7537e82, 0xbd3af235, 0x2ad7d2bb, 0xeb86d391};
const int kMd5S[64] = {7, 12, 17, 22, 7, 12, 17, 22, 7, 12, 17, 22, 7, 12, 17, 22,
                       5, 9,  14, 20, 5, 9,  14, 20, 5, 9,  14, 20, 5, 9,  14, 20,
                       4, 11, 16, 23, 4, 11, 16, 23, 4, 11, 16, 23, 4, 11, 16, 23,
                       6, 10, 15, 21, 6, 10, 15, 21, 6, 10, 15, 21, 6, 10, 15, 21};

void md5_block(uint32_t h[4], const uint8_t* p) {
  uint32_t m[16];
  for (int i = 0; i < 16; ++i)
    m[i] = uint32_t(p[i * 4]) | (uint32_t(p[i * 4 + 1]) << 8) | (uint32_t(p[i * 4 + 2]) << 16) |
           (uint32_t(p[i * 4 + 3]) << 24);
  uint32_t a = h[0], b = h[1], c = h[2], d = h[3];
  for (int i = 0; i < 64; ++i) {
    uint32_t f;
    int g;
    if (i < 16) {
      f = (b & c) | (~b & d); g = i;
    } else if (i < 32) {
      f = (d & b) | (~d & c); g = (5 * i + 1) % 16;
    } else if (i < 48) {
      f = b ^ c ^ d; g = (3 * i + 5) % 16;
    } else {
      f = c ^ (b | ~d); g = (7 * i) % 16;
    }
    const uint32_t tmp = d;
    d = c;
    c = b;
    b = b + rotl(a + f + kMd5K[i] + m[g], kMd5S[i]);
    a = tmp;
  }
  h[0] += a; h[1] += b; h[2] += c; h[3] += d;
}

/* ---------------- SHA-1 ---------------- */
void sha1_block(uint32_t h[5], const uint8_t* p) {
  uint32_t w[80];
  for (int i = 0; i < 16; ++i)
    w[i] = (uint32_t(p[i * 4]) << 24) | (uint32_t(p[i * 4 + 1]) << 16) | (uint32_t(p[i * 4 + 2]) << 8) |
           uint32_t(p[i * 4 + 3]);
  for (int i = 16; i < 80; ++i) w[i] = rotl(w[i - 3] ^ w[i - 8] ^ w[i - 14] ^ w[i - 16], 1);
  uint32_t a = h[0], b = h[1], c = h[2], d = h[3], e = h[4];
  for (int i = 0; i < 80; ++i) {
    uint32_t f, k;
    if (i < 20) {
      f = (b & c) | (~b & d); k = 0x5A827999;
    } else if (i < 40) {
      f = b ^ c ^ d; k = 0x6ED9EBA1;
    } else if (i < 60) {
      f = (b & c) | (b & d) | (c & d); k = 0x8F1BBCDC;
    } else {
      f = b ^ c ^ d; k = 0xCA62C1D6;
    }
    const uint32_t t = rotl(a, 5) + f + e + k + w[i];
    e = d; d = c; c = rotl(b, 30); b = a; a = t;
  }
  h[0] += a; h[1] += b; h[2] += c; h[3] += d; h[4] += e;
}

/* ---------------- SHA-256 ---------------- */
const uint32_t kSha256K[64] = {
    0x428a2f98, 0x71374491, 0xb5c0fbcf, 0xe9b5dba5, 0x3956c25b, 0x59f111f1, 0x923f82a4, 0xab1c5ed5,
    0xd807aa98, 0x12835b01, 0x243185be, 0x550c7dc3, 0x72be5d74, 0x80deb1fe, 0x9bdc06a7, 0xc19bf174,
    0xe49b69c1, 0xefbe4786, 0x0fc19dc6, 0x240ca1cc, 0x2de92c6f, 0x4a7484aa, 0x5cb0a9dc, 0x76f988da,
    0x983e5152, 0xa831c66d, 0xb00327c8, 0xbf597fc7, 0xc6e00bf3, 0xd5a79147, 0x06ca6351, 0x14292967,
    0x27b70a85, 0x2e1b2138, 0x4d2c6dfc, 0x53380d13, 0x650a7354, 0x766a0abb, 0x81c2c92e, 0x92722c85,
    0xa2bfe8a1, 0xa81a664b, 0xc24b8b70, 0xc76c51a3, 0xd192e819, 0xd6990624, 0xf40e3585, 0x106aa070,
    0x19a4c116, 0x1e376c08, 0x2748774c, 0x34b0bcb5, 0x391c0cb3, 0x4ed8aa4a, 0x5b9cca4f, 0x682e6ff3,
    0x748f82ee, 0x78a5636f, 0x84c87814, 0x8cc70208, 0x90befffa, 0xa4506ceb, 0xbef9a3f7, 0xc67178f2};

void sha256_block(uint32_t h[8], const uint8_t* p) {
  uint32_t w[64];
  for (int i = 0; i < 16; ++i)
    w[i] = (uint32_t(p[i * 4]) << 24) | (uint32_t(p[i * 4 + 1]) << 16) | (uint32_t(p[i * 4 + 2]) << 8) |
           uint32_t(p[i * 4 + 3]);
  for (int i = 16; i < 64; ++i) {
    const uint32_t s0 = rotr(w[i - 15], 7) ^ rotr(w[i - 15], 18) ^ (w[i - 15] >> 3);
    const uint32_t s1 = rotr(w[i - 2], 17) ^ rotr(w[i - 2], 19) ^ (w[i - 2] >> 10);
    w[i] = w[i - 16] + s0 + w[i - 7] + s1;
  }
  uint32_t a = h[0], b = h[1], c = h[2], d = h[3], e = h[4], f = h[5], g = h[6], hh = h[7];
  for (int i = 0; i < 64; ++i) {
    const uint32_t S1 = rotr(e, 6) ^ rotr(e, 11) ^ rotr(e, 25);
    const uint32_t ch = (e & f) ^ (~e & g);
    const uint32_t t1 = hh + S1 + ch + kSha256K[i] + w[i];
    const uint32_t S0 = rotr(a, 2) ^ rotr(a, 13) ^ rotr(a, 22);
    const uint32_t mj = (a & b) ^ (a & c) ^ (b & c);
    const uint32_t t2 = S0 + mj;
    hh = g; g = f; f = e; e = d + t1; d = c; c = b; b = a; a = t1 + t2;
  }
  h[0] += a; h[1] += b; h[2] += c; h[3] += d; h[4] += e; h[5] += f; h[6] += g; h[7] += hh;
}

}  // namespace

struct yc_hasher {
  int32_t algo = 0;
  uint32_t crc = 0;
  uint32_t h[8] = {0};
  BlockState blk;

  void reset() {
    crc = 0xFFFFFFFFu;
    blk = BlockState();
    switch (algo) {
      case YC_HASH_MD5:
        h[0] = 0x67452301; h[1] = 0xefcdab89; h[2] = 0x98badcfe; h[3] = 0x10325476;
        break;
      case YC_HASH_SHA1:
        h[0] = 0x67452301; h[1] = 0xEFCDAB89; h[2] = 0x98BADCFE; h[3] = 0x10325476; h[4] = 0xC3D2E1F0;
        break;
      case YC_HASH_SHA256:
        h[0] = 0x6a09e667; h[1] = 0xbb67ae85; h[2] = 0x3c6ef372; h[3] = 0xa54ff53a;
        h[4] = 0x510e527f; h[5] = 0x9b05688c; h[6] = 0x1f83d9ab; h[7] = 0x5be0cd19;
        break;
      default: break;
    }
  }

  void block(const uint8_t* p) {
    if (algo == YC_HASH_MD5) md5_block(h, p);
    else if (algo == YC_HASH_SHA1) sha1_block(h, p);
    else sha256_block(h, p);
  }

  void update(const uint8_t* p, size_t n) {
    if (algo == YC_HASH_CRC32) {
      const uint32_t* t = crc_table().t;
      uint32_t c = crc;
      for (size_t i = 0; i < n; ++i) c = t[(c ^ p[i]) & 0xFF] ^ (c >> 8);
      crc = c;
      return;
    }
    blk.total += n;
    if (blk.buf_len > 0) {
      const size_t take = (64 - blk.buf_len) < n ? (64 - blk.buf_len) : n;
      std::memcpy(blk.buf + blk.buf_len, p, take);
      blk.buf_len += take;
      p += take;
      n -= take;
      if (blk.buf_len == 64) {
        block(blk.buf);
        blk.buf_len = 0;
      }
    }
    while (n >= 64) {
      block(p);
      p += 64;
      n -= 64;
    }
    if (n > 0) {
      std::memcpy(blk.buf, p, n);
      blk.buf_len = n;
    }
  }

  size_t digest_size() const {
    switch (algo) {
      case YC_HASH_CRC32: return 4;
      case YC_HASH_MD5: return 16;
      case YC_HASH_SHA1: return 20;
      case YC_HASH_SHA256: return 32;
      default: return 0;
    }
  }

  void finish(uint8_t* out) {
    if (algo == YC_HASH_CRC32) {
      const uint32_t v = crc ^ 0xFFFFFFFFu;
      out[0] = uint8_t(v >> 24); out[1] = uint8_t(v >> 16); out[2] = uint8_t(v >> 8); out[3] = uint8_t(v);
      return;
    }
    const uint64_t bits = blk.total * 8;
    const uint8_t pad0 = 0x80;
    const uint64_t saved = blk.total;
    update(&pad0, 1);
    const uint8_t zero = 0;
    while (blk.buf_len != 56) update(&zero, 1);
    uint8_t len_bytes[8];
    for (int i = 0; i < 8; ++i) {
      // MD5 为小端长度，SHA 系列为大端长度
      len_bytes[i] = algo == YC_HASH_MD5 ? uint8_t(bits >> (8 * i)) : uint8_t(bits >> (56 - 8 * i));
    }
    update(len_bytes, 8);
    blk.total = saved;
    const int words = static_cast<int>(digest_size() / 4);
    for (int i = 0; i < words; ++i) {
      if (algo == YC_HASH_MD5) {
        out[i * 4] = uint8_t(h[i]); out[i * 4 + 1] = uint8_t(h[i] >> 8);
        out[i * 4 + 2] = uint8_t(h[i] >> 16); out[i * 4 + 3] = uint8_t(h[i] >> 24);
      } else {
        out[i * 4] = uint8_t(h[i] >> 24); out[i * 4 + 1] = uint8_t(h[i] >> 16);
        out[i * 4 + 2] = uint8_t(h[i] >> 8); out[i * 4 + 3] = uint8_t(h[i]);
      }
    }
  }
};

namespace {

bool algo_known(int32_t algo) { return algo >= YC_HASH_CRC32 && algo <= YC_HASH_SHA256; }

int32_t finish_into(yc_hasher& hs, uint8_t* out, size_t out_cap, size_t* out_len, const char* where) {
  const size_t need = hs.digest_size();
  if (out_len) *out_len = need;
  if (!out || out_cap < need) return set_error(YC_E_BUFFER_TOO_SMALL, "%s: need %zu bytes", where, need);
  hs.finish(out);
  return YC_OK;
}

}  // namespace

extern "C" {

YC_API int32_t YC_CALL yc_hash_digest_size(int32_t algo) {
  if (!algo_known(algo)) return set_error(YC_E_UNSUPPORTED, "yc_hash_digest_size: unknown algorithm %d", algo);
  yc_hasher h;
  h.algo = algo;
  return static_cast<int32_t>(h.digest_size());
}

YC_API int32_t YC_CALL yc_hash(int32_t algo, const void* data, size_t len, uint8_t* out, size_t out_cap,
                               size_t* out_len) {
  if (!algo_known(algo)) return set_error(YC_E_UNSUPPORTED, "yc_hash: unknown algorithm %d", algo);
  len = resolve_len(static_cast<const char*>(data), len);
  if (!data && len) return set_error(YC_E_INVALID_ARG, "yc_hash: data is NULL");
  yc_hasher h;
  h.algo = algo;
  h.reset();
  h.update(static_cast<const uint8_t*>(data), len);
  return finish_into(h, out, out_cap, out_len, "yc_hash");
}

YC_API int32_t YC_CALL yc_hasher_create(int32_t algo, yc_hasher** out) {
  return guarded("yc_hasher_create", [&]() -> int32_t {
    if (!out) return set_error(YC_E_INVALID_ARG, "yc_hasher_create: out is NULL");
    *out = nullptr;
    if (!algo_known(algo)) return set_error(YC_E_UNSUPPORTED, "yc_hasher_create: unknown algorithm %d", algo);
    auto* h = new yc_hasher();
    h->algo = algo;
    h->reset();
    *out = h;
    return YC_OK;
  });
}

YC_API int32_t YC_CALL yc_hasher_update(yc_hasher* h, const void* data, size_t len) {
  if (!h || (!data && len)) return set_error(YC_E_INVALID_ARG, "yc_hasher_update: invalid argument");
  h->update(static_cast<const uint8_t*>(data), len);
  return YC_OK;
}

YC_API int32_t YC_CALL yc_hasher_final(yc_hasher* h, uint8_t* out, size_t out_cap, size_t* out_len) {
  if (!h) return set_error(YC_E_INVALID_ARG, "yc_hasher_final: hasher is NULL");
  return finish_into(*h, out, out_cap, out_len, "yc_hasher_final");
}

YC_API int32_t YC_CALL yc_hasher_reset(yc_hasher* h) {
  if (!h) return set_error(YC_E_INVALID_ARG, "yc_hasher_reset: hasher is NULL");
  h->reset();
  return YC_OK;
}

YC_API void YC_CALL yc_hasher_destroy(yc_hasher* h) { delete h; }

}  // extern "C"

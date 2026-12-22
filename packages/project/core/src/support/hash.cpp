#include "support/hash.hpp"

#include <cstdio>
#include <cstring>
#include <vector>

namespace box::hash {
namespace {

inline uint32_t rotl32(uint32_t x, int n) { return (x << n) | (x >> (32 - n)); }

inline uint32_t load_le32(const uint8_t* p) {
    return uint32_t(p[0]) | (uint32_t(p[1]) << 8) | (uint32_t(p[2]) << 16) |
           (uint32_t(p[3]) << 24);
}

inline void store_le32(uint8_t* p, uint32_t v) {
    p[0] = uint8_t(v);
    p[1] = uint8_t(v >> 8);
    p[2] = uint8_t(v >> 16);
    p[3] = uint8_t(v >> 24);
}

inline uint32_t load_be32(const uint8_t* p) {
    return (uint32_t(p[0]) << 24) | (uint32_t(p[1]) << 16) | (uint32_t(p[2]) << 8) |
           uint32_t(p[3]);
}

/* 按规范填充：消息 + 0x80 + 0…0 + 大端/小端 64 位位长，补到 64 字节倍数 */
std::vector<uint8_t> pad(const uint8_t* data, size_t len, bool big_endian_len) {
    std::vector<uint8_t> buf(((len + 8) / 64 + 1) * 64);
    if (len) std::memcpy(buf.data(), data, len);
    buf[len] = 0x80;
    const uint64_t bits = uint64_t(len) * 8;
    uint8_t* tail = &buf[buf.size() - 8];
    if (big_endian_len) {
        for (int i = 0; i < 8; i++) tail[i] = uint8_t(bits >> (56 - 8 * i));
    } else {
        for (int i = 0; i < 8; i++) tail[i] = uint8_t(bits >> (8 * i));
    }
    return buf;
}

} // namespace

void md5(const uint8_t* data, size_t len, uint8_t out[16]) {
    static const uint32_t K[64] = {
        0xd76aa478, 0xe8c7b756, 0x242070db, 0xc1bdceee, 0xf57c0faf, 0x4787c62a,
        0xa8304613, 0xfd469501, 0x698098d8, 0x8b44f7af, 0xffff5bb1, 0x895cd7be,
        0x6b901122, 0xfd987193, 0xa679438e, 0x49b40821, 0xf61e2562, 0xc040b340,
        0x265e5a51, 0xe9b6c7aa, 0xd62f105d, 0x02441453, 0xd8a1e681, 0xe7d3fbc8,
        0x21e1cde6, 0xc33707d6, 0xf4d50d87, 0x455a14ed, 0xa9e3e905, 0xfcefa3f8,
        0x676f02d9, 0x8d2a4c8a, 0xfffa3942, 0x8771f681, 0x6d9d6122, 0xfde5380c,
        0xa4beea44, 0x4bdecfa9, 0xf6bb4b60, 0xbebfbc70, 0x289b7ec6, 0xeaa127fa,
        0xd4ef3085, 0x04881d05, 0xd9d4d039, 0xe6db99e5, 0x1fa27cf8, 0xc4ac5665,
        0xf4292244, 0x432aff97, 0xab9423a7, 0xfc93a039, 0x655b59c3, 0x8f0ccc92,
        0xffeff47d, 0x85845dd1, 0x6fa87e4f, 0xfe2ce6e0, 0xa3014314, 0x4e0811a1,
        0xf7537e82, 0xbd3af235, 0x2ad7d2bb, 0xeb86d391,
    };
    static const int S[64] = {7, 12, 17, 22, 7, 12, 17, 22, 7, 12, 17, 22,
                              7, 12, 17, 22, 5, 9,  14, 20, 5, 9,  14, 20,
                              5, 9,  14, 20, 5, 9,  14, 20, 4, 11, 16, 23,
                              4, 11, 16, 23, 4, 11, 16, 23, 4, 11, 16, 23,
                              6, 10, 15, 21, 6, 10, 15, 21, 6, 10, 15, 21,
                              6, 10, 15, 21};

    const std::vector<uint8_t> buf = pad(data, len, false);
    uint32_t h0 = 0x67452301, h1 = 0xefcdab89, h2 = 0x98badcfe, h3 = 0x10325476;

    for (size_t off = 0; off < buf.size(); off += 64) {
        uint32_t M[16];
        for (int i = 0; i < 16; i++) M[i] = load_le32(&buf[off + 4 * i]);

        uint32_t A = h0, B = h1, C = h2, D = h3;
        for (int i = 0; i < 64; i++) {
            uint32_t F;
            int g;
            if (i < 16) {
                F = (B & C) | (~B & D);
                g = i;
            } else if (i < 32) {
                F = (D & B) | (~D & C);
                g = (5 * i + 1) % 16;
            } else if (i < 48) {
                F = B ^ C ^ D;
                g = (3 * i + 5) % 16;
            } else {
                F = C ^ (B | ~D);
                g = (7 * i) % 16;
            }
            const uint32_t tmp = D;
            D = C;
            C = B;
            B += rotl32(F + A + K[i] + M[g], S[i]);
            A = tmp;
        }
        h0 += A;
        h1 += B;
        h2 += C;
        h3 += D;
    }
    store_le32(out + 0, h0);
    store_le32(out + 4, h1);
    store_le32(out + 8, h2);
    store_le32(out + 12, h3);
}

void sha1(const uint8_t* data, size_t len, uint8_t out[20]) {
    const std::vector<uint8_t> buf = pad(data, len, true);
    uint32_t h[5] = {0x67452301, 0xEFCDAB89, 0x98BADCFE, 0x10325476, 0xC3D2E1F0};

    for (size_t off = 0; off < buf.size(); off += 64) {
        uint32_t w[80];
        for (int i = 0; i < 16; i++) w[i] = load_be32(&buf[off + 4 * i]);
        for (int i = 16; i < 80; i++)
            w[i] = rotl32(w[i - 3] ^ w[i - 8] ^ w[i - 14] ^ w[i - 16], 1);

        uint32_t a = h[0], b = h[1], c = h[2], d = h[3], e = h[4];
        for (int i = 0; i < 80; i++) {
            uint32_t f, k;
            if (i < 20) {
                f = (b & c) | (~b & d);
                k = 0x5A827999;
            } else if (i < 40) {
                f = b ^ c ^ d;
                k = 0x6ED9EBA1;
            } else if (i < 60) {
                f = (b & c) | (b & d) | (c & d);
                k = 0x8F1BBCDC;
            } else {
                f = b ^ c ^ d;
                k = 0xCA62C1D6;
            }
            const uint32_t tmp = rotl32(a, 5) + f + e + k + w[i];
            e = d;
            d = c;
            c = rotl32(b, 30);
            b = a;
            a = tmp;
        }
        h[0] += a;
        h[1] += b;
        h[2] += c;
        h[3] += d;
        h[4] += e;
    }
    uint8_t* p = out;
    for (int i = 0; i < 5; i++) {
        const uint32_t v = h[i];
        *p++ = uint8_t(v >> 24);
        *p++ = uint8_t(v >> 16);
        *p++ = uint8_t(v >> 8);
        *p++ = uint8_t(v);
    }
}

void sha256_main(const uint32_t IV[8], const uint8_t* data, size_t len, uint8_t out[32]) {
    static const uint32_t K[64] = {
        0x428a2f98, 0x71374491, 0xb5c0fbcf, 0xe9b5dba5, 0x3956c25b, 0x59f111f1,
        0x923f82a4, 0xab1c5ed5, 0xd807aa98, 0x12835b01, 0x243185be, 0x550c7dc3,
        0x72be5d74, 0x80deb1fe, 0x9bdc06a7, 0xc19bf174, 0xe49b69c1, 0xefbe4786,
        0x0fc19dc6, 0x240ca1cc, 0x2de92c6f, 0x4a7484aa, 0x5cb0a9dc, 0x76f988da,
        0x983e5152, 0xa831c66d, 0xb00327c8, 0xbf597fc7, 0xc6e00bf3, 0xd5a79147,
        0x06ca6351, 0x14292967, 0x27b70a85, 0x2e1b2138, 0x4d2c6dfc, 0x53380d13,
        0x650a7354, 0x766a0abb, 0x81c2c92e, 0x92722c85, 0xa2bfe8a1, 0xa81a664b,
        0xc24b8b70, 0xc76c51a3, 0xd192e819, 0xd6990624, 0xf40e3585, 0x106aa070,
        0x19a4c116, 0x1e376c08, 0x2748774c, 0x34b0bcb5, 0x391c0cb3, 0x4ed8aa4a,
        0x5b9cca4f, 0x682e6ff3, 0x748f82ee, 0x78a5636f, 0x84c87814, 0x8cc70208,
        0x90befffa, 0xa4506ceb, 0xbef9a3f7, 0xc67178f2,
    };
    const std::vector<uint8_t> buf = pad(data, len, true);
    uint32_t h[8];
    for (int i = 0; i < 8; i++) h[i] = IV[i];

    const auto ror = [](uint32_t x, int n) { return (x >> n) | (x << (32 - n)); };

    for (size_t off = 0; off < buf.size(); off += 64) {
        uint32_t w[64];
        for (int i = 0; i < 16; i++) w[i] = load_be32(&buf[off + 4 * i]);
        for (int i = 16; i < 64; i++) {
            const uint32_t s0 = ror(w[i - 15], 7) ^ ror(w[i - 15], 18) ^ (w[i - 15] >> 3);
            const uint32_t s1 = ror(w[i - 2], 17) ^ ror(w[i - 2], 19) ^ (w[i - 2] >> 10);
            w[i] = w[i - 16] + s0 + w[i - 7] + s1;
        }
        uint32_t a = h[0], b = h[1], c = h[2], d = h[3];
        uint32_t e = h[4], f = h[5], g = h[6], hh = h[7];
        for (int i = 0; i < 64; i++) {
            const uint32_t S1 = ror(e, 6) ^ ror(e, 11) ^ ror(e, 25);
            const uint32_t ch = (e & f) ^ (~e & g);
            const uint32_t t1 = hh + S1 + ch + K[i] + w[i];
            const uint32_t S0 = ror(a, 2) ^ ror(a, 13) ^ ror(a, 22);
            const uint32_t maj = (a & b) ^ (a & c) ^ (b & c);
            const uint32_t t2 = S0 + maj;
            hh = g;
            g = f;
            f = e;
            e = d + t1;
            d = c;
            c = b;
            b = a;
            a = t1 + t2;
        }
        h[0] += a;
        h[1] += b;
        h[2] += c;
        h[3] += d;
        h[4] += e;
        h[5] += f;
        h[6] += g;
        h[7] += hh;
    }
    uint8_t* p = out;
    for (int i = 0; i < 8; i++) {
        const uint32_t v = h[i];
        *p++ = uint8_t(v >> 24);
        *p++ = uint8_t(v >> 16);
        *p++ = uint8_t(v >> 8);
        *p++ = uint8_t(v);
    }
}

std::string to_hex(const uint8_t* p, size_t n) {
    static const char* k_hex = "0123456789abcdef";
    std::string s;
    s.reserve(n * 2);
    for (size_t i = 0; i < n; i++) {
        s.push_back(k_hex[p[i] >> 4]);
        s.push_back(k_hex[p[i] & 0xF]);
    }
    return s;
}

std::string md5_hex(const std::string& s) {
    uint8_t d[16];
    md5(reinterpret_cast<const uint8_t*>(s.data()), s.size(), d);
    return to_hex(d, sizeof d);
}

std::string sha1_hex(const std::string& s) {
    uint8_t d[20];
    sha1(reinterpret_cast<const uint8_t*>(s.data()), s.size(), d);
    return to_hex(d, sizeof d);
}

std::string sha256_hex(const std::string& s) {
    uint8_t d[32];
    sha256(reinterpret_cast<const uint8_t*>(s.data()), s.size(), d);
    return to_hex(d, sizeof d);
}

/* ---- SHA-512（FIPS 180-4：1024-bit 块，128-bit 大端位长） ---- */

void sha512_main(const uint64_t IV[8], const uint8_t* data, size_t len, uint8_t out[64]) {
    static const uint64_t K[80] = {
        0x428a2f98d728ae22, 0x7137449123ef65cd, 0xb5c0fbcfec4d3b2f,
        0xe9b5dba58189dbbc, 0x3956c25bf348b538, 0x59f111f1b605d019,
        0x923f82a4af194f9b, 0xab1c5ed5da6d8118, 0xd807aa98a3030242,
        0x12835b0145706fbe, 0x243185be4ee4b28c, 0x550c7dc3d5ffb4e2,
        0x72be5d74f27b896f, 0x80deb1fe3b1696b1, 0x9bdc06a725c71235,
        0xc19bf174cf692694, 0xe49b69c19ef14ad2, 0xefbe4786384f25e3,
        0x0fc19dc68b8cd5b5, 0x240ca1cc77ac9c65, 0x2de92c6f592b0275,
        0x4a7484aa6ea6e483, 0x5cb0a9dcbd41fbd4, 0x76f988da831153b5,
        0x983e5152ee66dfab, 0xa831c66d2db43210, 0xb00327c898fb213f,
        0xbf597fc7beef0ee4, 0xc6e00bf33da88fc2, 0xd5a79147930aa725,
        0x06ca6351e003826f, 0x142929670a0e6e70, 0x27b70a8546d22ffc,
        0x2e1b21385c26c926, 0x4d2c6dfc5ac42aed, 0x53380d139d95b3df,
        0x650a73548baf63de, 0x766a0abb3c77b2a8, 0x81c2c92e47edaee6,
        0x92722c851482353b, 0xa2bfe8a14cf10364, 0xa81a664bbc423001,
        0xc24b8b70d0f89791, 0xc76c51a30654be30, 0xd192e819d6ef5218,
        0xd69906245565a910, 0xf40e35855771202a, 0x106aa07032bbd1b8,
        0x19a4c116b8d2d0c8, 0x1e376c085141ab53, 0x2748774cdf8eeb99,
        0x34b0bcb5e19b48a8, 0x391c0cb3c5c95a63, 0x4ed8aa4ae3418acb,
        0x5b9cca4f7763e373, 0x682e6ff3d6b2b8a3, 0x748f82ee5defb2fc,
        0x78a5636f43172f60, 0x84c87814a1f0ab72, 0x8cc702081a6439ec,
        0x90befffa23631e28, 0xa4506cebde82bde9, 0xbef9a3f7b2c67915,
        0xc67178f2e372532b, 0xca273eceea26619c, 0xd186b8c721c0c207,
        0xeada7dd6cde0eb1e, 0xf57d4f7fee6ed178, 0x06f067aa72176fba,
        0x0a637dc5a2c898a6, 0x113f9804bef90dae, 0x1b710b35131c471b,
        0x28db77f523047d84, 0x32caab7b40c72493, 0x3c9ebe0a15c9bebc,
        0x431d67c49c100d4c, 0x4cc5d4becb3e42b6, 0x597f299cfc657e2a,
        0x5fcb6fab3ad6faec, 0x6c44198c4a475817,
    };

    // 128 字节块填充：消息 + 0x80 + 0…0 + 大端 128 位位长
    std::vector<uint8_t> buf(((len + 16) / 128 + 1) * 128);
    if (len) std::memcpy(buf.data(), data, len);
    buf[len] = 0x80;
    const uint64_t bits = uint64_t(len) * 8;
    uint8_t* tail = &buf[buf.size() - 16]; // 长度 64 位在 wasm/64 位平台都够用
    for (int i = 0; i < 8; i++) tail[8 + i] = uint8_t(bits >> (56 - 8 * i));

    const auto rotr = [](uint64_t x, int n) { return (x >> n) | (x << (64 - n)); };
    const auto load_be64 = [](const uint8_t* p) {
        uint64_t v = 0;
        for (int i = 0; i < 8; i++) v = (v << 8) | p[i];
        return v;
    };

    uint64_t h[8];
    for (int i = 0; i < 8; i++) h[i] = IV[i];

    for (size_t off = 0; off < buf.size(); off += 128) {
        uint64_t w[80];
        for (int i = 0; i < 16; i++) w[i] = load_be64(&buf[off + 8 * i]);
        for (int i = 16; i < 80; i++) {
            const uint64_t s0 = rotr(w[i - 15], 1) ^ rotr(w[i - 15], 8) ^ (w[i - 15] >> 7);
            const uint64_t s1 = rotr(w[i - 2], 19) ^ rotr(w[i - 2], 61) ^ (w[i - 2] >> 6);
            w[i] = w[i - 16] + s0 + w[i - 7] + s1;
        }
        uint64_t a = h[0], b = h[1], c = h[2], d = h[3];
        uint64_t e = h[4], f = h[5], g = h[6], hh = h[7];
        for (int i = 0; i < 80; i++) {
            const uint64_t S1 = rotr(e, 14) ^ rotr(e, 18) ^ rotr(e, 41);
            const uint64_t ch = (e & f) ^ (~e & g);
            const uint64_t t1 = hh + S1 + ch + K[i] + w[i];
            const uint64_t S0 = rotr(a, 28) ^ rotr(a, 34) ^ rotr(a, 39);
            const uint64_t maj = (a & b) ^ (a & c) ^ (b & c);
            const uint64_t t2 = S0 + maj;
            hh = g;
            g = f;
            f = e;
            e = d + t1;
            d = c;
            c = b;
            b = a;
            a = t1 + t2;
        }
        const uint64_t nv[8] = {a, b, c, d, e, f, g, hh};
        for (int i = 0; i < 8; i++) h[i] += nv[i];
    }
    uint8_t* p = out;
    for (int i = 0; i < 8; i++)
        for (int j = 7; j >= 0; j--) *p++ = uint8_t(h[i] >> (8 * j));
}

std::string sha512_hex(const std::string& s) {
    uint8_t d[64];
    sha512(reinterpret_cast<const uint8_t*>(s.data()), s.size(), d);
    return to_hex(d, sizeof d);
}

/* ---- SHA-224 / SHA-384（FIPS 180-4 变 IV + 截断变体） ---- */

void sha256(const uint8_t* data, size_t len, uint8_t out[32]) {
    static const uint32_t IV[8] = {0x6a09e667, 0xbb67ae85, 0x3c6ef372, 0xa54ff53a,
                                   0x510e527f, 0x9b05688c, 0x1f83d9ab, 0x5be0cd19};
    sha256_main(IV, data, len, out);
}

void sha224(const uint8_t* data, size_t len, uint8_t out[28]) {
    static const uint32_t IV[8] = {0xc1059ed8, 0x367cd507, 0x3070dd17, 0xf70e5939,
                                   0xffc00b31, 0x68581511, 0x64f98fa7, 0xbefa4fa4};
    uint8_t full[32];
    sha256_main(IV, data, len, full);
    std::memcpy(out, full, 28);
}

void sha512(const uint8_t* data, size_t len, uint8_t out[64]) {
    static const uint64_t IV[8] = {
        0x6a09e667f3bcc908, 0xbb67ae8584caa73b, 0x3c6ef372fe94f82b,
        0xa54ff53a5f1d36f1, 0x510e527fade682d1, 0x9b05688c2b3e6c1f,
        0x1f83d9abfb41bd6b, 0x5be0cd19137e2179,
    };
    sha512_main(IV, data, len, out);
}

void sha384(const uint8_t* data, size_t len, uint8_t out[48]) {
    static const uint64_t IV[8] = {
        0xcbbb9d5dc1059ed8, 0x629a292a367cd507, 0x9159015a3070dd17,
        0x152fecd8f70e5939, 0x67332667ffc00b31, 0x8eb44a8768581511,
        0xdb0c2e0d64f98fa7, 0x47b5481dbefa4fa4,
    };
    uint8_t full[64];
    sha512_main(IV, data, len, full);
    std::memcpy(out, full, 48);
}

std::string sha224_hex(const std::string& s) {
    uint8_t d[28];
    sha224(reinterpret_cast<const uint8_t*>(s.data()), s.size(), d);
    return to_hex(d, sizeof d);
}

std::string sha384_hex(const std::string& s) {
    uint8_t d[48];
    sha384(reinterpret_cast<const uint8_t*>(s.data()), s.size(), d);
    return to_hex(d, sizeof d);
}

/* ---- HMAC（RFC 2104 通用化；sha1/256 块长 64，sha512 块长 128） ---- */

using hash_fn = void (*)(const uint8_t*, size_t, uint8_t*);

std::string hmac_hex(hash_fn f, size_t block, size_t out_len, const std::string& key,
                     const std::string& data) {
    std::string k = key;
    if (k.size() > block) {
        std::vector<uint8_t> d(out_len);
        f(reinterpret_cast<const uint8_t*>(k.data()), k.size(), d.data());
        k.assign(reinterpret_cast<const char*>(d.data()), out_len);
    }
    k.resize(block, '\0');
    std::vector<uint8_t> ipad(block), opad(block);
    for (size_t i = 0; i < block; i++) {
        ipad[i] = uint8_t(k[i] ^ 0x36);
        opad[i] = uint8_t(k[i] ^ 0x5c);
    }
    std::string msg = std::string(reinterpret_cast<const char*>(ipad.data()), block) + data;
    std::vector<uint8_t> inner(out_len);
    f(reinterpret_cast<const uint8_t*>(msg.data()), msg.size(), inner.data());
    std::string outer(reinterpret_cast<const char*>(opad.data()), block);
    outer += std::string(reinterpret_cast<const char*>(inner.data()), out_len);
    std::vector<uint8_t> mac(out_len);
    f(reinterpret_cast<const uint8_t*>(outer.data()), outer.size(), mac.data());
    return to_hex(mac.data(), out_len);
}

std::string hmac_sha1_hex(const std::string& key, const std::string& data) {
    return hmac_hex(sha1, 64, 20, key, data);
}

std::string hmac_sha256_hex(const std::string& key, const std::string& data) {
    return hmac_hex(sha256, 64, 32, key, data);
}

std::string hmac_sha512_hex(const std::string& key, const std::string& data) {
    return hmac_hex(sha512, 128, 64, key, data);
}

/* ---- SM3（GB/T 32905-2016）---- */

namespace {

const uint32_t sm3_iv[8] = {0x7380166f, 0x4914b2b9, 0x172442d7, 0xda8a0600,
                            0xa96f30bc, 0x163138aa, 0xe38dee4d, 0xb0fb0e4e};

inline uint32_t sm3_p0(uint32_t x) { return x ^ rotl32(x, 9) ^ rotl32(x, 17); }
inline uint32_t sm3_p1(uint32_t x) { return x ^ rotl32(x, 15) ^ rotl32(x, 23); }

} // namespace

void sm3(const uint8_t* data, size_t len, uint8_t out[32]) {
    const std::vector<uint8_t> buf = pad(data, len, true);
    uint32_t v[8];
    for (int i = 0; i < 8; i++) v[i] = sm3_iv[i];

    for (size_t off = 0; off < buf.size(); off += 64) {
        uint32_t w[68];
        for (int i = 0; i < 16; i++) w[i] = load_be32(&buf[off + 4 * i]);
        for (int i = 16; i < 68; i++)
            w[i] = sm3_p1(w[i - 16] ^ w[i - 9] ^ rotl32(w[i - 3], 15)) ^
                   rotl32(w[i - 13], 7) ^ w[i - 6];

        uint32_t a = v[0], b = v[1], c = v[2], d = v[3];
        uint32_t e = v[4], f = v[5], g = v[6], h = v[7];
        for (int j = 0; j < 64; j++) {
            const uint32_t t = j < 16 ? 0x79cc4519 : 0x7a879d8a;
            // T_j 循环左移 j 位（j 为 32 的倍数时不动，避免 rotl32 的 n=0 越界移位）
            const uint32_t tj = j % 32 ? rotl32(t, j % 32) : t;
            const uint32_t ss1 = rotl32(rotl32(a, 12) + e + tj, 7);
            const uint32_t ss2 = ss1 ^ rotl32(a, 12);
            const uint32_t tt1 = (j < 16 ? a ^ b ^ c : (a & b) | (a & c) | (b & c)) + d +
                                 ss2 + (w[j] ^ w[j + 4]);
            const uint32_t tt2 = (j < 16 ? e ^ f ^ g : (e & f) | (~e & g)) + h + ss1 +
                                 w[j];
            d = c;
            c = rotl32(b, 9);
            b = a;
            a = tt1;
            h = g;
            g = rotl32(f, 19);
            f = e;
            e = sm3_p0(tt2);
        }
        v[0] ^= a;
        v[1] ^= b;
        v[2] ^= c;
        v[3] ^= d;
        v[4] ^= e;
        v[5] ^= f;
        v[6] ^= g;
        v[7] ^= h;
    }
    for (int i = 0; i < 8; i++) {
        out[4 * i] = uint8_t(v[i] >> 24);
        out[4 * i + 1] = uint8_t(v[i] >> 16);
        out[4 * i + 2] = uint8_t(v[i] >> 8);
        out[4 * i + 3] = uint8_t(v[i]);
    }
}

std::string sm3_hex(const std::string& s) {
    uint8_t d[32];
    sm3(reinterpret_cast<const uint8_t*>(s.data()), s.size(), d);
    return to_hex(d, 32);
}

/* ---- CRC-32（ISO 3309，zlib 同口径） ---- */

uint32_t crc32(const uint8_t* data, size_t len) {
    uint32_t crc = 0xFFFFFFFFu;
    for (size_t i = 0; i < len; i++) {
        crc ^= data[i];
        for (int b = 0; b < 8; b++)
            crc = (crc >> 1) ^ (0xEDB88320u & (0u - (crc & 1u)));
    }
    return crc ^ 0xFFFFFFFFu;
}

std::string crc32_hex(const std::string& s) {
    char buf[9];
    std::snprintf(buf, sizeof buf, "%08x", crc32(reinterpret_cast<const uint8_t*>(s.data()),
                                                 s.size()));
    return buf;
}

} // namespace box::hash

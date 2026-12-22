#include "support/crypto.hpp"

#include "support/hash.hpp"

#include <algorithm>
#include <cstdint>
#include <cstring>
#include <utility>

// tiny-AES 以源码包含进两个命名空间，各得一个密钥长度变体。
// 注意：先把 <string.h>/<stdint.h>/<stddef.h> 在全局作用域消费掉，
// 否则首次展开时这些系统头会被包进命名空间。
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#define CBC 1
#define ECB 1
#define CTR 1
#define AES128 1
namespace tiny_aes128 {
#include "../../third_party/tiny-aes/aes.c"
}
#undef AES128
#undef _AES_H_

#define AES192 1
namespace tiny_aes192 {
#include "../../third_party/tiny-aes/aes.c"
}
#undef AES192
#undef _AES_H_

#define AES256 1
namespace tiny_aes256 {
#include "../../third_party/tiny-aes/aes.c"
}
#undef AES256

namespace box::crypto {
namespace {

/* EVP_BytesToKey（OpenSSL 传统 KDF）：MD5、迭代 1 轮、无 count。
 * D_i = MD5(D_{i-1} || pass || salt)，拼接 D_1…D_n 截取 n 字节。
 * 与 `openssl enc -pass pass:…`（默认 -md md5）和 CryptoJS.AES 默认口径一致。 */
std::string evp_bytes_to_key_md5(const std::string& pass, const std::string& salt,
                                 size_t need) {
    std::string out;
    std::string prev;
    while (out.size() < need) {
        const std::string data = prev + pass + salt;
        uint8_t d[16];
        box::hash::md5(reinterpret_cast<const uint8_t*>(data.data()), data.size(), d);
        prev.assign(reinterpret_cast<const char*>(d), sizeof d);
        out += prev;
    }
    out.resize(need);
    return out;
}

} // namespace

/* 按 mode 驱动某个 tiny-aes 命名空间变体（三变体函数签名完全一致）。
 * 填充由调用方负责（pad_pkcs7/unpad_pkcs7），本层只做分组/流运算。 */
#define AES_RUN(NS)                                                            \
    do {                                                                       \
        NS::AES_ctx ctx;                                                       \
        NS::AES_init_ctx_iv(&ctx, reinterpret_cast<const uint8_t*>(key.data()), \
                            reinterpret_cast<const uint8_t*>(iv.data()));      \
        uint8_t* p = reinterpret_cast<uint8_t*>(&(*out)[0]);                   \
        const size_t len = out->size();                                        \
        if (mode == "cbc") {                                                   \
            if (op == "encrypt") NS::AES_CBC_encrypt_buffer(&ctx, p, len);     \
            else NS::AES_CBC_decrypt_buffer(&ctx, p, len);                     \
        } else if (mode == "ctr") {                                            \
            NS::AES_CTR_xcrypt_buffer(&ctx, p, len);                           \
        } else { /* ecb */                                                     \
            for (size_t i = 0; i < len; i += 16) {                             \
                if (op == "encrypt") NS::AES_ECB_encrypt(&ctx, p + i);         \
                else NS::AES_ECB_decrypt(&ctx, p + i);                         \
            }                                                                  \
        }                                                                      \
    } while (0)

bool aes_raw(const std::string& op, const std::string& mode, const std::string& key,
             const std::string& iv, const std::string& in, std::string* out,
             std::string* err) {
    if (op != "encrypt" && op != "decrypt") {
        *err = "op 必须是 encrypt 或 decrypt";
        return false;
    }
    if (mode != "cbc" && mode != "ctr" && mode != "ecb") {
        *err = "mode 必须是 cbc、ctr 或 ecb";
        return false;
    }
    if (key.size() != 16 && key.size() != 24 && key.size() != 32) {
        *err = "密钥长度必须是 16、24 或 32 字节（AES-128/192/256）";
        return false;
    }
    if (mode == "ecb") {
        if (!iv.empty()) {
            *err = "ECB 模式不使用 IV";
            return false;
        }
    } else if (iv.size() != 16) {
        *err = "IV 长度必须是 16 字节";
        return false;
    }
    if (mode != "ctr" && (in.empty() || in.size() % 16 != 0)) {
        *err = mode == "cbc" ? "CBC 模式输入长度必须是 16 的倍数（先做 PKCS7 填充）"
                             : "ECB 模式输入长度必须是 16 的倍数（先做 PKCS7 填充）";
        return false;
    }

    *out = in;
    if (key.size() == 16) {
        AES_RUN(tiny_aes128);
    } else if (key.size() == 24) {
        AES_RUN(tiny_aes192);
    } else {
        AES_RUN(tiny_aes256);
    }
    return true;
}

/* ---- AES-GCM（NIST SP 800-38D）----
 * J0 = nonce || 0x00000001（12 字节 nonce 口径）；H = E_K(0^128)；
 * 计数器 CB_1 = inc32(J0)；tag = GHASH(A, C) ⊕ E_K(J0)。 */

namespace {

using block_fn = void (*)(const void* ctx, uint8_t* buf);

/* GF(2^128) 乘法：MSB-first 位迭代，右移 + 0xE1 归约（GCM 约定） */
void gf128_mul(uint8_t x[16], const uint8_t y[16]) {
    uint8_t z[16] = {0};
    uint8_t v[16];
    std::memcpy(v, y, 16);
    for (int i = 0; i < 128; i++) {
        if ((x[i / 8] >> (7 - (i % 8))) & 1) {
            for (int j = 0; j < 16; j++) z[j] ^= v[j];
        }
        const bool lsb = v[15] & 1;
        for (int j = 15; j > 0; j--) v[j] = uint8_t((v[j] >> 1) | (v[j - 1] << 7));
        v[0] >>= 1;
        if (lsb) v[0] ^= 0xe1;
    }
    std::memcpy(x, z, 16);
}

/* GHASH：Y = ((A 分块)·H, (C 分块)·H, 长度块)·H；块间右侧补零 */
void ghash(block_fn enc, const void* ctx, const uint8_t h[16],
           const std::string& a, const std::string& c, uint8_t y[16]) {
    std::memset(y, 0, 16);
    const auto absorb = [&](const std::string& data) {
        size_t off = 0;
        while (off + 16 <= data.size()) {
            for (size_t i = 0; i < 16; i++) y[i] ^= uint8_t(data[off + i]);
            gf128_mul(y, h);
            off += 16;
        }
        if (off < data.size()) {
            for (size_t i = 0; off + i < data.size(); i++)
                y[i] ^= uint8_t(data[off + i]);
            gf128_mul(y, h);
        }
    };
    absorb(a);
    absorb(c);
    uint8_t lenblk[16] = {0};
    const uint64_t abits = uint64_t(a.size()) * 8;
    const uint64_t cbits = uint64_t(c.size()) * 8;
    for (int i = 0; i < 8; i++) {
        lenblk[i] = uint8_t(abits >> (8 * (7 - i)));
        lenblk[8 + i] = uint8_t(cbits >> (8 * (7 - i)));
    }
    for (size_t i = 0; i < 16; i++) y[i] ^= lenblk[i];
    gf128_mul(y, h);
}

/* 计数器块最后 4 字节按大端 32 位递增 */
void inc32(uint8_t blk[16]) {
    for (int i = 15; i >= 12; i--) {
        if (++blk[i] != 0) break;
    }
}

} // namespace

bool aes_gcm(const std::string& op, const std::string& key, const std::string& nonce,
             const std::string& aad, const std::string& in, const std::string& tag_in,
             std::string* out, std::string* tag_out, std::string* err) {
    if (op != "encrypt" && op != "decrypt") {
        *err = "op 必须是 encrypt 或 decrypt";
        return false;
    }
    if (key.size() != 16 && key.size() != 24 && key.size() != 32) {
        *err = "密钥长度必须是 16、24 或 32 字节（AES-128/192/256）";
        return false;
    }
    if (nonce.size() != 12) {
        *err = "GCM nonce 必须恰为 12 字节";
        return false;
    }
    if (op == "decrypt" && tag_in.size() != 16) {
        *err = "GCM tag 必须恰为 16 字节";
        return false;
    }

    /* 按密钥长度选定变体的块加密 */
    block_fn enc = nullptr;
    const void* ctxp = nullptr;
    tiny_aes128::AES_ctx ctx128;
    tiny_aes192::AES_ctx ctx192;
    tiny_aes256::AES_ctx ctx256;
    const auto* k = reinterpret_cast<const uint8_t*>(key.data());
    if (key.size() == 16) {
        tiny_aes128::AES_init_ctx(&ctx128, k);
        enc = reinterpret_cast<block_fn>(&tiny_aes128::AES_ECB_encrypt);
        ctxp = &ctx128;
    } else if (key.size() == 24) {
        tiny_aes192::AES_init_ctx(&ctx192, k);
        enc = reinterpret_cast<block_fn>(&tiny_aes192::AES_ECB_encrypt);
        ctxp = &ctx192;
    } else {
        tiny_aes256::AES_init_ctx(&ctx256, k);
        enc = reinterpret_cast<block_fn>(&tiny_aes256::AES_ECB_encrypt);
        ctxp = &ctx256;
    }

    /* H = E_K(0^128)；J0 = nonce || 0x00000001 */
    uint8_t h[16] = {0};
    enc(ctxp, h);
    uint8_t j0[16];
    std::memcpy(j0, nonce.data(), 12);
    j0[12] = j0[13] = j0[14] = 0;
    j0[15] = 1;

    /* CTR：计数器从 inc32(J0) 开始（加解密同运算） */
    std::string result = in;
    if (!result.empty()) {
        uint8_t cb[16];
        std::memcpy(cb, j0, 16);
        inc32(cb);
        auto* p = reinterpret_cast<uint8_t*>(&result[0]);
        for (size_t off = 0; off < result.size(); off += 16) {
            uint8_t ks[16];
            std::memcpy(ks, cb, 16);
            enc(ctxp, ks);
            const size_t n = std::min<size_t>(16, result.size() - off);
            for (size_t i = 0; i < n; i++) p[off + i] ^= ks[i];
            inc32(cb);
        }
    }

    /* tag = GHASH(A, C) ⊕ E_K(J0)；GHASH 输入必须是密文（加密时 = result） */
    const std::string& ct_ref = op == "encrypt" ? result : in;
    uint8_t s[16];
    ghash(enc, ctxp, h, aad, ct_ref, s);
    uint8_t ej0[16];
    std::memcpy(ej0, j0, 16);
    enc(ctxp, ej0);
    uint8_t tag[16];
    for (size_t i = 0; i < 16; i++) tag[i] = uint8_t(s[i] ^ ej0[i]);

    if (op == "decrypt") {
        uint8_t diff = 0;
        for (size_t i = 0; i < 16; i++)
            diff = uint8_t(diff | (tag[i] ^ uint8_t(tag_in[i])));
        if (diff != 0) {
            *err = "GCM 认证失败：密文、AAD 或 tag 不匹配（数据被篡改或密钥错误）";
            return false;
        }
    }

    *out = std::move(result);
    if (op == "encrypt" && tag_out)
        tag_out->assign(reinterpret_cast<const char*>(tag), 16);
    return true;
}

bool aes_envelope(const std::string& op, const std::string& mode,
                  const std::string& passphrase, const std::string& salt,
                  const std::string& in, std::string* out, std::string* err) {
    if (passphrase.empty()) {
        *err = "口令不能为空";
        return false;
    }
    if (mode != "cbc" && mode != "ctr") {
        *err = "mode 必须是 cbc 或 ctr";
        return false;
    }

    const size_t keylen = 32; // AES-256（CryptoJS 默认 256 位密钥）
    const std::string magic = "Salted__";

    if (op == "encrypt") {
        if (salt.size() != 8) {
            *err = "盐必须恰为 8 字节";
            return false;
        }
        const std::string dk = evp_bytes_to_key_md5(passphrase, salt, keylen + 16);
        const std::string key = dk.substr(0, keylen);
        const std::string iv = dk.substr(keylen, 16);

        const std::string data = mode == "cbc" ? pad_pkcs7(in) : in; // CTR 流式不填充
        std::string enc;
        if (!aes_raw("encrypt", mode, key, iv, data, &enc, err)) return false;
        *out = magic + salt + enc;
        return true;
    }

    if (op != "decrypt") {
        *err = "op 必须是 encrypt 或 decrypt";
        return false;
    }
    if (in.size() < magic.size() + 8 + 1 || in.compare(0, magic.size(), magic) != 0) {
        *err = "不是合法的信封格式（缺少 Salted__ 头或长度不足）";
        return false;
    }
    const std::string env_salt = in.substr(magic.size(), 8);
    const std::string dk = evp_bytes_to_key_md5(passphrase, env_salt, keylen + 16);
    const std::string key = dk.substr(0, keylen);
    const std::string iv = dk.substr(keylen, 16);

    std::string body = in.substr(magic.size() + 8);
    if (mode == "cbc" && body.size() % 16 != 0) {
        *err = "CBC 密文长度必须是 16 的倍数";
        return false;
    }
    std::string plain;
    if (!aes_raw("decrypt", mode, key, iv, body, &plain, err)) return false;
    if (mode == "cbc" && !unpad_pkcs7(&plain, err)) return false;
    *out = std::move(plain);
    return true;
}

std::string pad_pkcs7(const std::string& in) {
    const uint8_t n = uint8_t(16 - in.size() % 16);
    return in + std::string(size_t(n), char(n));
}

bool unpad_pkcs7(std::string* in_out, std::string* err) {
    if (in_out->empty() || in_out->size() % 16 != 0) {
        *err = "填充校验失败：长度不是 16 的倍数";
        return false;
    }
    const uint8_t n = uint8_t((*in_out)[in_out->size() - 1]);
    if (n < 1 || n > 16) {
        *err = "填充校验失败：填充字节数非法";
        return false;
    }
    for (size_t i = in_out->size() - n; i < in_out->size(); i++) {
        if (uint8_t((*in_out)[i]) != n) {
            *err = "填充校验失败：填充内容不合法（密钥错误或密文损坏）";
            return false;
        }
    }
    in_out->resize(in_out->size() - n);
    return true;
}

std::string pbkdf2_hmac_sha256(const std::string& pass, const std::string& salt,
                               int iterations, size_t dk_len) {
    if (iterations < 1) iterations = 1;
    const auto hex_to_raw = [](const std::string& hex) {
        std::string raw;
        raw.reserve(hex.size() / 2);
        const auto hv = [](char c) {
            if (c >= '0' && c <= '9') return int(c - '0');
            if (c >= 'a' && c <= 'f') return int(c - 'a' + 10);
            return int(c - 'A' + 10);
        };
        for (size_t i = 0; i + 1 < hex.size(); i += 2)
            raw.push_back(char(hv(hex[i]) * 16 + hv(hex[i + 1])));
        return raw;
    };

    std::string out;
    const uint32_t blocks = uint32_t((dk_len + 31) / 32);
    for (uint32_t i = 1; i <= blocks && out.size() < dk_len; i++) {
        const std::string salt_block =
            salt + std::string{char(uint8_t(i >> 24)), char(uint8_t(i >> 16)),
                               char(uint8_t(i >> 8)), char(uint8_t(i))};
        // U_1 = HMAC(pass, salt || INT(i))，U_j = HMAC(pass, U_{j-1})，逐块异或累积
        std::string u = hex_to_raw(box::hash::hmac_sha256_hex(pass, salt_block));
        std::string acc = u;
        for (int j = 1; j < iterations; j++) {
            u = hex_to_raw(box::hash::hmac_sha256_hex(pass, u));
            for (size_t k = 0; k < 32; k++) acc[k] = char(uint8_t(acc[k]) ^ uint8_t(u[k]));
        }
        out += acc;
    }
    out.resize(dk_len);
    return out;
}

/* ==================== 常见算法补全（DEV-30） ==================== */

namespace {

inline uint32_t rotl(uint32_t x, int n) { return n ? (x << n) | (x >> (32 - n)) : x; }

inline uint64_t load_be64(const uint8_t* p) {
    uint64_t v = 0;
    for (int i = 0; i < 8; i++) v = (v << 8) | p[i];
    return v;
}

inline void store_be64(uint64_t v, uint8_t* p) {
    for (int i = 7; i >= 0; i--) {
        p[i] = uint8_t(v);
        v >>= 8;
    }
}

inline uint32_t load_be32(const uint8_t* p) {
    return (uint32_t(p[0]) << 24) | (uint32_t(p[1]) << 16) | (uint32_t(p[2]) << 8) |
           uint32_t(p[3]);
}

/* ---- DES（FIPS 46-3）。位置表均为规范原表：1 起编号，1 为最高位 ---- */

const uint8_t des_ip[64] = {
    58, 50, 42, 34, 26, 18, 10, 2,  60, 52, 44, 36, 28, 20, 12, 4,
    62, 54, 46, 38, 30, 22, 14, 6,  64, 56, 48, 40, 32, 24, 16, 8,
    57, 49, 41, 33, 25, 17, 9,  1,  59, 51, 43, 35, 27, 19, 11, 3,
    61, 53, 45, 37, 29, 21, 13, 5,  63, 55, 47, 39, 31, 23, 15, 7,
};
const uint8_t des_fp[64] = {
    40, 8,  48, 16, 56, 24, 64, 32, 39, 7,  47, 15, 55, 23, 63, 31,
    38, 6,  46, 14, 54, 22, 62, 30, 37, 5,  45, 13, 53, 21, 61, 29,
    36, 4,  44, 12, 52, 20, 60, 28, 35, 3,  43, 11, 51, 19, 59, 27,
    34, 2,  42, 10, 50, 18, 58, 26, 33, 1,  41, 9,  49, 17, 57, 25,
};
const uint8_t des_e[48] = {
    32, 1,  2,  3,  4,  5,  4,  5,  6,  7,  8,  9,
    8,  9,  10, 11, 12, 13, 12, 13, 14, 15, 16, 17,
    16, 17, 18, 19, 20, 21, 20, 21, 22, 23, 24, 25,
    24, 25, 26, 27, 28, 29, 28, 29, 30, 31, 32, 1,
};
const uint8_t des_p[32] = {
    16, 7, 20, 21, 29, 12, 28, 17, 1,  15, 23, 26, 5,  18, 31, 10,
    2,  8, 24, 14, 32, 27, 3,  9,  19, 13, 30, 6,  22, 11, 4,  25,
};
const uint8_t des_pc1[56] = {
    57, 49, 41, 33, 25, 17, 9,  1,  58, 50, 42, 34, 26, 18,
    10, 2,  59, 51, 43, 35, 27, 19, 11, 3,  60, 52, 44, 36,
    63, 55, 47, 39, 31, 23, 15, 7,  62, 54, 46, 38, 30, 22,
    14, 6,  61, 53, 45, 37, 29, 21, 13, 5,  28, 20, 12, 4,
};
const uint8_t des_pc2[48] = {
    14, 17, 11, 24, 1,  5,  3,  28, 15, 6,  21, 10,
    23, 19, 12, 4,  26, 8,  16, 7,  27, 20, 13, 2,
    41, 52, 31, 37, 47, 55, 30, 40, 51, 45, 33, 48,
    44, 49, 39, 56, 34, 53, 46, 42, 50, 36, 29, 32,
};
const int des_shifts[16] = {1, 1, 2, 2, 2, 2, 2, 2, 1, 2, 2, 2, 2, 2, 2, 1};
const uint8_t des_s[8][64] = {
    {14, 4, 13, 1, 2, 15, 11, 8, 3, 10, 6, 12, 5, 9, 0, 7,
     0, 15, 7, 4, 14, 2, 13, 1, 10, 6, 12, 11, 9, 5, 3, 8,
     4, 1, 14, 8, 13, 6, 2, 11, 15, 12, 9, 7, 3, 10, 5, 0,
     15, 12, 8, 2, 4, 9, 1, 7, 5, 11, 3, 14, 10, 0, 6, 13},
    {15, 1, 8, 14, 6, 11, 3, 4, 9, 7, 2, 13, 12, 0, 5, 10,
     3, 13, 4, 7, 15, 2, 8, 14, 12, 0, 1, 10, 6, 9, 11, 5,
     0, 14, 7, 11, 10, 4, 13, 1, 5, 8, 12, 6, 9, 3, 2, 15,
     13, 8, 10, 1, 3, 15, 4, 2, 11, 6, 7, 12, 0, 5, 14, 9},
    {10, 0, 9, 14, 6, 3, 15, 5, 1, 13, 12, 7, 11, 4, 2, 8,
     13, 7, 0, 9, 3, 4, 6, 10, 2, 8, 5, 14, 12, 11, 15, 1,
     13, 6, 4, 9, 8, 15, 3, 0, 11, 1, 2, 12, 5, 10, 14, 7,
     1, 10, 13, 0, 6, 9, 8, 7, 4, 15, 14, 3, 11, 5, 2, 12},
    {7, 13, 14, 3, 0, 6, 9, 10, 1, 2, 8, 5, 11, 12, 4, 15,
     13, 8, 11, 5, 6, 15, 0, 3, 4, 7, 2, 12, 1, 10, 14, 9,
     10, 6, 9, 0, 12, 11, 7, 13, 15, 1, 3, 14, 5, 2, 8, 4,
     3, 15, 0, 6, 10, 1, 13, 8, 9, 4, 5, 11, 12, 7, 2, 14},
    {2, 12, 4, 1, 7, 10, 11, 6, 8, 5, 3, 15, 13, 0, 14, 9,
     14, 11, 2, 12, 4, 7, 13, 1, 5, 0, 15, 10, 3, 9, 8, 6,
     4, 2, 1, 11, 10, 13, 7, 8, 15, 9, 12, 5, 6, 3, 0, 14,
     11, 8, 12, 7, 1, 14, 2, 13, 6, 15, 0, 9, 10, 4, 5, 3},
    {12, 1, 10, 15, 9, 2, 6, 8, 0, 13, 3, 4, 14, 7, 5, 11,
     10, 15, 4, 2, 7, 12, 9, 5, 6, 1, 13, 14, 0, 11, 3, 8,
     9, 14, 15, 5, 2, 8, 12, 3, 7, 0, 4, 10, 1, 13, 11, 6,
     4, 3, 2, 12, 9, 5, 15, 10, 11, 14, 1, 7, 6, 0, 8, 13},
    {4, 11, 2, 14, 15, 0, 8, 13, 3, 12, 9, 7, 5, 10, 6, 1,
     13, 0, 11, 7, 4, 9, 1, 10, 14, 3, 5, 12, 2, 15, 8, 6,
     1, 4, 11, 13, 12, 3, 7, 14, 10, 15, 6, 8, 0, 5, 9, 2,
     6, 11, 13, 8, 1, 4, 10, 7, 9, 5, 0, 15, 14, 2, 3, 12},
    {13, 2, 8, 4, 6, 15, 11, 1, 10, 9, 3, 14, 5, 0, 12, 7,
     1, 15, 13, 8, 10, 3, 7, 4, 12, 5, 6, 11, 0, 14, 9, 2,
     7, 11, 4, 1, 9, 12, 14, 2, 0, 6, 10, 13, 15, 3, 5, 8,
     2, 1, 14, 7, 4, 10, 8, 13, 15, 12, 9, 0, 3, 5, 6, 11},
};

/* 按位置表做位置换：tbl[i] 取 in 的第 tbl[i] 位（1 起、最高位为 1） */
uint64_t des_permute(uint64_t in, int in_bits, const uint8_t* tbl, int n) {
    uint64_t out = 0;
    for (int i = 0; i < n; i++) out = (out << 1) | ((in >> (in_bits - tbl[i])) & 1ULL);
    return out;
}

struct DesKeys {
    uint64_t sub[16];
};

void des_key_schedule(const uint8_t key[8], DesKeys* k) {
    const uint64_t cd = des_permute(load_be64(key), 64, des_pc1, 56);
    uint32_t c = uint32_t(cd >> 28);
    uint32_t d = uint32_t(cd & 0x0FFFFFFFu);
    for (int r = 0; r < 16; r++) {
        c = ((c << des_shifts[r]) | (c >> (28 - des_shifts[r]))) & 0x0FFFFFFFu;
        d = ((d << des_shifts[r]) | (d >> (28 - des_shifts[r]))) & 0x0FFFFFFFu;
        k->sub[r] = des_permute((uint64_t(c) << 28) | d, 56, des_pc2, 48);
    }
}

/* 单块 DES；decrypt 时子密钥倒序使用（in 与 out 可为同一缓冲） */
void des_block(const DesKeys& k, bool decrypt, const uint8_t in[8], uint8_t out[8]) {
    const uint64_t x = des_permute(load_be64(in), 64, des_ip, 64);
    uint32_t l = uint32_t(x >> 32);
    uint32_t r = uint32_t(x & 0xFFFFFFFFu);
    for (int i = 0; i < 16; i++) {
        const uint64_t e = des_permute(r, 32, des_e, 48) ^ k.sub[decrypt ? 15 - i : i];
        uint32_t s = 0;
        for (int j = 0; j < 8; j++) {
            const int row = int((((e >> (47 - 6 * j)) & 1) << 1) | ((e >> (42 - 6 * j)) & 1));
            const int col = int((e >> (43 - 6 * j)) & 0xF);
            s = (s << 4) | des_s[j][row * 16 + col];
        }
        const uint32_t t = l ^ uint32_t(des_permute(s, 32, des_p, 32));
        l = r;
        r = t;
    }
    store_be64(des_permute((uint64_t(r) << 32) | l, 64, des_fp, 64), out);
}

/* 3DES-EDE：加密 E_K1 ∘ D_K2 ∘ E_K3，解密逆序 */
void tdes_block(const DesKeys k[3], bool decrypt, const uint8_t in[8], uint8_t out[8]) {
    uint8_t t[8];
    if (!decrypt) {
        des_block(k[0], false, in, t);
        des_block(k[1], true, t, out);
        des_block(k[2], false, out, out);
    } else {
        des_block(k[2], true, in, t);
        des_block(k[1], false, t, out);
        des_block(k[0], true, out, out);
    }
}

/* ---- SM4（GB/T 32907-2016）---- */

const uint8_t sm4_sbox[256] = {
    0xd6, 0x90, 0xe9, 0xfe, 0xcc, 0xe1, 0x3d, 0xb7, 0x16, 0xb6, 0x14, 0xc2, 0x28, 0xfb, 0x2c, 0x05,
    0x2b, 0x67, 0x9a, 0x76, 0x2a, 0xbe, 0x04, 0xc3, 0xaa, 0x44, 0x13, 0x26, 0x49, 0x86, 0x06, 0x99,
    0x9c, 0x42, 0x50, 0xf4, 0x91, 0xef, 0x98, 0x7a, 0x33, 0x54, 0x0b, 0x43, 0xed, 0xcf, 0xac, 0x62,
    0xe4, 0xb3, 0x1c, 0xa9, 0xc9, 0x08, 0xe8, 0x95, 0x80, 0xdf, 0x94, 0xfa, 0x75, 0x8f, 0x3f, 0xa6,
    0x47, 0x07, 0xa7, 0xfc, 0xf3, 0x73, 0x17, 0xba, 0x83, 0x59, 0x3c, 0x19, 0xe6, 0x85, 0x4f, 0xa8,
    0x68, 0x6b, 0x81, 0xb2, 0x71, 0x64, 0xda, 0x8b, 0xf8, 0xeb, 0x0f, 0x4b, 0x70, 0x56, 0x9d, 0x35,
    0x1e, 0x24, 0x0e, 0x5e, 0x63, 0x58, 0xd1, 0xa2, 0x25, 0x22, 0x7c, 0x3b, 0x01, 0x21, 0x78, 0x87,
    0xd4, 0x00, 0x46, 0x57, 0x9f, 0xd3, 0x27, 0x52, 0x4c, 0x36, 0x02, 0xe7, 0xa0, 0xc4, 0xc8, 0x9e,
    0xea, 0xbf, 0x8a, 0xd2, 0x40, 0xc7, 0x38, 0xb5, 0xa3, 0xf7, 0xf2, 0xce, 0xf9, 0x61, 0x15, 0xa1,
    0xe0, 0xae, 0x5d, 0xa4, 0x9b, 0x34, 0x1a, 0x55, 0xad, 0x93, 0x32, 0x30, 0xf5, 0x8c, 0xb1, 0xe3,
    0x1d, 0xf6, 0xe2, 0x2e, 0x82, 0x66, 0xca, 0x60, 0xc0, 0x29, 0x23, 0xab, 0x0d, 0x53, 0x4e, 0x6f,
    0xd5, 0xdb, 0x37, 0x45, 0xde, 0xfd, 0x8e, 0x2f, 0x03, 0xff, 0x6a, 0x72, 0x6d, 0x6c, 0x5b, 0x51,
    0x8d, 0x1b, 0xaf, 0x92, 0xbb, 0xdd, 0xbc, 0x7f, 0x11, 0xd9, 0x5c, 0x41, 0x1f, 0x10, 0x5a, 0xd8,
    0x0a, 0xc1, 0x31, 0x88, 0xa5, 0xcd, 0x7b, 0xbd, 0x2d, 0x74, 0xd0, 0x12, 0xb8, 0xe5, 0xb4, 0xb0,
    0x89, 0x69, 0x97, 0x4a, 0x0c, 0x96, 0x77, 0x7e, 0x65, 0xb9, 0xf1, 0x09, 0xc5, 0x6e, 0xc6, 0x84,
    0x18, 0xf0, 0x7d, 0xec, 0x3a, 0xdc, 0x4d, 0x20, 0x79, 0xee, 0x5f, 0x3e, 0xd7, 0xcb, 0x39, 0x48,
};
const uint32_t sm4_fk[4] = {0xa3b1bac6, 0x56aa3350, 0x677d9197, 0xb27022dc};
const uint32_t sm4_ck[32] = {
    0x00070e15, 0x1c232a31, 0x383f464d, 0x545b6269, 0x70777e85, 0x8c939aa1, 0xa8afb6bd, 0xc4cbd2d9,
    0xe0e7eef5, 0xfc030a11, 0x181f262d, 0x343b4249, 0x50575e65, 0x6c737a81, 0x888f969d, 0xa4abb2b9,
    0xc0c7ced5, 0xdce3eaf1, 0xf8ff060d, 0x141b2229, 0x30373e45, 0x4c535a61, 0x686f767d, 0x848b9299,
    0xa0a7aeb5, 0xbcc3cad1, 0xd8dfe6ed, 0xf4fb0209, 0x10171e25, 0x2c333a41, 0x484f565d, 0x646b7279,
};

/* τ：逐字节查 S 盒；L / L'：线性变换 */
inline uint32_t sm4_tau(uint32_t a) {
    return (uint32_t(sm4_sbox[a >> 24]) << 24) | (uint32_t(sm4_sbox[(a >> 16) & 0xFF]) << 16) |
           (uint32_t(sm4_sbox[(a >> 8) & 0xFF]) << 8) | sm4_sbox[a & 0xFF];
}
inline uint32_t sm4_l(uint32_t b) {
    return b ^ rotl(b, 2) ^ rotl(b, 10) ^ rotl(b, 18) ^ rotl(b, 24);
}
inline uint32_t sm4_lp(uint32_t b) { return b ^ rotl(b, 13) ^ rotl(b, 23); }

void sm4_key_schedule(const uint8_t key[16], uint32_t rk[32]) {
    uint32_t k[4];
    for (int i = 0; i < 4; i++) k[i] = load_be32(key + 4 * i) ^ sm4_fk[i];
    for (int i = 0; i < 32; i++) {
        k[i % 4] ^= sm4_lp(sm4_tau(k[(i + 1) % 4] ^ k[(i + 2) % 4] ^ k[(i + 3) % 4] ^ sm4_ck[i]));
        rk[i] = k[i % 4];
    }
}

/* 单块 SM4；decrypt 时轮密钥倒序使用 */
void sm4_block(const uint32_t rk[32], bool decrypt, const uint8_t in[16], uint8_t out[16]) {
    uint32_t x[4];
    for (int i = 0; i < 4; i++) x[i] = load_be32(in + 4 * i);
    for (int i = 0; i < 32; i++) {
        const uint32_t tmp = x[0] ^ sm4_l(sm4_tau(x[1] ^ x[2] ^ x[3] ^ rk[decrypt ? 31 - i : i]));
        x[0] = x[1];
        x[1] = x[2];
        x[2] = x[3];
        x[3] = tmp;
    }
    for (int i = 0; i < 4; i++) {
        const uint32_t v = x[3 - i];
        out[4 * i] = uint8_t(v >> 24);
        out[4 * i + 1] = uint8_t(v >> 16);
        out[4 * i + 2] = uint8_t(v >> 8);
        out[4 * i + 3] = uint8_t(v);
    }
}

using block_crypt_fn = void (*)(const void*, bool, const uint8_t*, uint8_t*);

/* ECB / CBC 驱动：in 长度须为 bs 的倍数（调用方已校验）；ECB 不使用 iv */
void run_block_mode(const std::string& op, const std::string& mode, size_t bs,
                    const std::string& iv, const void* ctx, block_crypt_fn fn,
                    const std::string& in, std::string* out) {
    *out = in;
    uint8_t prev[16] = {0};
    if (mode == "cbc") std::memcpy(prev, iv.data(), bs);
    auto* base = reinterpret_cast<uint8_t*>(&(*out)[0]);
    for (size_t off = 0; off < in.size(); off += bs) {
        uint8_t* p = base + off;
        uint8_t cur[16];
        std::memcpy(cur, p, bs);
        const bool enc = op == "encrypt";
        if (mode == "cbc" && enc) {
            for (size_t i = 0; i < bs; i++) p[i] = uint8_t(p[i] ^ prev[i]);
        }
        fn(ctx, !enc, p, p);
        if (mode == "cbc") {
            if (enc) {
                std::memcpy(prev, p, bs);
            } else {
                for (size_t i = 0; i < bs; i++) p[i] = uint8_t(p[i] ^ prev[i]);
                std::memcpy(prev, cur, bs);
            }
        }
    }
}

/* 分组算法的公共参数校验：op / mode / 密钥与 IV 长度 / 输入块对齐 */
bool check_block_args(const std::string& op, const std::string& mode, size_t bs,
                      const std::string& iv, const std::string& in, std::string* err) {
    if (op != "encrypt" && op != "decrypt") {
        *err = "op 必须是 encrypt 或 decrypt";
        return false;
    }
    if (mode != "cbc" && mode != "ecb") {
        *err = "mode 必须是 cbc 或 ecb";
        return false;
    }
    if (mode == "ecb") {
        if (!iv.empty()) {
            *err = "ECB 模式不使用 IV";
            return false;
        }
    } else if (iv.size() != bs) {
        *err = "IV 长度必须是 " + std::to_string(bs) + " 字节";
        return false;
    }
    if (in.empty() || in.size() % bs != 0) {
        *err = mode == "cbc" ? "CBC 模式输入长度必须是 " + std::to_string(bs) + " 的倍数（先做 PKCS7 填充）"
                            : "ECB 模式输入长度必须是 " + std::to_string(bs) + " 的倍数（先做 PKCS7 填充）";
        return false;
    }
    return true;
}

} // namespace

std::string pad_pkcs7_n(const std::string& in, size_t block) {
    const uint8_t n = uint8_t(block - in.size() % block);
    return in + std::string(size_t(n), char(n));
}

bool unpad_pkcs7_n(std::string* in_out, size_t block, std::string* err) {
    if (in_out->empty() || in_out->size() % block != 0) {
        *err = "填充校验失败：长度不是 " + std::to_string(block) + " 的倍数";
        return false;
    }
    const uint8_t n = uint8_t((*in_out)[in_out->size() - 1]);
    if (n < 1 || size_t(n) > block) {
        *err = "填充校验失败：填充字节数非法";
        return false;
    }
    for (size_t i = in_out->size() - n; i < in_out->size(); i++) {
        if (uint8_t((*in_out)[i]) != n) {
            *err = "填充校验失败：填充内容不合法（密钥错误或密文损坏）";
            return false;
        }
    }
    in_out->resize(in_out->size() - n);
    return true;
}

bool des_raw(const std::string& op, const std::string& mode, const std::string& key,
             const std::string& iv, const std::string& in, std::string* out,
             std::string* err) {
    if (key.size() != 8 && key.size() != 16 && key.size() != 24) {
        *err = "密钥长度必须是 8、16 或 24 字节（DES / 3DES）";
        return false;
    }
    if (!check_block_args(op, mode, 8, iv, in, err)) return false;

    const auto* k = reinterpret_cast<const uint8_t*>(key.data());
    DesKeys keys[3];
    des_key_schedule(k, &keys[0]);
    if (key.size() == 8) {
        keys[1] = keys[0];
        keys[2] = keys[0];
    } else if (key.size() == 16) {
        des_key_schedule(k + 8, &keys[1]);
        keys[2] = keys[0];
    } else {
        des_key_schedule(k + 8, &keys[1]);
        des_key_schedule(k + 16, &keys[2]);
    }
    run_block_mode(op, mode, 8, iv, keys,
                   [](const void* c, bool dec, const uint8_t* i, uint8_t* o) {
                       tdes_block(static_cast<const DesKeys*>(c), dec, i, o);
                   },
                   in, out);
    return true;
}

bool rc4_raw(const std::string& key, const std::string& in, std::string* out,
             std::string* err) {
    if (key.empty() || key.size() > 256) {
        *err = "RC4 密钥长度必须在 1 到 256 字节之间";
        return false;
    }
    uint8_t s[256];
    for (int i = 0; i < 256; i++) s[i] = uint8_t(i);
    const auto* k = reinterpret_cast<const uint8_t*>(key.data());
    for (size_t i = 0, j = 0; i < 256; i++) {
        j = (j + s[i] + k[i % key.size()]) & 0xFF;
        std::swap(s[i], s[j]);
    }
    *out = in;
    if (in.empty()) return true;
    auto* p = reinterpret_cast<uint8_t*>(&(*out)[0]);
    for (size_t i = 0, j = 0, n = 0; n < in.size(); n++) {
        i = (i + 1) & 0xFF;
        j = (j + s[i]) & 0xFF;
        std::swap(s[i], s[j]);
        p[n] ^= s[(s[i] + s[j]) & 0xFF];
    }
    return true;
}

bool sm4_raw(const std::string& op, const std::string& mode, const std::string& key,
             const std::string& iv, const std::string& in, std::string* out,
             std::string* err) {
    if (key.size() != 16) {
        *err = "SM4 密钥长度必须是 16 字节";
        return false;
    }
    if (!check_block_args(op, mode, 16, iv, in, err)) return false;

    uint32_t rk[32];
    sm4_key_schedule(reinterpret_cast<const uint8_t*>(key.data()), rk);
    run_block_mode(op, mode, 16, iv, rk,
                   [](const void* c, bool dec, const uint8_t* i, uint8_t* o) {
                       sm4_block(static_cast<const uint32_t*>(c), dec, i, o);
                   },
                   in, out);
    return true;
}

bool legacy_envelope(const std::string& kind, const std::string& op,
                     const std::string& passphrase, const std::string& salt,
                     const std::string& in, std::string* out, std::string* err) {
    struct Spec {
        const char* kind;
        size_t key_len;
        size_t iv_len;
        size_t block; // 0 = 流密码，无填充
    };
    static const Spec k_specs[] = {
        {"des", 8, 8, 8}, {"3des", 24, 8, 8}, {"rc4", 32, 0, 0}, {"sm4", 16, 16, 16},
    };
    const Spec* spec = nullptr;
    for (const Spec& s : k_specs) {
        if (kind == s.kind) spec = &s;
    }
    if (!spec) {
        *err = "未知的信封类型 '" + kind + "'";
        return false;
    }
    if (passphrase.empty()) {
        *err = "口令不能为空";
        return false;
    }
    const std::string magic = "Salted__";
    const auto derive = [&](const std::string& use_salt, std::string* key, std::string* iv) {
        const std::string dk =
            evp_bytes_to_key_md5(passphrase, use_salt, spec->key_len + spec->iv_len);
        *key = dk.substr(0, spec->key_len);
        *iv = spec->iv_len ? dk.substr(spec->key_len, spec->iv_len) : std::string();
    };

    if (op == "encrypt") {
        if (salt.size() != 8) {
            *err = "盐必须恰为 8 字节";
            return false;
        }
        std::string key, iv;
        derive(salt, &key, &iv);
        const std::string data = spec->block ? pad_pkcs7_n(in, spec->block) : in;
        std::string enc;
        const bool ok = spec->block
                            ? (spec->block == 8 ? des_raw("encrypt", "cbc", key, iv, data, &enc, err)
                                               : sm4_raw("encrypt", "cbc", key, iv, data, &enc, err))
                            : rc4_raw(key, data, &enc, err);
        if (!ok) return false;
        *out = magic + salt + enc;
        return true;
    }
    if (op != "decrypt") {
        *err = "op 必须是 encrypt 或 decrypt";
        return false;
    }
    if (in.size() < magic.size() + 8 || in.compare(0, magic.size(), magic) != 0) {
        *err = "不是合法的信封格式（缺少 Salted__ 头或长度不足）";
        return false;
    }
    const std::string env_salt = in.substr(magic.size(), 8);
    std::string key, iv;
    derive(env_salt, &key, &iv);
    std::string body = in.substr(magic.size() + 8);
    if (spec->block && (body.empty() || body.size() % spec->block != 0)) {
        *err = "密文长度必须是 " + std::to_string(spec->block) + " 的倍数";
        return false;
    }
    std::string plain;
    const bool ok = spec->block
                        ? (spec->block == 8 ? des_raw("decrypt", "cbc", key, iv, body, &plain, err)
                                           : sm4_raw("decrypt", "cbc", key, iv, body, &plain, err))
                        : rc4_raw(key, body, &plain, err);
    if (!ok) return false;
    if (spec->block && !unpad_pkcs7_n(&plain, spec->block, err)) return false;
    *out = std::move(plain);
    return true;
}

} // namespace box::crypto

#include "support/crypto.hpp"

#include "support/hash.hpp"

#include <cstdint>
#include <cstring>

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

} // namespace box::crypto

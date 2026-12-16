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
#define ECB 0
#define CTR 1
#define AES128 1
namespace tiny_aes128 {
#include "../../third_party/tiny-aes/aes.c"
}
#undef AES128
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

bool aes_raw(const std::string& op, const std::string& mode, const std::string& key,
             const std::string& iv, const std::string& in, std::string* out,
             std::string* err) {
    if (op != "encrypt" && op != "decrypt") {
        *err = "op 必须是 encrypt 或 decrypt";
        return false;
    }
    if (mode != "cbc" && mode != "ctr") {
        *err = "mode 必须是 cbc 或 ctr";
        return false;
    }
    if (key.size() != 16 && key.size() != 32) {
        *err = "密钥长度必须是 16 或 32 字节（AES-128/256），24 字节暂不支持";
        return false;
    }
    if (iv.size() != 16) {
        *err = "IV 长度必须是 16 字节";
        return false;
    }
    if (mode == "cbc" && (in.empty() || in.size() % 16 != 0)) {
        *err = "CBC 模式输入长度必须是 16 的倍数（先做 PKCS7 填充）";
        return false;
    }

    const bool is128 = key.size() == 16;
    std::string buf = in;
    auto* p = reinterpret_cast<uint8_t*>(&buf[0]);
    const size_t len = buf.size();
    if (is128) {
        tiny_aes128::AES_ctx ctx;
        tiny_aes128::AES_init_ctx_iv(&ctx, reinterpret_cast<const uint8_t*>(key.data()),
                                     reinterpret_cast<const uint8_t*>(iv.data()));
        if (mode == "cbc") {
            if (op == "encrypt") tiny_aes128::AES_CBC_encrypt_buffer(&ctx, p, len);
            else tiny_aes128::AES_CBC_decrypt_buffer(&ctx, p, len);
        } else {
            tiny_aes128::AES_CTR_xcrypt_buffer(&ctx, p, len);
        }
    } else {
        tiny_aes256::AES_ctx ctx;
        tiny_aes256::AES_init_ctx_iv(&ctx, reinterpret_cast<const uint8_t*>(key.data()),
                                     reinterpret_cast<const uint8_t*>(iv.data()));
        if (mode == "cbc") {
            if (op == "encrypt") tiny_aes256::AES_CBC_encrypt_buffer(&ctx, p, len);
            else tiny_aes256::AES_CBC_decrypt_buffer(&ctx, p, len);
        } else {
            tiny_aes256::AES_CTR_xcrypt_buffer(&ctx, p, len);
        }
    }
    *out = std::move(buf);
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

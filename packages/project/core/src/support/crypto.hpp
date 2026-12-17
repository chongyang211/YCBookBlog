#pragma once
// box::crypto —— security.aes 支撑层：AES-128/192/256（CBC/CTR/ECB）+ AES-GCM
// + CryptoJS/OpenSSL 信封。
// AES 分组运算来自 third_party/tiny-aes（同编译单元三命名空间各得一个密钥长度变体）。

#include <cstddef>
#include <string>

namespace box::crypto {

/* 原始 AES。key 16/24/32 字节（AES-128/192/256）。
 * op: "encrypt" | "decrypt"；mode: "cbc" | "ctr" | "ecb"。
 * CBC/ECB 的 in 长度必须是 16 的倍数（调用方用 pad_pkcs7/unpad_pkcs7 处理填充）；
 * CBC 要求 iv 16 字节；CTR 任意长度（流式异或，加解密同一函数）；ECB 不使用 IV。 */
bool aes_raw(const std::string& op, const std::string& mode, const std::string& key,
             const std::string& iv, const std::string& in, std::string* out,
             std::string* err);

/* AES-GCM（NIST SP 800-38D）。nonce 12 字节；tag 固定 16 字节。
 * encrypt：in=明文，out=密文，tag_out=16 字节 tag；
 * decrypt：in=密文，tag_in=期望 tag，认证失败置 err 并返回 false（out 不产出）。 */
bool aes_gcm(const std::string& op, const std::string& key, const std::string& nonce,
             const std::string& aad, const std::string& in, const std::string& tag_in,
             std::string* out, std::string* tag_out, std::string* err);

/* CryptoJS / OpenSSL 兼容信封："Salted__" + 8 字节盐 + 密文。
 * 口令经 EVP_BytesToKey(MD5, 1 轮) 派生 key+iv（与 openssl enc 默认、CryptoJS 默认互通）。
 * encrypt：salt 必须恰为 8 字节（调用方提供随机盐）；
 * decrypt：salt 参数被忽略，从 in 头部读取。 */
bool aes_envelope(const std::string& op, const std::string& mode,
                  const std::string& passphrase, const std::string& salt,
                  const std::string& in, std::string* out, std::string* err);

/* PKCS7 填充（块长 16）；unpad 校验填充合法性，非法时置 err 并返回 false */
std::string pad_pkcs7(const std::string& in);
bool unpad_pkcs7(std::string* in_out, std::string* err);

/* PBKDF2-HMAC-SHA256（RFC 8018）；dk_len 由调用方约束在合理范围 */
std::string pbkdf2_hmac_sha256(const std::string& pass, const std::string& salt,
                               int iterations, size_t dk_len);

} // namespace box::crypto

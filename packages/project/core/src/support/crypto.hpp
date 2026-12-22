#pragma once
// box::crypto —— security.aes 支撑层：AES-128/192/256（CBC/CTR/ECB）+ AES-GCM
// + CryptoJS/OpenSSL 信封。
// AES 分组运算来自 third_party/tiny-aes（同编译单元三命名空间各得一个密钥长度变体）。
// 另含常见算法补全（DEV-30）：DES / 3DES / RC4 / SM4 与同款口令信封，核心自研。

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

/* ---- 常见算法补全（DEV-30）。DES / 3DES / RC4 已被淘汰，仅供兼容历史数据 ---- */

/* 通用 PKCS7 填充（块长 block ∈ [1,255]）；unpad 校验失败置 err 并返回 false */
std::string pad_pkcs7_n(const std::string& in, size_t block);
bool unpad_pkcs7_n(std::string* in_out, size_t block, std::string* err);

/* DES / 3DES（FIPS 46-3）。key 8 字节 = 单 DES；16 字节按 K1,K2,K1 展开；
 * 24 字节 = K1,K2,K3（EDE）。op/mode 语义同 aes_raw；块长 8：
 * CBC/ECB 输入长度须为 8 的倍数，CBC 的 iv 为 8 字节，ECB 不使用 IV。 */
bool des_raw(const std::string& op, const std::string& mode, const std::string& key,
             const std::string& iv, const std::string& in, std::string* out,
             std::string* err);

/* RC4 流密码。key 1–256 字节（经典向量与 CryptoJS 均不设更高下限）；无 IV、无填充，加解密同一函数。 */
bool rc4_raw(const std::string& key, const std::string& in, std::string* out,
             std::string* err);

/* SM4（GB/T 32907-2016）。key 16 字节；块长 16；CBC 的 iv 为 16 字节。 */
bool sm4_raw(const std::string& op, const std::string& mode, const std::string& key,
             const std::string& iv, const std::string& in, std::string* out,
             std::string* err);

/* 口令信封（同 aes_envelope 的 EVP_BytesToKey(MD5) 口径）。
 * kind："des"（密钥 8 + IV 8，CBC+PKCS7）、"3des"（24 + 8，CBC+PKCS7）、
 *       "rc4"（密钥 32，无 IV 无填充）、"sm4"（16 + 16，CBC+PKCS7）。
 * 前三种与 CryptoJS 默认输出逐字节一致；sm4 与 `openssl enc -sm4-cbc -md md5` 一致。 */
bool legacy_envelope(const std::string& kind, const std::string& op,
                     const std::string& passphrase, const std::string& salt,
                     const std::string& in, std::string* out, std::string* err);

} // namespace box::crypto

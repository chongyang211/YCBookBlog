#pragma once
// box::asn1 —— DER/PEM 解析支撑层（security.key.info 使用）。
// 覆盖：DER TLV 读取、PEM 封装提取、OID 解码与短名、X.509 Name、DER 时间、
// RSA/EC 公钥参数提取。纯解析无密码学运算（指纹由调用方用 box::hash 计算）。

#include <cstddef>
#include <cstdint>
#include <string>

namespace box::asn1 {

/* DER TLV 读取结果。tag 保留低 6 位（0x1F 以上的多字节 tag 不支持，读出为 0xFF）；
 * cls 为高 2 位 tag class（0 = universal）；header 为头部长度，body 为值字节。 */
struct Tlv {
    uint8_t cls = 0;
    uint8_t tag = 0;
    size_t header = 0;
    std::string body;
};

/* 从 der 的 off 位置读取一个 TLV；越界或长度非法时置 *err 并返回 false */
bool read_tlv(const std::string& der, size_t off, Tlv* out, std::string* err);

/* PEM 提取：取第一段 -----BEGIN xxx----- / -----END xxx----- 的 base64 解码。
 * label 输出 BEGIN/ 后的标签（如 CERTIFICATE、PRIVATE KEY、RSA PRIVATE KEY）。 */
bool pem_to_der(const std::string& pem, std::string* label, std::string* der,
                std::string* err);

/* OID 值字节 → 点分十进制（如 1.2.840.113549.1.1.1） */
std::string oid_to_dotted(const std::string& body);

/* 点分 OID → 短名（rsaEncryption / prime256v1 / CN / …）；未知 OID 原样返回 */
std::string oid_name(const std::string& dotted);

/* DER INTEGER 值字节 → 无符号十进制字符串（证书序列号口径，按大端正数解读） */
std::string integer_to_dec(const std::string& body);

/* X.509 RDNSequence（Name）→ "CN=xxx, O=yyy"（OID 用短名，值保持原文） */
std::string decode_name(const std::string& body);

/* UTCTime / GeneralizedTime → "YYYY-MM-DD HH:MM:SSZ"；非法时间置 *err */
bool decode_time(const Tlv& t, std::string* out, std::string* err);

/* RSA 公钥参数：PKCS#1 RSAPublicKey SEQUENCE body → {n, e}（各为原始字节串） */
bool rsa_public_params(const std::string& pkcs1_body, std::string* n, std::string* e,
                       std::string* err);

} // namespace box::asn1

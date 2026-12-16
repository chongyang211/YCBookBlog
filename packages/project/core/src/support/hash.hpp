#pragma once
// box::hash —— MD5 / SHA-1 / SHA-256 单次摘要（M2：文本哈希；M4 文件哈希可复用）
// 输出小写十六进制串；实现按 RFC 1321 / RFC 3174 / FIPS 180-4。

#include <cstddef>
#include <cstdint>
#include <string>

namespace box::hash {

void md5(const uint8_t* data, size_t len, uint8_t out[16]);
void sha1(const uint8_t* data, size_t len, uint8_t out[20]);
void sha256(const uint8_t* data, size_t len, uint8_t out[32]);

/* 字节序列 → 小写十六进制（内部会补 NUL，返回 C 串风格 std::string） */
std::string to_hex(const uint8_t* p, size_t n);

/* 便捷封装：字符串（按 UTF-8 字节）直接出十六进制摘要 */
std::string md5_hex(const std::string& s);
std::string sha1_hex(const std::string& s);
std::string sha256_hex(const std::string& s);

} // namespace box::hash

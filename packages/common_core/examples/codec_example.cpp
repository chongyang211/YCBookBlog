// common::codec — 文本编解码使用示例（可直接运行）
//
// 演示：base64 / hex / percent 编解码与往返、非法输入返回 kFormat、严格 UTF-8 校验
// 编译运行（在 common_core 目录下）：
//   cmake --preset min && cmake --build --preset min
//   ./build/min/examples/common_example_codec

#include "codec/codec.h"

#include <cstdint>
#include <iostream>
#include <string>

// 极简断言：失败计数 + 打印，最后统一报 ALL PASS / FAILED
int failed = 0;
#define CHECK(cond)                                                                  \
    do {                                                                             \
        if (cond) {                                                                  \
            std::cout << "  [PASS] " << #cond << "\n";                               \
        } else {                                                                     \
            std::cout << "  [FAIL] " << #cond << "  (line " << __LINE__ << ")\n";    \
            failed++;                                                                \
        }                                                                            \
    } while (0)

int main() {
    using namespace common;
    using namespace common::codec;

    // -----------------------------------------------------------------------
    // 1. base64：编码 → 解码往返；url-safe 字母表（-_）与无填充输出
    // -----------------------------------------------------------------------
    std::cout << "=== 1. base64 ===\n";
    const std::string text = "hello";
    std::string encoded = Base64Encode(text.data(), text.size());
    CHECK(encoded == "aGVsbG8=");
    std::string decoded;
    CHECK(Base64Decode(encoded, &decoded).ok());
    CHECK(decoded == text);
    // 解码端同时接受标准与 url-safe 字母表，填充可省略，忽略空白
    std::string url_encoded = Base64Encode(text.data(), text.size(), /*url_safe=*/true, /*pad=*/false);
    std::string url_decoded;
    CHECK(Base64Decode(url_encoded, &url_decoded).ok());
    CHECK(url_decoded == text);
    CHECK(Base64Decode("aGVs bG8=", &decoded).ok());  // 空白被忽略（便于解析 PEM）
    CHECK(decoded == text);
    CHECK(Base64Decode("a!b", &decoded).code() == Errc::kFormat);  // 非法字符

    // -----------------------------------------------------------------------
    // 2. hex：大小写输出，解码奇数长度 / 非法字符返回 kFormat
    // -----------------------------------------------------------------------
    std::cout << "=== 2. hex ===\n";
    const uint8_t bytes[4] = {0xde, 0xad, 0xbe, 0xef};
    CHECK(HexEncode(bytes, sizeof(bytes)) == "deadbeef");
    CHECK(HexEncode(bytes, sizeof(bytes), /*upper=*/true) == "DEADBEEF");
    std::string hex_out;
    CHECK(HexDecode("AaBb", &hex_out).ok());  // 大小写均可
    CHECK(hex_out.size() == 2 && static_cast<uint8_t>(hex_out[0]) == 0xaa &&
          static_cast<uint8_t>(hex_out[1]) == 0xbb);
    CHECK(HexDecode("abc", &hex_out).code() == Errc::kFormat);  // 奇数长度
    CHECK(HexDecode("zz", &hex_out).code() == Errc::kFormat);   // 非 hex 字符

    // -----------------------------------------------------------------------
    // 3. percent：保留字符集之外按 %XX 编码；form 模式空格与 '+' 互转
    // -----------------------------------------------------------------------
    std::cout << "=== 3. percent ===\n";
    const std::string raw = "a b/c";
    CHECK(PercentEncode(raw) == "a%20b%2Fc");        // 默认 RFC3986：空格不是 '+'
    std::string pct_out;
    CHECK(PercentDecode(PercentEncode(raw), /*form=*/false, &pct_out).ok());
    CHECK(pct_out == raw);
    CHECK(PercentEncode("a b", /*form=*/true) == "a+b");  // form 模式：空格编码为 '+'
    CHECK(PercentDecode("a+b", /*form=*/true, &pct_out).ok());
    CHECK(pct_out == "a b");
    CHECK(PercentDecode("a+b", /*form=*/false, &pct_out).ok());
    CHECK(pct_out == "a+b");                                    // 非 form 下 '+' 原样保留
    CHECK(PercentDecode("%zz", false, &pct_out).code() == Errc::kFormat);  // 非法 %XX

    // -----------------------------------------------------------------------
    // 4. ValidateUtf8：严格校验，给出首个非法字节偏移
    // -----------------------------------------------------------------------
    std::cout << "=== 4. ValidateUtf8 ===\n";
    size_t offset = 12345;
    CHECK(ValidateUtf8(u8"你好 ok", &offset).ok());
    CHECK(offset == 0);  // 合法时置 0
    CHECK(ValidateUtf8("ok\xff", &offset).code() == Errc::kFormat);
    CHECK(offset == 2);  // 指向首个非法字节
    CHECK(ValidateUtf8(std::string(1, '\xff')).code() == Errc::kFormat);

    std::cout << "########## common::codec 示例 " << (failed == 0 ? "ALL PASS" : "FAILED")
              << " ##########\n";
    return failed == 0 ? 0 : 1;
}

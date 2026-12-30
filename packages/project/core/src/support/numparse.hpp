#pragma once
// box::numparse —— 不抛异常的严格数字解析。
//
// C ABI 边界内禁止使用 std::stoi / std::stol / std::stod：非法输入抛 invalid_argument、
// 越界抛 out_of_range，一旦漏接就会穿出 extern "C" 终止宿主进程。这里统一提供：
//   parse_int    整串必须是非空十进制整数（允许 +/-），超出 long long 返回 false
//   parse_double 整串必须是有限浮点数（std::from_chars，不受 locale 影响），inf / nan 返回 false

#include <cmath>
#include <charconv>
#include <cstdint>
#include <limits>
#include <string_view>

namespace box::numparse {

inline bool parse_int(std::string_view s, long long* out) {
    if (s.empty()) return false;
    size_t i = 0;
    bool neg = false;
    if (s[0] == '+' || s[0] == '-') {
        neg = s[0] == '-';
        i = 1;
        if (s.size() == 1) return false;
    }
    uint64_t v = 0;
    for (; i < s.size(); ++i) {
        const char c = s[i];
        if (c < '0' || c > '9') return false;
        const uint64_t d = uint64_t(c - '0');
        if (v > (std::numeric_limits<uint64_t>::max() - d) / 10) return false;
        v = v * 10 + d;
    }
    constexpr uint64_t k_max = uint64_t(std::numeric_limits<int64_t>::max());
    if (neg) {
        if (v > k_max + 1) return false;
        *out = v == k_max + 1 ? std::numeric_limits<int64_t>::min() : -int64_t(v);
    } else {
        if (v > k_max) return false;
        *out = int64_t(v);
    }
    return true;
}

inline bool parse_double(std::string_view s, double* out) {
    if (s.empty()) return false;
    double v = 0.0;
    const char* first = s.data();
    const char* last = s.data() + s.size();
    // 去掉前导空白之外的差异：from_chars 不接受前导空白与 "+"，这里先做最小归一
    while (first < last && (*first == ' ' || *first == '\t')) ++first;
    const bool plus = first < last && *first == '+';
    if (plus) ++first;
    const auto r = std::from_chars(first, last, v);
    if (r.ec != std::errc() || r.ptr != last) return false;
    if (!std::isfinite(v)) return false;
    *out = v;
    return true;
}

} // namespace box::numparse

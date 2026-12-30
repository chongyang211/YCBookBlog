#pragma once
// box::codec —— base64 / hex 的薄封装，实现统一来自 yc_common（yc_codec）。
//
// core 里曾有 10 处各自手写的 base64 / hex 编解码；这里收敛成一个入口：
//   - 编码：yc_base64_encode / yc_hex_encode
//   - 解码：yc_base64_decode / yc_hex_decode
// 解码保持原有的"宽松"语义（与被替换的旧实现一致，由 codec_compat_test 锁定）：
//   - 先剥去 '=' 与空白再交给库：省略填充、多余填充、PEM 换行都接受
//   - strict_length=true（默认）：剥后长度 %4==1 报"长度非法"（aes / legacy / codec / asn1 的旧口径）
//   - strict_length=false：%4==1 时丢掉末尾悬空字符（它凑不满一个字节），与 image_inspect / jwt
//     旧实现的逐位累加结果一致——这是设计文档要求保留的兼容开关，不得静默收紧
//   - standard_only=true 时拒绝 '-' '_'（旧实现里只用标准字母表的入口）
// 注意：空输入 / 失败时 out 被清空；错误文案写入 *err（可为 nullptr）。

#include <yc/yc_codec.h>
#include <yc/yc_base.h>

#include <string>
#include <string_view>

namespace box::codec {

namespace detail {

inline std::string take(void* p, size_t n) {
    std::string s(static_cast<const char*>(p), n);
    yc_free(p);
    return s;
}

inline bool is_space(char c) {
    return c == ' ' || c == '\t' || c == '\r' || c == '\n';
}

} // namespace detail

inline std::string b64_encode(const std::string& in, bool url_safe = false, bool pad = true) {
    if (in.empty()) return std::string();
    char* out = nullptr;
    size_t n = 0;
    if (yc_base64_encode(in.data(), in.size(), url_safe ? 1 : 0, pad ? 1 : 0, &out, &n) != YC_OK)
        return std::string();
    return detail::take(out, n);
}

inline bool b64_decode(const std::string& in, std::string* out, std::string* err = nullptr,
                       bool standard_only = false, bool strict_length = true) {
    out->clear();
    // 宽松口径（strict_length=false）：第一个 '=' 之后不再看，与旧实现遇 '=' 即 break 一致
    const std::string_view src(strict_length ? std::string_view(in) : std::string_view(in).substr(0, in.find('=')));
    std::string compact;
    compact.reserve(src.size());
    for (char c : src) {
        if (c == '=' || detail::is_space(c)) continue;
        compact.push_back(c);
    }
    if (compact.size() % 4 == 1) {
        if (strict_length) {
            if (err) *err = "Base64 长度非法";
            return false;
        }
        compact.pop_back(); // 悬空的 6 位凑不满一个字节：与旧的逐位累加实现结果一致
    }
    if (standard_only) {
        for (char c : compact) {
            if (c == '-' || c == '_') {
                if (err) *err = std::string("非法 Base64 字符 '") + c + "'";
                return false;
            }
        }
    }
    if (compact.empty()) return true;
    void* p = nullptr;
    size_t n = 0;
    if (yc_base64_decode(compact.data(), compact.size(), &p, &n) != YC_OK) {
        if (err) *err = "非法 Base64 字符";
        return false;
    }
    out->assign(static_cast<const char*>(p), n);
    yc_free(p);
    return true;
}

inline std::string hex_encode(const std::string& in, bool upper = false) {
    if (in.empty()) return std::string();
    char* out = nullptr;
    size_t n = 0;
    if (yc_hex_encode(in.data(), in.size(), upper ? 1 : 0, &out, &n) != YC_OK) return std::string();
    return detail::take(out, n);
}

inline bool hex_decode(const std::string& in, std::string* out, std::string* err = nullptr) {
    out->clear();
    if (in.size() % 2 != 0) {
        if (err) *err = "Hex 长度必须为偶数";
        return false;
    }
    if (in.empty()) return true;
    void* p = nullptr;
    size_t n = 0;
    if (yc_hex_decode(in.data(), in.size(), &p, &n) != YC_OK) {
        if (err) *err = "非法的十六进制字符";
        return false;
    }
    out->assign(static_cast<const char*>(p), n);
    yc_free(p);
    return true;
}

} // namespace box::codec

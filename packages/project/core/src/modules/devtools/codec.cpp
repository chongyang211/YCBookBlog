// devtools.codec —— Base64 / URL / Hex 编解码
#include "abi/registry.hpp"
#include "box/box.h"
#include "support/json.hpp"

#include <algorithm>
#include <cctype>
#include <cstdint>
#include <cstdio>
#include <string>
#include <vector>

namespace {

using box::json::Value;

/* ---- Base64：标准字母表 + '=' 填充 ---- */

std::string b64_encode(const std::string& in) {
    static const char* k_tab =
        "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    std::string out;
    out.reserve((in.size() + 2) / 3 * 4);
    size_t i = 0;
    while (i + 3 <= in.size()) {
        const uint32_t v =
            (uint8_t(in[i]) << 16) | (uint8_t(in[i + 1]) << 8) | uint8_t(in[i + 2]);
        out.push_back(k_tab[(v >> 18) & 63]);
        out.push_back(k_tab[(v >> 12) & 63]);
        out.push_back(k_tab[(v >> 6) & 63]);
        out.push_back(k_tab[v & 63]);
        i += 3;
    }
    const size_t rem = in.size() - i;
    if (rem == 1) {
        const uint32_t v = uint8_t(in[i]) << 16;
        out.push_back(k_tab[(v >> 18) & 63]);
        out.push_back(k_tab[(v >> 12) & 63]);
        out += "==";
    } else if (rem == 2) {
        const uint32_t v = (uint8_t(in[i]) << 16) | (uint8_t(in[i + 1]) << 8);
        out.push_back(k_tab[(v >> 18) & 63]);
        out.push_back(k_tab[(v >> 12) & 63]);
        out.push_back(k_tab[(v >> 6) & 63]);
        out.push_back('=');
    }
    return out;
}

bool b64_decode(const std::string& in, std::string* out, std::string* err) {
    static int8_t rev[256];
    static bool init = false;
    if (!init) {
        for (int i = 0; i < 256; i++) rev[i] = -1;
        const char* k_tab =
            "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
        for (int i = 0; i < 64; i++) rev[uint8_t(k_tab[i])] = int8_t(i);
        init = true;
    }

    std::string compact;
    compact.reserve(in.size());
    for (char c : in) {
        if (c == '=' || c == '\n' || c == '\r' || c == ' ' || c == '\t') continue;
        compact.push_back(c);
    }
    if (compact.size() % 4 == 1) {
        *err = "Base64 长度非法（去除填充后与 4 模 1）";
        return false;
    }
    out->clear();
    out->reserve(compact.size() / 4 * 3);
    uint32_t buf = 0;
    int bits = 0;
    for (char c : compact) {
        const int8_t v = rev[uint8_t(c)];
        if (v < 0) {
            *err = std::string("非法 Base64 字符 '") + c + "'";
            return false;
        }
        buf = (buf << 6) | uint32_t(v);
        bits += 6;
        if (bits >= 8) {
            bits -= 8;
            out->push_back(char((buf >> bits) & 0xFF));
        }
    }
    return true;
}

/* ---- Base32：RFC 4648 标准字母表（A–Z2–7）+ '=' 填充 ---- */

std::string b32_encode(const std::string& in) {
    static const char* k_tab = "ABCDEFGHIJKLMNOPQRSTUVWXYZ234567";
    std::string out;
    out.reserve((in.size() + 4) / 5 * 8);
    uint32_t buf = 0;
    int bits = 0;
    for (unsigned char c : in) {
        buf = (buf << 8) | c;
        bits += 8;
        while (bits >= 5) {
            bits -= 5;
            out.push_back(k_tab[(buf >> bits) & 31]);
        }
    }
    if (bits > 0) {
        out.push_back(k_tab[(buf << (5 - bits)) & 31]);
    }
    while (out.size() % 8 != 0) out.push_back('=');
    return out;
}

bool b32_decode(const std::string& in, std::string* out, std::string* err) {
    static int8_t rev[256];
    static bool init = false;
    if (!init) {
        for (int i = 0; i < 256; i++) rev[i] = -1;
        const char* k_tab = "ABCDEFGHIJKLMNOPQRSTUVWXYZ234567";
        for (int i = 0; i < 32; i++) rev[uint8_t(k_tab[i])] = int8_t(i);
        for (char c = 'a'; c <= 'z'; c++) rev[uint8_t(c)] = int8_t(c - 'a'); // 宽容小写
        for (char c = '2'; c <= '7'; c++) rev[uint8_t(c)] = int8_t(c - '2' + 26); // RFC 4648
        init = true;
    }
    std::string compact;
    for (char c : in) {
        if (c == '=' || c == '\n' || c == '\r' || c == ' ' || c == '\t') continue;
        compact.push_back(c);
    }
    if (compact.size() % 8 == 1 || compact.size() % 8 == 3 || compact.size() % 8 == 6) {
        *err = "Base32 长度非法";
        return false;
    }
    out->clear();
    uint32_t buf = 0;
    int bits = 0;
    for (char c : compact) {
        const int8_t v = rev[uint8_t(c)];
        if (v < 0) {
            *err = std::string("非法 Base32 字符 '") + c + "'";
            return false;
        }
        buf = (buf << 5) | uint32_t(v);
        bits += 5;
        if (bits >= 8) {
            bits -= 8;
            out->push_back(char((buf >> bits) & 0xFF));
        }
    }
    return true;
}

/* ---- Base58：Bitcoin 字母表（无 0/O/I/l），前导 0x00 → '1' ---- */

bool b58_decode(const std::string& in, std::string* out, std::string* err);

std::string b58_encode(const std::string& in) {
    static const char* k_tab =
        "123456789ABCDEFGHJKLMNPQRSTUVWXYZabcdefghijkmnopqrstuvwxyz";
    size_t zeros = 0;
    while (zeros < in.size() && uint8_t(in[zeros]) == 0) zeros++;
    // 大数除 58：字节序高位在前的手工实现
    std::vector<uint8_t> digits(in.begin() + ptrdiff_t(zeros), in.end());
    std::string out;
    if (!digits.empty()) {
        while (!digits.empty()) {
            uint32_t rem = 0;
            std::vector<uint8_t> quot;
            quot.reserve(digits.size());
            for (uint8_t byte : digits) {
                const uint32_t cur = rem * 256 + byte;
                const uint8_t q = uint8_t(cur / 58);
                rem = cur % 58;
                if (!quot.empty() || q != 0) quot.push_back(q);
            }
            out.push_back(k_tab[rem]);
            digits = std::move(quot);
        }
        std::reverse(out.begin(), out.end());
    }
    out.insert(0, zeros, '1');
    return out;
}

bool b58_decode(const std::string& in, std::string* out, std::string* err) {
    static int8_t rev[256];
    static bool init = false;
    if (!init) {
        for (int i = 0; i < 256; i++) rev[i] = -1;
        const char* k_tab =
            "123456789ABCDEFGHJKLMNPQRSTUVWXYZabcdefghijkmnopqrstuvwxyz";
        for (int i = 0; i < 58; i++) rev[uint8_t(k_tab[i])] = int8_t(i);
        init = true;
    }
    size_t ones = 0;
    while (ones < in.size() && in[ones] == '1') ones++;
    std::vector<uint8_t> digits; // 大数，高位在前（基 256 表示）
    for (size_t i = ones; i < in.size(); i++) {
        const int8_t v = rev[uint8_t(in[i])];
        if (v < 0) {
            *err = std::string("非法 Base58 字符 '") + in[i] + "'";
            return false;
        }
        // digits = digits * 58 + v
        uint32_t carry = uint32_t(v);
        for (size_t k = digits.size(); k-- > 0;) {
            const uint32_t cur = digits[k] * 58 + carry;
            digits[k] = uint8_t(cur & 0xFF);
            carry = cur >> 8;
        }
        while (carry > 0) {
            digits.insert(digits.begin(), uint8_t(carry & 0xFF));
            carry >>= 8;
        }
    }
    out->assign(size_t(ones), '\0');
    out->append(digits.begin(), digits.end());
    return true;
}

/* ---- URL：RFC 3986 非保留字符直通，其余百分号编码 ---- */

std::string url_encode(const std::string& in) {
    std::string out;
    out.reserve(in.size() * 3);
    static const char* k_hex = "0123456789ABCDEF";
    for (unsigned char c : in) {
        if ((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') ||
            (c >= '0' && c <= '9') || c == '-' || c == '_' || c == '.' || c == '~') {
            out.push_back(char(c));
        } else {
            out.push_back('%');
            out.push_back(k_hex[c >> 4]);
            out.push_back(k_hex[c & 0xF]);
        }
    }
    return out;
}

bool url_decode(const std::string& in, std::string* out, std::string* err) {
    out->clear();
    out->reserve(in.size());
    for (size_t i = 0; i < in.size(); i++) {
        if (in[i] != '%') {
            out->push_back(in[i]);
            continue;
        }
        if (i + 2 >= in.size() || !isxdigit(uint8_t(in[i + 1])) ||
            !isxdigit(uint8_t(in[i + 2]))) {
            *err = "非法的百分号转义（应为 %XX，两位十六进制）";
            return false;
        }
        const auto hexval = [](char c) {
            if (c >= '0' && c <= '9') return int(c - '0');
            if (c >= 'a' && c <= 'f') return int(c - 'a' + 10);
            return int(c - 'A' + 10);
        };
        out->push_back(char(hexval(in[i + 1]) * 16 + hexval(in[i + 2])));
        i += 2;
    }
    return true;
}

/* ---- Hex：字节 ↔ 小写十六进制 ---- */

std::string hex_encode(const std::string& in) {
    static const char* k_hex = "0123456789abcdef";
    std::string out;
    out.reserve(in.size() * 2);
    for (unsigned char c : in) {
        out.push_back(k_hex[c >> 4]);
        out.push_back(k_hex[c & 0xF]);
    }
    return out;
}

bool hex_decode(const std::string& in, std::string* out, std::string* err) {
    if (in.size() % 2 != 0) {
        *err = "Hex 长度必须为偶数";
        return false;
    }
    out->clear();
    out->reserve(in.size() / 2);
    const auto hexval = [](char c, bool* ok) {
        if (c >= '0' && c <= '9') return int(c - '0');
        if (c >= 'a' && c <= 'f') return int(c - 'a' + 10);
        if (c >= 'A' && c <= 'F') return int(c - 'A' + 10);
        *ok = false;
        return 0;
    };
    for (size_t i = 0; i < in.size(); i += 2) {
        bool ok = true;
        const int hi = hexval(in[i], &ok);
        const int lo = ok ? hexval(in[i + 1], &ok) : 0;
        if (!ok) {
            *err = "非法的十六进制字符";
            return false;
        }
        out->push_back(char(hi * 16 + lo));
    }
    return true;
}

/* ---- UTF-8 码点读写小工具（html_entity / unicode / ascii 共用） ---- */

uint32_t utf8_next(const std::string& s, size_t& i, bool* ok) {
    if (i >= s.size()) { *ok = false; return 0; }
    const unsigned char c = uint8_t(s[i]);
    *ok = true;
    if (c < 0x80) { i += 1; return c; }
    size_t n = 0;
    uint32_t cp = 0;
    if ((c & 0xE0) == 0xC0) { n = 1; cp = c & 0x1F; }
    else if ((c & 0xF0) == 0xE0) { n = 2; cp = c & 0x0F; }
    else if ((c & 0xF8) == 0xF0) { n = 3; cp = c & 0x07; }
    else { *ok = false; i += 1; return 0xFFFD; }
    if (i + n >= s.size() + 1 && i + n > s.size()) { *ok = false; i += 1; return 0xFFFD; }
    for (size_t k = 1; k <= n; k++) {
        if (i + k >= s.size() || (uint8_t(s[i + k]) & 0xC0) != 0x80) {
            *ok = false;
            i += 1;
            return 0xFFFD;
        }
        cp = (cp << 6) | (uint8_t(s[i + k]) & 0x3F);
    }
    i += n + 1;
    return cp;
}

void utf8_append(std::string* out, uint32_t cp) {
    if (cp < 0x80) {
        *out += char(cp);
    } else if (cp < 0x800) {
        *out += char(0xC0 | (cp >> 6));
        *out += char(0x80 | (cp & 0x3F));
    } else if (cp < 0x10000) {
        *out += char(0xE0 | (cp >> 12));
        *out += char(0x80 | ((cp >> 6) & 0x3F));
        *out += char(0x80 | (cp & 0x3F));
    } else {
        *out += char(0xF0 | (cp >> 18));
        *out += char(0x80 | ((cp >> 12) & 0x3F));
        *out += char(0x80 | ((cp >> 6) & 0x3F));
        *out += char(0x80 | (cp & 0x3F));
    }
}

/* ---- Base64url：URL-safe 字母表（- _），填充可选；解码宽容两种字母表 ---- */

std::string b64url_encode(const std::string& in, bool urlsafe, bool padding) {
    static const char* k_std =
        "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    static const char* k_url =
        "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789-_";
    const char* k_tab = urlsafe ? k_url : k_std;
    std::string out;
    out.reserve((in.size() + 2) / 3 * 4);
    size_t i = 0;
    while (i + 3 <= in.size()) {
        const uint32_t v =
            (uint8_t(in[i]) << 16) | (uint8_t(in[i + 1]) << 8) | uint8_t(in[i + 2]);
        out.push_back(k_tab[(v >> 18) & 63]);
        out.push_back(k_tab[(v >> 12) & 63]);
        out.push_back(k_tab[(v >> 6) & 63]);
        out.push_back(k_tab[v & 63]);
        i += 3;
    }
    const size_t rem = in.size() - i;
    if (rem == 1) {
        const uint32_t v = uint8_t(in[i]) << 16;
        out.push_back(k_tab[(v >> 18) & 63]);
        out.push_back(k_tab[(v >> 12) & 63]);
        if (padding) out += "==";
    } else if (rem == 2) {
        const uint32_t v = (uint8_t(in[i]) << 16) | (uint8_t(in[i + 1]) << 8);
        out.push_back(k_tab[(v >> 18) & 63]);
        out.push_back(k_tab[(v >> 12) & 63]);
        out.push_back(k_tab[(v >> 6) & 63]);
        if (padding) out += '=';
    }
    return out;
}

bool b64url_decode(const std::string& in, std::string* out, std::string* err) {
    static int8_t rev[256];
    static bool init = false;
    if (!init) {
        for (int i = 0; i < 256; i++) rev[i] = -1;
        const char* k_tab =
            "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
        for (int i = 0; i < 64; i++) rev[uint8_t(k_tab[i])] = int8_t(i);
        rev[uint8_t('-')] = 62; // URL-safe 等价
        rev[uint8_t('_')] = 63;
        init = true;
    }
    std::string compact;
    for (char c : in) {
        if (c == '=' || c == '\n' || c == '\r' || c == ' ' || c == '\t') continue;
        compact.push_back(c);
    }
    if (compact.size() % 4 == 1) {
        *err = "Base64 长度非法（去除填充后与 4 模 1）";
        return false;
    }
    out->clear();
    uint32_t buf = 0;
    int bits = 0;
    for (char c : compact) {
        const int8_t v = rev[uint8_t(c)];
        if (v < 0) {
            *err = std::string("非法 Base64url 字符 '") + c + "'";
            return false;
        }
        buf = (buf << 6) | uint32_t(v);
        bits += 6;
        if (bits >= 8) {
            bits -= 8;
            out->push_back(char((buf >> bits) & 0xFF));
        }
    }
    return true;
}

/* ---- Base85 / Ascii85（z 压缩缩写不支持；wrapper 为 Adobe <~ ~> 包裹） ---- */

std::string a85_encode(const std::string& in, bool wrapper) {
    std::string out;
    out.reserve((in.size() + 3) / 4 * 5 + 4);
    size_t i = 0;
    while (i < in.size()) {
        const size_t n = std::min<size_t>(4, in.size() - i);
        uint32_t v = 0;
        for (size_t k = 0; k < 4; k++)
            v = (v << 8) | (k < n ? uint8_t(in[i + k]) : 0);
        char group[5];
        for (int k = 4; k >= 0; k--) {
            group[k] = char(33 + v % 85);
            v /= 85;
        }
        out.append(group, n + 1); // 部分组只取 n+1 个字符
        i += n;
    }
    if (wrapper) out = "<~" + out + "~>";
    return out;
}

bool a85_decode(const std::string& in, std::string* out, std::string* err) {
    std::string s = in;
    if (s.rfind("<~", 0) == 0 && s.size() >= 4 && s.substr(s.size() - 2) == "~>") {
        s = s.substr(2, s.size() - 4);
    }
    std::string compact;
    for (char c : s) {
        if (c == '\n' || c == '\r' || c == ' ' || c == '\t') continue;
        compact.push_back(c);
    }
    out->clear();
    char group[5];
    int glen = 0;
    for (char c : compact) {
        if (c == 'z' || c == 'y') {
            *err = "Base85 的 z/y 压缩缩写不支持";
            return false;
        }
        if (c < 33 || c > 117) {
            *err = std::string("非法 Base85 字符 '") + c + "'";
            return false;
        }
        group[glen++] = c;
        if (glen == 5) {
            uint32_t v = 0;
            for (int k = 0; k < 5; k++) v = v * 85 + uint32_t(group[k] - 33);
            if (v > 0xFFFFFFFFu) {
                *err = "Base85 组值溢出";
                return false;
            }
            for (int k = 3; k >= 0; k--) out->push_back(char((v >> (8 * k)) & 0xFF));
            glen = 0;
        }
    }
    if (glen == 1) {
        *err = "Base85 尾部长度非法（1 个字符）";
        return false;
    }
    if (glen > 0) {
        // 尾部 k 个字符补 'u'（84）到 5 位，输出 k-1 字节
        for (int k = glen; k < 5; k++) group[k] = 'u';
        uint32_t v = 0;
        for (int k = 0; k < 5; k++) v = v * 85 + uint32_t(group[k] - 33);
        for (int k = 3; k >= 1; k--) out->push_back(char((v >> (8 * k)) & 0xFF));
    }
    return true;
}

/* ---- HTML 实体：命名实体（&amp; 等）+ 数字实体 &#xNN; ---- */

std::string html_encode(const std::string& in) {
    std::string out;
    out.reserve(in.size());
    size_t i = 0;
    while (i < in.size()) {
        bool ok = true;
        const uint32_t cp = utf8_next(in, i, &ok);
        if (!ok) { out += "\uFFFD"; continue; }
        switch (cp) {
            case '&': out += "&amp;"; break;
            case '<': out += "&lt;"; break;
            case '>': out += "&gt;"; break;
            case '"': out += "&quot;"; break;
            case '\'': out += "&apos;"; break;
            default:
                if (cp < 0x80) {
                    out += char(cp);
                } else {
                    char buf[16];
                    std::snprintf(buf, sizeof buf, "&#x%X;", cp);
                    out += buf;
                }
        }
    }
    return out;
}

struct HtmlEntity { const char* name; uint32_t cp; };

bool html_decode(const std::string& in, std::string* out, std::string* err) {
    static const HtmlEntity k_named[] = {
        {"amp", '&'}, {"lt", '<'}, {"gt", '>'}, {"quot", '"'}, {"apos", '\''},
        {"nbsp", 0xA0}, {"copy", 0xA9}, {"reg", 0xAE}, {"trade", 0x2122},
        {"hellip", 0x2026}, {"mdash", 0x2014}, {"ndash", 0x2013},
        {"laquo", 0xAB}, {"raquo", 0xBB}, {"times", 0xD7}, {"divide", 0xF7},
        {"plusmn", 0xB1}, {"deg", 0xB0}, {"middot", 0xB7}, {"bull", 0x2022},
        {"euro", 0x20AC}, {"pound", 0xA3}, {"yen", 0xA5}, {"cent", 0xA2},
    };
    out->clear();
    for (size_t i = 0; i < in.size(); i++) {
        if (in[i] != '&') {
            out->push_back(in[i]);
            continue;
        }
        const size_t semi = in.find(';', i + 1);
        if (semi == std::string::npos || semi == i + 1) {
            *err = "实体缺少结尾 ';'（如 &amp;）";
            return false;
        }
        const std::string ent = in.substr(i + 1, semi - i - 1);
        if (!ent.empty() && ent[0] == '#') {
            uint32_t cp = 0;
            bool hexv = ent.size() > 1 && (ent[1] == 'x' || ent[1] == 'X');
            const std::string digits = ent.substr(hexv ? 2 : 1);
            if (digits.empty()) {
                *err = "数字实体缺少码点（如 &#x4E2D;）";
                return false;
            }
            for (char c : digits) {
                const int v = isxdigit(uint8_t(c))
                                  ? (c <= '9' ? c - '0'
                                              : (c | 0x20) - 'a' + 10)
                                  : -1;
                if (v < 0 || (!hexv && v > 9)) {
                    *err = "数字实体码点非法";
                    return false;
                }
                cp = cp * (hexv ? 16 : 10) + uint32_t(v);
            }
            if (cp > 0x10FFFF || (cp >= 0xD800 && cp < 0xE000)) {
                *err = "数字实体码点超出 Unicode 范围";
                return false;
            }
            utf8_append(out, cp);
        } else {
            bool found = false;
            for (const auto& e : k_named) {
                if (ent == e.name) {
                    utf8_append(out, e.cp);
                    found = true;
                    break;
                }
            }
            if (!found) {
                *err = "未知命名实体 '&" + ent + ";'";
                return false;
            }
        }
        i = semi;
    }
    return true;
}

/* ---- Unicode：\uXXXX 转义（含代理对）/ U+XXXX 码点列表 ---- */

std::string uni_escape(const std::string& in) {
    std::string out;
    out.reserve(in.size());
    size_t i = 0;
    while (i < in.size()) {
        bool ok = true;
        const uint32_t cp = utf8_next(in, i, &ok);
        if (!ok) { out += "\uFFFD"; continue; }
        if (cp < 0x80 && (cp >= 0x20 && cp < 0x7F)) {
            out += char(cp);
        } else if (cp < 0x10000) {
            char buf[8];
            std::snprintf(buf, sizeof buf, "\\u%04X", cp);
            out += buf;
        } else {
            const uint32_t v = cp - 0x10000;
            char buf[16];
            std::snprintf(buf, sizeof buf, "\\u%04X\\u%04X",
                          0xD800 + (v >> 10), 0xDC00 + (v & 0x3FF));
            out += buf;
        }
    }
    return out;
}

bool uni_unescape(const std::string& in, std::string* out, std::string* err) {
    out->clear();
    uint32_t hi_surrogate = 0;
    for (size_t i = 0; i < in.size(); i++) {
        if (in[i] != '\\') {
            out->push_back(in[i]);
            continue;
        }
        if (i + 1 >= in.size() || in[i + 1] != 'u') {
            *err = "转义序列缺少 'u'（应为 \\uXXXX）";
            return false;
        }
        i += 2;
        uint32_t cp = 0;
        int n = 0;
        while (i < in.size() && n < 4 && isxdigit(uint8_t(in[i]))) {
            const char c = in[i];
            const int v = c <= '9' ? c - '0' : (c | 0x20) - 'a' + 10;
            cp = (cp << 4) | uint32_t(v);
            i++;
            n++;
        }
        if (n != 4) {
            *err = "\\u 后必须恰为 4 位十六进制";
            return false;
        }
        i--;
        if (cp >= 0xD800 && cp < 0xDC00) {
            if (hi_surrogate != 0) {
                *err = "连续两个高位代理（缺少低位代理）";
                return false;
            }
            hi_surrogate = cp;
        } else if (cp >= 0xDC00 && cp < 0xE000) {
            if (hi_surrogate == 0) {
                *err = "孤立的低位代理";
                return false;
            }
            utf8_append(out, 0x10000 + ((hi_surrogate - 0xD800) << 10) + (cp - 0xDC00));
            hi_surrogate = 0;
        } else {
            if (hi_surrogate != 0) {
                *err = "高位代理后未跟低位代理";
                return false;
            }
            utf8_append(out, cp);
        }
    }
    if (hi_surrogate != 0) {
        *err = "结尾悬挂的高位代理";
        return false;
    }
    return true;
}

/* 码点列表（unicode list / ascii 码表共用）；with_dec 为三列码表形态 */
std::string codepoint_table(const std::string& in, bool with_dec) {
    std::string out;
    size_t i = 0;
    while (i < in.size()) {
        bool ok = true;
        const uint32_t cp = utf8_next(in, i, &ok);
        if (!ok) continue;
        char hex[16];
        std::snprintf(hex, sizeof hex, "U+%04X", cp);
        char line[64];
        if (with_dec) {
            const char* shown = (cp >= 0x20 && cp < 0x7F) ? nullptr : "";
            char ch[8];
            if (cp < 0x80 && cp >= 0x20) {
                ch[0] = char(cp);
                ch[1] = 0;
                shown = ch;
            } else {
                shown = "·";
            }
            std::snprintf(line, sizeof line, "%-6u 0x%-4X %s", cp, cp, shown);
        } else {
            std::string ch;
            utf8_append(&ch, cp);
            std::snprintf(line, sizeof line, "%s  %s", hex, ch.c_str());
        }
        out += line;
        out += '\n';
    }
    return out;
}

/* ---- ROT13：仅 [A-Za-z] 旋转 ---- */

std::string rot13(const std::string& in) {
    std::string out;
    out.reserve(in.size());
    for (char c : in) {
        if (c >= 'A' && c <= 'Z') out.push_back(char('A' + (c - 'A' + 13) % 26));
        else if (c >= 'a' && c <= 'z') out.push_back(char('a' + (c - 'a' + 13) % 26));
        else out.push_back(c);
    }
    return out;
}

int invoke(const char* request_json, char** out_response_json) {
    if (!request_json || !out_response_json) {
        box::set_error("devtools.codec: null argument");
        return BOX_ERR_ARGS;
    }
    std::string err;
    Value req = Value::parse(request_json, &err);
    if (!err.empty()) {
        box::set_error("devtools.codec: 请求不是合法 JSON: " + err);
        return BOX_ERR_ARGS;
    }

    const Value* text = req.find("text");
    if (!text || !text->is_string()) {
        box::set_error("devtools.codec: 缺少字符串参数 text");
        return BOX_ERR_ARGS;
    }
    std::string method = "base64";
    if (const Value* m = req.find("method")) method = m->as_string();
    std::string op = "encode";
    if (const Value* o = req.find("op")) op = o->as_string();
    // 方法级选项（manifest 常显；codec-lab 按 method 控制显隐）
    bool urlsafe = true;
    if (const Value* v = req.find("urlsafe"); v && v->is_bool()) urlsafe = v->as_bool();
    bool padding = true;
    if (const Value* v = req.find("padding"); v && v->is_bool()) padding = v->as_bool();
    bool wrapper = false;
    if (const Value* v = req.find("wrapper"); v && v->is_bool()) wrapper = v->as_bool();
    std::string style = "escape";
    if (const Value* v = req.find("style"); v && v->is_string()) style = v->as_string();

    // 单向方法（rot13 两个 op 同效；ascii/list 只出表）
    if (method == "rot13") {
        Value resp = Value::object();
        resp.set("ok", true);
        resp.set("method", method);
        resp.set("op", op);
        resp.set("text", rot13(text->as_string()));
        *out_response_json = box::dup_cstr(resp.dump());
        return *out_response_json ? BOX_OK : BOX_ERR_INTERNAL;
    }
    if (method == "ascii") {
        Value resp = Value::object();
        resp.set("ok", true);
        resp.set("method", method);
        resp.set("op", op);
        resp.set("text", codepoint_table(text->as_string(), true));
        *out_response_json = box::dup_cstr(resp.dump());
        return *out_response_json ? BOX_OK : BOX_ERR_INTERNAL;
    }
    if (method == "unicode" && style == "list") {
        Value resp = Value::object();
        resp.set("ok", true);
        resp.set("method", method);
        resp.set("op", op);
        resp.set("text", codepoint_table(text->as_string(), false));
        *out_response_json = box::dup_cstr(resp.dump());
        return *out_response_json ? BOX_OK : BOX_ERR_INTERNAL;
    }

    std::string result;
    if (op == "encode") {
        if (method == "base64") result = b64_encode(text->as_string());
        else if (method == "base64url") result = b64url_encode(text->as_string(), urlsafe, padding);
        else if (method == "base32") result = b32_encode(text->as_string());
        else if (method == "base58") result = b58_encode(text->as_string());
        else if (method == "base85") result = a85_encode(text->as_string(), wrapper);
        else if (method == "url") result = url_encode(text->as_string());
        else if (method == "hex") result = hex_encode(text->as_string());
        else if (method == "html_entity") result = html_encode(text->as_string());
        else if (method == "unicode") result = uni_escape(text->as_string());
        else {
            Value resp = Value::object();
            resp.set("ok", false);
            resp.set("error",
                     "不支持的编码方式 '" + method +
                         "'（可选：base64 / base64url / base32 / base58 / base85 / "
                         "url / hex / html_entity / unicode / ascii / rot13）");
            *out_response_json = box::dup_cstr(resp.dump());
            return *out_response_json ? BOX_OK : BOX_ERR_INTERNAL;
        }
    } else if (op == "decode") {
        std::string derr;
        bool ok = false;
        if (method == "base64") ok = b64_decode(text->as_string(), &result, &derr);
        else if (method == "base64url") ok = b64url_decode(text->as_string(), &result, &derr);
        else if (method == "base32") ok = b32_decode(text->as_string(), &result, &derr);
        else if (method == "base58") ok = b58_decode(text->as_string(), &result, &derr);
        else if (method == "base85") ok = a85_decode(text->as_string(), &result, &derr);
        else if (method == "url") ok = url_decode(text->as_string(), &result, &derr);
        else if (method == "hex") ok = hex_decode(text->as_string(), &result, &derr);
        else if (method == "html_entity") ok = html_decode(text->as_string(), &result, &derr);
        else if (method == "unicode") ok = uni_unescape(text->as_string(), &result, &derr);
        else {
            Value resp = Value::object();
            resp.set("ok", false);
            resp.set("error",
                     "不支持的解码方式 '" + method +
                         "'（可选：base64 / base64url / base32 / base58 / base85 / "
                         "url / hex / html_entity / unicode）");
            *out_response_json = box::dup_cstr(resp.dump());
            return *out_response_json ? BOX_OK : BOX_ERR_INTERNAL;
        }
        if (!ok) {
            Value resp = Value::object();
            resp.set("ok", false);
            resp.set("error", derr);
            *out_response_json = box::dup_cstr(resp.dump());
            return *out_response_json ? BOX_OK : BOX_ERR_INTERNAL;
        }
    } else {
        Value resp = Value::object();
        resp.set("ok", false);
        resp.set("error", "不支持的操作 '" + op + "'（可选：encode / decode）");
        *out_response_json = box::dup_cstr(resp.dump());
        return *out_response_json ? BOX_OK : BOX_ERR_INTERNAL;
    }

    Value resp = Value::object();
    resp.set("ok", true);
    resp.set("method", method);
    resp.set("op", op);
    resp.set("text", result);
    *out_response_json = box::dup_cstr(resp.dump());
    return *out_response_json ? BOX_OK : BOX_ERR_INTERNAL;
}

static const box::Module box_module_codec = {
    "devtools.codec",
    "devtools",
    "编码转换",
    R"([{"name":"text","type":"string","multiline":true,"required":true},
        {"name":"method","type":"string","options":["base64","base64url","base32","base58","base85","url","hex","html_entity","unicode","ascii","rot13"],"default":"base64"},
        {"name":"op","type":"string","options":["encode","decode"],"default":"encode"},
        {"name":"urlsafe","type":"bool","default":true,"placeholder":"仅 base64url：URL-safe 字母表（- _）"},
        {"name":"padding","type":"bool","default":true,"placeholder":"仅 base64url：保留 = 填充"},
        {"name":"wrapper","type":"bool","default":false,"placeholder":"仅 base85：Adobe <~ ~> 包裹"},
        {"name":"style","type":"string","options":["escape","list"],"default":"escape","placeholder":"仅 unicode：escape 转义 / list 码点列表"}])",
    R"({"type":"string","copyable":true})",
    &invoke,
    R"({"workspace":"codec-lab"})", // manifest v2：前端把 devtools.codec 分派到编码流水线工作台
};

BOX_REGISTER_MODULE(box_module_codec)

} // namespace

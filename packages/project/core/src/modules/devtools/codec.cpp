// devtools.codec —— Base64 / URL / Hex 编解码
#include "abi/registry.hpp"
#include "box/box.h"
#include "support/json.hpp"

#include <algorithm>
#include <cctype>
#include <cstdint>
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

    std::string result;
    if (op == "encode") {
        if (method == "base64") result = b64_encode(text->as_string());
        else if (method == "base32") result = b32_encode(text->as_string());
        else if (method == "base58") result = b58_encode(text->as_string());
        else if (method == "url") result = url_encode(text->as_string());
        else if (method == "hex") result = hex_encode(text->as_string());
        else {
            Value resp = Value::object();
            resp.set("ok", false);
            resp.set("error",
                     "不支持的编码方式 '" + method +
                         "'（可选：base64 / base32 / base58 / url / hex）");
            *out_response_json = box::dup_cstr(resp.dump());
            return *out_response_json ? BOX_OK : BOX_ERR_INTERNAL;
        }
    } else if (op == "decode") {
        std::string derr;
        bool ok = false;
        if (method == "base64") ok = b64_decode(text->as_string(), &result, &derr);
        else if (method == "base32") ok = b32_decode(text->as_string(), &result, &derr);
        else if (method == "base58") ok = b58_decode(text->as_string(), &result, &derr);
        else if (method == "url") ok = url_decode(text->as_string(), &result, &derr);
        else if (method == "hex") ok = hex_decode(text->as_string(), &result, &derr);
        else {
            Value resp = Value::object();
            resp.set("ok", false);
            resp.set("error",
                     "不支持的解码方式 '" + method +
                         "'（可选：base64 / base32 / base58 / url / hex）");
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
        {"name":"method","type":"string","options":["base64","base32","base58","url","hex"],"default":"base64"},
        {"name":"op","type":"string","options":["encode","decode"],"default":"encode"}])",
    R"({"type":"string","copyable":true})",
    &invoke,
};

BOX_REGISTER_MODULE(box_module_codec)

} // namespace

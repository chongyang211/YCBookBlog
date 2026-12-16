// devtools.jwt —— JWT 解码（header/payload base64url → JSON）+ HS256 签名校验
// RS/ES 等非对称验签不做（方案 D 系约定）；exp/iat/nbf 自动转 ISO UTC
#include "abi/registry.hpp"
#include "box/box.h"
#include "support/hash.hpp"
#include "support/json.hpp"
#include "third_party/yyjson/yyjson.h"

#include <cstdio>
#include <ctime>
#include <string>
#include <vector>

namespace {

using box::json::Value;

/* base64url（无填充）→ 原始字节；失败返回 false */
bool b64url_decode(const std::string& in, std::string* out) {
    static int8_t rev[256];
    static bool init = false;
    if (!init) {
        for (int i = 0; i < 256; i++) rev[i] = -1;
        const char* k_tab =
            "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
        for (int i = 0; i < 64; i++) rev[uint8_t(k_tab[i])] = int8_t(i);
        rev[uint8_t('-')] = 62; // base64url 与标准表差异
        rev[uint8_t('_')] = 63;
        init = true;
    }
    out->clear();
    uint32_t buf = 0;
    int bits = 0;
    for (char c : in) {
        if (c == '=') break; // 容忍补齐的 '='
        const int8_t v = rev[uint8_t(c)];
        if (v < 0) return false;
        buf = (buf << 6) | uint32_t(v);
        bits += 6;
        if (bits >= 8) {
            bits -= 8;
            out->push_back(char((buf >> bits) & 0xFF));
        }
    }
    return true;
}

std::string to_hex(const std::string& s) {
    return box::hash::to_hex(reinterpret_cast<const uint8_t*>(s.data()), s.size());
}

/* epoch 秒 → ISO UTC（时间戳字段可读化） */
std::string iso_utc(int64_t sec) {
    const time_t t = time_t(sec);
    std::tm tmv{};
#ifdef _WIN32
    gmtime_s(&tmv, &t);
#else
    gmtime_r(&t, &tmv);
#endif
    char buf[32];
    std::snprintf(buf, sizeof buf, "%04d-%02d-%02dT%02d:%02d:%02dZ", tmv.tm_year + 1900,
                  tmv.tm_mon + 1, tmv.tm_mday, tmv.tm_hour, tmv.tm_min, tmv.tm_sec);
    return buf;
}

/* 把 payload 里的 exp/iat/nbf 从数字换成人读字符串（原值保留在 *_raw） */
Value prettify_times(const Value& claims) {
    Value out = Value::object();
    for (const auto& [k, v] : claims.members()) {
        static const char* k_time_keys[] = {"exp", "iat", "nbf"};
        bool is_time = false;
        for (const char* tk : k_time_keys)
            if (k == tk) is_time = true;
        if (is_time && v.is_number()) {
            out.set(k + "_raw", v.as_number());
            out.set(k, iso_utc(int64_t(v.as_number())));
        } else {
            out.set(k, v);
        }
    }
    return out;
}

int invoke(const char* request_json, char** out_response_json) {
    if (!request_json || !out_response_json) {
        box::set_error("devtools.jwt: null argument");
        return BOX_ERR_ARGS;
    }
    std::string err;
    Value req = Value::parse(request_json, &err);
    if (!err.empty()) {
        box::set_error("devtools.jwt: 请求不是合法 JSON: " + err);
        return BOX_ERR_ARGS;
    }
    const Value* token = req.find("token");
    if (!token || !token->is_string() || token->as_string().empty()) {
        box::set_error("devtools.jwt: 缺少非空字符串参数 token");
        return BOX_ERR_ARGS;
    }
    const std::string key = req.find("key") && req.find("key")->is_string()
                                ? req.find("key")->as_string()
                                : "";

    // 切三段
    const std::string t = token->as_string();
    std::vector<std::string> parts;
    size_t start = 0;
    for (size_t i = 0; i <= t.size(); i++) {
        if (i == t.size() || t[i] == '.') {
            parts.push_back(t.substr(start, i - start));
            start = i + 1;
        }
    }
    if (parts.size() != 3) {
        Value resp = Value::object();
        resp.set("ok", false);
        resp.set("error", "不是合法的 JWT（应为 header.payload.signature 三段，实际 " +
                              std::to_string(parts.size()) + " 段）");
        *out_response_json = box::dup_cstr(resp.dump());
        return *out_response_json ? BOX_OK : BOX_ERR_INTERNAL;
    }

    std::string header_raw, payload_raw, sig_raw;
    if (!b64url_decode(parts[0], &header_raw) || !b64url_decode(parts[1], &payload_raw) ||
        !b64url_decode(parts[2], &sig_raw)) {
        Value resp = Value::object();
        resp.set("ok", false);
        resp.set("error", "base64url 解码失败（含非法字符）");
        *out_response_json = box::dup_cstr(resp.dump());
        return *out_response_json ? BOX_OK : BOX_ERR_INTERNAL;
    }

    std::string herr, perr;
    Value header = Value::parse(header_raw, &herr);
    Value payload = Value::parse(payload_raw, &perr);
    if (!herr.empty() || !perr.empty()) {
        Value resp = Value::object();
        resp.set("ok", false);
        resp.set("error", std::string("解码后的 ") + (herr.empty() ? "payload" : "header") +
                              " 不是合法 JSON");
        *out_response_json = box::dup_cstr(resp.dump());
        return *out_response_json ? BOX_OK : BOX_ERR_INTERNAL;
    }

    Value resp = Value::object();
    resp.set("ok", true);
    resp.set("header", header);
    resp.set("payload", prettify_times(payload));
    resp.set("signature", to_hex(sig_raw));
    const std::string alg = header.find("alg") ? header.find("alg")->as_string() : "";
    resp.set("alg", alg);

    // 验签：仅 HS256（HMAC-SHA256）
    if (!key.empty()) {
        if (alg == "HS256") {
            const std::string mac = box::hash::hmac_sha256_hex(key, parts[0] + "." + parts[1]);
            const bool verified = mac == to_hex(sig_raw);
            resp.set("verified", verified);
        } else if (alg == "none") {
            resp.set("verified", false);
            resp.set("warning", "alg=none 无签名，任何人都可伪造，切勿信任");
        } else if (alg.compare(0, 2, "HS") == 0) {
            resp.set("error", "验签暂只支持 HS256，收到 " + alg);
        } else {
            resp.set("error", "非对称算法（" + alg + "）验签不在本工具范围（见方案约定）");
        }
    }

    *out_response_json = box::dup_cstr(resp.dump());
    return *out_response_json ? BOX_OK : BOX_ERR_INTERNAL;
}

static const box::Module box_module_jwt = {
    "devtools.jwt",
    "devtools",
    "JWT 解析",
    R"([{"name":"token","type":"string","multiline":true,"required":true},
        {"name":"key","type":"string"}])",
    R"({"type":"jwt"})",
    &invoke,
};

BOX_REGISTER_MODULE(box_module_jwt)

} // namespace

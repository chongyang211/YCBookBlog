// devtools.hash —— 文本哈希：MD5 / SHA-1 / SHA-224 / SHA-256 / SHA-384 / SHA-512 / SM3 / CRC32
// key 非空触发 HMAC（限 SHA-1/256/512）；format=hex|base64；uppercase 控制十六进制大小写
#include "abi/registry.hpp"
#include "box/box.h"
#include "support/hash.hpp"
#include "support/json.hpp"

#include <algorithm>
#include <cctype>
#include <cstdint>
#include <string>

namespace {

using box::json::Value;

/* ---- Base64：标准字母表 + '=' 填充（与 devtools.codec 同实现） ---- */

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

std::string hex_to_bytes(const std::string& hex) {
    std::string out;
    out.reserve(hex.size() / 2);
    for (size_t i = 0; i + 1 < hex.size(); i += 2) {
        auto nib = [](char c) -> int {
            if (c >= '0' && c <= '9') return c - '0';
            if (c >= 'a' && c <= 'f') return c - 'a' + 10;
            return c - 'A' + 10;
        };
        out.push_back(char((nib(hex[i]) << 4) | nib(hex[i + 1])));
    }
    return out;
}

int invoke(const char* request_json, char** out_response_json) {
    if (!request_json || !out_response_json) {
        box::set_error("devtools.hash: null argument");
        return BOX_ERR_ARGS;
    }
    std::string err;
    Value req = Value::parse(request_json, &err);
    if (!err.empty()) {
        box::set_error("devtools.hash: 请求不是合法 JSON: " + err);
        return BOX_ERR_ARGS;
    }

    const Value* text = req.find("text");
    if (!text || !text->is_string()) {
        box::set_error("devtools.hash: 缺少字符串参数 text");
        return BOX_ERR_ARGS;
    }
    std::string algo = "sha256";
    if (const Value* a = req.find("algo")) {
        if (!a->is_string()) {
            box::set_error("devtools.hash: 参数 algo 必须是字符串");
            return BOX_ERR_ARGS;
        }
        algo = a->as_string();
    }
    std::string key;
    if (const Value* k = req.find("key")) {
        if (!k->is_string()) {
            box::set_error("devtools.hash: 参数 key 必须是字符串");
            return BOX_ERR_ARGS;
        }
        key = k->as_string();
    }
    std::string format = "hex";
    if (const Value* f = req.find("format")) {
        if (!f->is_string()) {
            box::set_error("devtools.hash: 参数 format 必须是字符串");
            return BOX_ERR_ARGS;
        }
        format = f->as_string();
    }
    bool uppercase = false;
    if (const Value* u = req.find("uppercase")) {
        if (!u->is_bool()) {
            box::set_error("devtools.hash: 参数 uppercase 必须是布尔值");
            return BOX_ERR_ARGS;
        }
        uppercase = u->as_bool();
    }

    const bool hmac_mode = !key.empty();
    const char* k_algos = "md5 / sha1 / sha224 / sha256 / sha384 / sha512 / sm3 / crc32";
    const char* k_hmac_algos = "sha1 / sha256 / sha512";

    std::string hex;
    std::string warning;
    if (hmac_mode) {
        if (algo == "sha1") {
            hex = box::hash::hmac_sha1_hex(key, text->as_string());
        } else if (algo == "sha256") {
            hex = box::hash::hmac_sha256_hex(key, text->as_string());
        } else if (algo == "sha512") {
            hex = box::hash::hmac_sha512_hex(key, text->as_string());
        } else {
            // 业务级失败：作为可展示结果返回，而不是只报错
            Value resp = Value::object();
            resp.set("ok", false);
            resp.set("error", "HMAC 不支持算法 '" + algo + "'（可选：" + k_hmac_algos + "）");
            *out_response_json = box::dup_cstr(resp.dump());
            return *out_response_json ? BOX_OK : BOX_ERR_INTERNAL;
        }
    } else if (algo == "md5") {
        hex = box::hash::md5_hex(text->as_string());
        warning = "MD5 已不安全，仅可用于缓存键、去重等非安全场景";
    } else if (algo == "sha1") {
        hex = box::hash::sha1_hex(text->as_string());
        warning = "SHA-1 已不安全，仅可用于非安全场景";
    } else if (algo == "sha224") {
        hex = box::hash::sha224_hex(text->as_string());
    } else if (algo == "sha256") {
        hex = box::hash::sha256_hex(text->as_string());
    } else if (algo == "sha384") {
        hex = box::hash::sha384_hex(text->as_string());
    } else if (algo == "sha512") {
        hex = box::hash::sha512_hex(text->as_string());
    } else if (algo == "sm3") {
        hex = box::hash::sm3_hex(text->as_string());
    } else if (algo == "crc32") {
        hex = box::hash::crc32_hex(text->as_string());
    } else {
        // 业务级失败：作为可展示结果返回，而不是只报错
        Value resp = Value::object();
        resp.set("ok", false);
        resp.set("error", "不支持的哈希算法 '" + algo + "'（可选：" + k_algos + "）");
        *out_response_json = box::dup_cstr(resp.dump());
        return *out_response_json ? BOX_OK : BOX_ERR_INTERNAL;
    }

    std::string digest;
    if (format == "hex") {
        digest = uppercase ? hex : hex;
        if (uppercase) {
            std::transform(digest.begin(), digest.end(), digest.begin(),
                           [](unsigned char c) { return char(std::toupper(c)); });
        }
    } else if (format == "base64") {
        digest = b64_encode(hex_to_bytes(hex));
    } else {
        box::set_error("devtools.hash: 参数 format 必须是 hex 或 base64");
        return BOX_ERR_ARGS;
    }

    Value resp = Value::object();
    resp.set("ok", true);
    resp.set("algo", algo);
    resp.set("hmac", hmac_mode);
    resp.set("format", format);
    resp.set("text", digest); // ToolView 通用结果渲染优先展示 text（可复制）
    resp.set("digest", digest);
    resp.set("hex", digest); // 兼容旧字段名
    if (!warning.empty()) resp.set("warning", warning);
    *out_response_json = box::dup_cstr(resp.dump());
    return *out_response_json ? BOX_OK : BOX_ERR_INTERNAL;
}

static const box::Module box_module_hash = {
    "devtools.hash",
    "devtools",
    "文本哈希",
    R"([{"name":"text","type":"string","multiline":true,"required":true},
        {"name":"key","type":"string","required":false,"placeholder":"留空则做普通哈希；非空触发 HMAC（限 sha1/sha256/sha512）"},
        {"name":"algo","type":"string","options":["md5","sha1","sha224","sha256","sha384","sha512","sm3","crc32"],"default":"sha256"},
        {"name":"format","type":"string","options":["hex","base64"],"default":"hex"},
        {"name":"uppercase","type":"bool","default":false}])",
    R"({"type":"string","copyable":true})",
    &invoke,
};

BOX_REGISTER_MODULE(box_module_hash)

} // namespace

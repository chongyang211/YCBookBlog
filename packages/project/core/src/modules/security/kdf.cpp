// security.kdf —— PBKDF2-HMAC-SHA256 参数化派生（支撑层 box::crypto::pbkdf2_hmac_sha256）
// 输出口令派生密钥：format=hex|base64，dkLen 上限 512 字节，迭代上限 10,000,000。
#include "abi/registry.hpp"
#include "box/box.h"
#include "support/crypto.hpp"
#include "support/hash.hpp"
#include "support/json.hpp"

#include <cstdint>
#include <string>
#include <vector>

namespace {

using box::json::Value;

/* Base64（标准字母表 + 填充，与 codec/aes 同口径） */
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

int fail(Value* resp, const std::string& msg, char** out_response_json) {
    resp->set("ok", false);
    resp->set("error", msg);
    *out_response_json = box::dup_cstr(resp->dump());
    return *out_response_json ? BOX_OK : BOX_ERR_INTERNAL;
}

int invoke(const char* request_json, char** out_response_json) {
    if (!request_json || !out_response_json) {
        box::set_error("security.kdf: null argument");
        return BOX_ERR_ARGS;
    }
    std::string err;
    Value req = Value::parse(request_json, &err);
    if (!err.empty()) {
        box::set_error("security.kdf: 请求不是合法 JSON: " + err);
        return BOX_ERR_ARGS;
    }

    const Value* pass = req.find("pass");
    if (!pass || !pass->is_string() || pass->as_string().empty()) {
        box::set_error("security.kdf: 缺少非空字符串参数 pass");
        return BOX_ERR_ARGS;
    }
    std::string salt;
    if (const Value* v = req.find("salt"); v && v->is_string()) {
        salt = v->as_string();
    }
    double iterations = 100000;
    if (const Value* v = req.find("iterations"); v && v->is_number()) {
        iterations = v->as_number();
    }
    double dk_len = 32;
    if (const Value* v = req.find("dk_len"); v && v->is_number()) {
        dk_len = v->as_number();
    }
    std::string format = "hex";
    if (const Value* v = req.find("format"); v && v->is_string()) format = v->as_string();

    Value resp = Value::object();
    resp.set("ok", true);
    resp.set("algorithm", "pbkdf2-hmac-sha256");

    if (iterations < 1 || iterations > 10000000) {
        return fail(&resp, "iterations 必须在 1 ~ 10,000,000 之间", out_response_json);
    }
    if (dk_len < 1 || dk_len > 512) {
        return fail(&resp, "dk_len 必须在 1 ~ 512 字节之间", out_response_json);
    }
    if (format != "hex" && format != "base64") {
        return fail(&resp, "format 必须是 hex 或 base64", out_response_json);
    }

    const std::string dk = box::crypto::pbkdf2_hmac_sha256(
        pass->as_string(), salt, int(iterations), size_t(dk_len));
    std::string out;
    if (format == "hex") {
        out = box::hash::to_hex(reinterpret_cast<const uint8_t*>(dk.data()), dk.size());
    } else {
        out = b64_encode(dk);
    }
    resp.set("iterations", int(iterations));
    resp.set("dk_len", int(dk_len));
    resp.set("text", out); // ToolView 通用结果渲染优先展示 text（可复制）
    resp.set("key", out);
    *out_response_json = box::dup_cstr(resp.dump());
    return *out_response_json ? BOX_OK : BOX_ERR_INTERNAL;
}

static const box::Module box_module_kdf = {
    "security.kdf",
    "security",
    "PBKDF2 口令派生",
    R"([{"name":"pass","type":"string","required":true},
        {"name":"salt","type":"string","placeholder":"盐（任意长度，建议 ≥8 字节）"},
        {"name":"iterations","type":"number","default":100000},
        {"name":"dk_len","type":"number","default":32},
        {"name":"format","type":"string","options":["hex","base64"],"default":"hex"}])",
    R"({"type":"string","copyable":true})",
    &invoke,
    // 收敛进安全工作台（security-lab「派生」分区）
    R"({"hidden":true})",
};

BOX_REGISTER_MODULE(box_module_kdf)

} // namespace

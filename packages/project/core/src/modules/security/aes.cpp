// security.aes —— 文本加解密：AES-128/256，CBC/CTR
// format=cryptojs：口令信封（"Salted__"+盐，EVP_BytesToKey 派生，与 CryptoJS/openssl 互通）
// format=raw：显式 hex 密钥与 IV，密文用 hex 表示
#include "abi/registry.hpp"
#include "box/box.h"
#include "support/crypto.hpp"
#include "support/json.hpp"

#include <cstdint>
#include <string>

namespace {

using box::json::Value;

/* ---- 编码小工具（与 devtools.codec 同口径，模块本地私有） ---- */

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

bool b64_decode(const std::string& in, std::string* out, std::string* err = nullptr) {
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
    for (char c : in) {
        if (c == '=' || c == '\n' || c == '\r' || c == ' ' || c == '\t') continue;
        compact.push_back(c);
    }
    if (compact.size() % 4 == 1) {
        if (err) *err = "Base64 长度非法";
        return false;
    }
    out->clear();
    uint32_t buf = 0;
    int bits = 0;
    for (char c : compact) {
        const int8_t v = rev[uint8_t(c)];
        if (v < 0) {
            if (err) *err = "非法 Base64 字符";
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
    const auto hv = [](char c, bool* ok) {
        if (c >= '0' && c <= '9') return c - '0';
        if (c >= 'a' && c <= 'f') return c - 'a' + 10;
        if (c >= 'A' && c <= 'F') return c - 'A' + 10;
        *ok = false;
        return 0;
    };
    out->clear();
    for (size_t i = 0; i < in.size(); i += 2) {
        bool ok = true;
        const int hi = hv(in[i], &ok);
        const int lo = ok ? hv(in[i + 1], &ok) : 0;
        if (!ok) {
            *err = "非法的十六进制字符";
            return false;
        }
        out->push_back(char(hi * 16 + lo));
    }
    return true;
}

/* 业务级失败响应 */
int fail(Value* resp, const std::string& msg, char** out_response_json) {
    resp->set("ok", false);
    resp->set("error", msg);
    *out_response_json = box::dup_cstr(resp->dump());
    return *out_response_json ? BOX_OK : BOX_ERR_INTERNAL;
}

/* 随机盐：显式 salt 参数（8 字节的 hex）优先，其次桥接注入的 _box_entropy 前 8 字节 */
bool take_salt(const Value& req, std::string* salt, std::string* err) {
    if (const Value* v = req.find("salt"); v && v->is_string() && !v->as_string().empty()) {
        if (!hex_decode(v->as_string(), salt, err)) return false;
        if (salt->size() != 8) {
            *err = "盐必须是 8 字节（16 个 hex 字符）";
            return false;
        }
        return true;
    }
    if (const Value* e = req.find("_box_entropy"); e && e->is_string() &&
                                                    e->as_string().size() >= 16) {
        return hex_decode(e->as_string().substr(0, 16), salt, err);
    }
    *err = "缺少随机盐（请传 salt 或由界面注入熵）";
    return false;
}

int invoke(const char* request_json, char** out_response_json) {
    if (!request_json || !out_response_json) {
        box::set_error("security.aes: null argument");
        return BOX_ERR_ARGS;
    }
    std::string err;
    Value req = Value::parse(request_json, &err);
    if (!err.empty()) {
        box::set_error("security.aes: 请求不是合法 JSON: " + err);
        return BOX_ERR_ARGS;
    }
    const Value* text = req.find("text");
    if (!text || !text->is_string()) {
        box::set_error("security.aes: 缺少字符串参数 text");
        return BOX_ERR_ARGS;
    }
    const Value* key = req.find("key");
    if (!key || !key->is_string() || key->as_string().empty()) {
        box::set_error("security.aes: 缺少非空字符串参数 key");
        return BOX_ERR_ARGS;
    }
    std::string op = "encrypt";
    if (const Value* v = req.find("op")) op = v->as_string();
    std::string format = "cryptojs";
    if (const Value* v = req.find("format")) format = v->as_string();
    std::string mode = "cbc";
    if (const Value* v = req.find("mode")) mode = v->as_string();

    Value resp = Value::object();
    resp.set("ok", true);
    resp.set("op", op);
    resp.set("format", format);
    resp.set("mode", mode);

    if (op != "encrypt" && op != "decrypt")
        return fail(&resp, "不支持的操作 '" + op + "'（可选：encrypt / decrypt）",
                    out_response_json);
    if (format != "cryptojs" && format != "raw")
        return fail(&resp, "不支持的格式 '" + format + "'（可选：cryptojs / raw）",
                    out_response_json);
    if (mode != "cbc" && mode != "ctr")
        return fail(&resp, "不支持的模式 '" + mode + "'（可选：cbc / ctr）", out_response_json);

    std::string out;
    if (format == "cryptojs") {
        // 口令信封：key 即口令
        if (op == "encrypt") {
            std::string salt;
            if (!take_salt(req, &salt, &err)) return fail(&resp, err, out_response_json);
            std::string env;
            if (!box::crypto::aes_envelope("encrypt", mode, key->as_string(), salt,
                                           text->as_string(), &env, &err))
                return fail(&resp, err, out_response_json);
            resp.set("salt", hex_encode(salt));
            out = b64_encode(env);
        } else {
            std::string env;
            if (!b64_decode(text->as_string(), &env, &err)) {
                return fail(&resp, err, out_response_json);
            }
            if (!box::crypto::aes_envelope("decrypt", mode, key->as_string(), "", env, &out,
                                           &err))
                return fail(&resp, err, out_response_json);
        }
    } else {
        // 裸格式：key/iv 都是 hex
        std::string key_bytes;
        if (!hex_decode(key->as_string(), &key_bytes, &err)) {
            return fail(&resp, "密钥 " + err, out_response_json);
        }
        if (key_bytes.size() != 16 && key_bytes.size() != 32) {
            return fail(&resp, "密钥必须是 32 或 64 个 hex 字符（AES-128/256）",
                        out_response_json);
        }
        std::string iv_bytes;
        if (const Value* v = req.find("iv"); v && v->is_string() && !v->as_string().empty()) {
            if (!hex_decode(v->as_string(), &iv_bytes, &err)) {
                return fail(&resp, "IV " + err, out_response_json);
            }
        } else if (const Value* e = req.find("_box_entropy");
                   e && e->is_string() && e->as_string().size() >= 32) {
            if (!hex_decode(e->as_string().substr(16, 32), &iv_bytes, &err)) {
                return fail(&resp, "IV " + err, out_response_json);
            }
        } else {
            return fail(&resp, "raw 格式需要显式 IV（32 个 hex 字符）", out_response_json);
        }
        if (iv_bytes.size() != 16) {
            return fail(&resp, "IV 必须是 32 个 hex 字符（16 字节）", out_response_json);
        }

        if (op == "encrypt") {
            const std::string data = mode == "cbc"
                                         ? box::crypto::pad_pkcs7(text->as_string())
                                         : text->as_string();
            std::string enc;
            if (!box::crypto::aes_raw("encrypt", mode, key_bytes, iv_bytes, data, &enc, &err))
                return fail(&resp, err, out_response_json);
            resp.set("iv", hex_encode(iv_bytes));
            out = hex_encode(enc);
        } else {
            std::string cipher;
            if (!hex_decode(text->as_string(), &cipher, &err)) {
                return fail(&resp, "密文 " + err, out_response_json);
            }
            std::string plain;
            if (!box::crypto::aes_raw("decrypt", mode, key_bytes, iv_bytes, cipher, &plain,
                                      &err))
                return fail(&resp, err, out_response_json);
            if (mode == "cbc" && !box::crypto::unpad_pkcs7(&plain, &err)) {
                return fail(&resp, err + "（密钥错误或密文损坏）", out_response_json);
            }
            out = plain;
        }
    }

    resp.set("text", out);
    *out_response_json = box::dup_cstr(resp.dump());
    return *out_response_json ? BOX_OK : BOX_ERR_INTERNAL;
}

static const box::Module box_module_aes = {
    "security.aes",
    "security",
    "AES 加解密",
    R"([{"name":"text","type":"string","multiline":true,"required":true},
        {"name":"key","type":"string","required":true},
        {"name":"op","type":"string","options":["encrypt","decrypt"],"default":"encrypt"},
        {"name":"format","type":"string","options":["cryptojs","raw"],"default":"cryptojs"},
        {"name":"mode","type":"string","options":["cbc","ctr"],"default":"cbc"},
        {"name":"iv","type":"string"},
        {"name":"salt","type":"string"}])",
    R"({"type":"string","copyable":true})",
    &invoke,
};

BOX_REGISTER_MODULE(box_module_aes)

} // namespace

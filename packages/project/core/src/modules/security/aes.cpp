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
    std::string padding = "pkcs7";
    if (const Value* v = req.find("padding"); v && v->is_string()) padding = v->as_string();
    std::string aad;
    if (const Value* v = req.find("aad"); v && v->is_string()) aad = v->as_string();
    bool combined = false;
    if (const Value* v = req.find("combined"); v && v->is_bool()) combined = v->as_bool();

    Value resp = Value::object();
    resp.set("ok", true);
    resp.set("op", op);
    resp.set("format", format);
    resp.set("mode", mode);
    resp.set("padding", padding);
    if (!aad.empty()) resp.set("aad", aad);

    if (op != "encrypt" && op != "decrypt")
        return fail(&resp, "不支持的操作 '" + op + "'（可选：encrypt / decrypt）",
                    out_response_json);
    if (format != "cryptojs" && format != "raw")
        return fail(&resp, "不支持的格式 '" + format + "'（可选：cryptojs / raw）",
                    out_response_json);
    if (mode != "cbc" && mode != "ctr" && mode != "ecb" && mode != "gcm")
        return fail(&resp, "不支持的模式 '" + mode + "'（可选：cbc / ctr / ecb / gcm）",
                    out_response_json);
    if (padding != "pkcs7" && padding != "none")
        return fail(&resp, "padding 必须是 pkcs7 或 none", out_response_json);
    if (format == "cryptojs" && (mode == "ecb" || mode == "gcm"))
        return fail(&resp, "cryptojs 信封仅支持 cbc / ctr（ecb / gcm 请改用 raw 格式）",
                    out_response_json);
    if (mode == "ecb") resp.set("warning", "ECB 模式不隐藏数据模式特征，仅用于教学与互操作，勿用于真实数据保护");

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
        if (key_bytes.size() != 16 && key_bytes.size() != 24 && key_bytes.size() != 32) {
            return fail(&resp, "密钥必须是 32/48/64 个 hex 字符（AES-128/192/256）",
                        out_response_json);
        }
        const size_t bits = key_bytes.size() * 8;
        if (const Value* v = req.find("bits"); v && v->is_number()) {
            const double want = v->as_number();
            if (want != double(bits)) {
                return fail(&resp, "密钥长度（" + std::to_string(bits) +
                                       " 位）与 bits 参数（" +
                                       std::to_string(int(want)) + "）不匹配",
                            out_response_json);
            }
        }
        resp.set("bits", int(bits));

        if (mode == "gcm") {
            // GCM：nonce 12 字节（24 hex），tag 16 字节；文本/密文/tag 用 base64
            std::string nonce;
            if (op == "encrypt") {
                if (const Value* v = req.find("iv"); v && v->is_string() &&
                                                       !v->as_string().empty()) {
                    if (!hex_decode(v->as_string(), &nonce, &err))
                        return fail(&resp, "nonce " + err, out_response_json);
                } else if (const Value* e = req.find("_box_entropy");
                           e && e->is_string() && e->as_string().size() >= 24) {
                    if (!hex_decode(e->as_string().substr(0, 24), &nonce, &err))
                        return fail(&resp, "nonce " + err, out_response_json);
                } else {
                    return fail(&resp, "GCM 加密需要显式 nonce（24 个 hex 字符）",
                                out_response_json);
                }
            } else {
                // 解密：nonce 优先取 iv 参数，其次从 combined 文本头部切出
                if (const Value* v = req.find("iv"); v && v->is_string() &&
                                                       !v->as_string().empty()) {
                    if (!hex_decode(v->as_string(), &nonce, &err))
                        return fail(&resp, "nonce " + err, out_response_json);
                }
            }
            if (!nonce.empty() && nonce.size() != 12) {
                return fail(&resp, "GCM nonce 必须恰为 12 字节（24 个 hex 字符）",
                            out_response_json);
            }

            std::string cipher_b64 = text->as_string();
            std::string tag_b64;
            if (combined) {
                // combined：base64(nonce || ciphertext || tag)
                std::string blob;
                if (!b64_decode(cipher_b64, &blob, &err))
                    return fail(&resp, err, out_response_json);
                if (blob.size() < 12 + 16) {
                    return fail(&resp,
                                "combined 数据太短（至少 28 字节 = nonce 12 + tag 16）",
                                out_response_json);
                }
                if (nonce.empty()) nonce = blob.substr(0, 12);
                cipher_b64 = b64_encode(blob.substr(12, blob.size() - 28));
                tag_b64 = b64_encode(blob.substr(blob.size() - 16));
            } else if (op == "decrypt") {
                if (const Value* v = req.find("tag"); v && v->is_string() &&
                                                        !v->as_string().empty()) {
                    tag_b64 = v->as_string();
                } else {
                    return fail(&resp, "GCM 解密需要 tag 参数（分离字段模式）或改用 combined",
                                out_response_json);
                }
            }
            if (nonce.empty()) {
                return fail(&resp, "GCM 解密缺少 nonce（iv 参数或 combined 数据头部）",
                            out_response_json);
            }

            std::string cipher, tag;
            if (op == "decrypt") {
                // 解密：text 为 base64 密文
                if (!b64_decode(cipher_b64, &cipher, &err))
                    return fail(&resp, err, out_response_json);
                if (!b64_decode(tag_b64, &tag, &err))
                    return fail(&resp, "tag " + err, out_response_json);
            } else {
                // 加密：text 为明文原始字节（不做编码）
                cipher = text->as_string();
            }

            std::string result, tag_out;
            if (!box::crypto::aes_gcm(op, key_bytes, nonce, aad, cipher, tag, &result,
                                      &tag_out, &err)) {
                resp.set("ok", false);
                resp.set("valid", false);
                resp.set("error", err);
                *out_response_json = box::dup_cstr(resp.dump());
                return *out_response_json ? BOX_OK : BOX_ERR_INTERNAL;
            }
            resp.set("nonce", b64_encode(nonce));
            if (op == "encrypt") {
                resp.set("ciphertext", b64_encode(result));
                resp.set("tag", b64_encode(tag_out));
                // combined 模式额外给出单串便捷形态
                out = combined
                          ? b64_encode(nonce + result + tag_out)
                          : b64_encode(result);
            } else {
                out = result;
                if (combined) resp.set("nonce", b64_encode(nonce));
            }
        } else {
            // cbc / ctr / ecb：iv 16 字节（ecb 不需要）
            std::string iv_bytes;
            if (mode != "ecb") {
                if (const Value* v = req.find("iv"); v && v->is_string() &&
                                                       !v->as_string().empty()) {
                    if (!hex_decode(v->as_string(), &iv_bytes, &err)) {
                        return fail(&resp, "IV " + err, out_response_json);
                    }
                } else if (const Value* e = req.find("_box_entropy");
                           e && e->is_string() && e->as_string().size() >= 32) {
                    if (!hex_decode(e->as_string().substr(16, 32), &iv_bytes, &err)) {
                        return fail(&resp, "IV " + err, out_response_json);
                    }
                } else {
                    return fail(&resp, "raw 格式需要显式 IV（32 个 hex 字符）",
                                out_response_json);
                }
                if (iv_bytes.size() != 16) {
                    return fail(&resp, "IV 必须是 32 个 hex 字符（16 字节）",
                                out_response_json);
                }
            }

            const bool pad = mode != "ctr" && padding == "pkcs7";
            if (op == "encrypt") {
                const std::string data =
                    pad ? box::crypto::pad_pkcs7(text->as_string()) : text->as_string();
                if (pad && data.empty())
                    return fail(&resp, "空明文至少需要一个填充块", out_response_json);
                std::string enc;
                if (!box::crypto::aes_raw("encrypt", mode, key_bytes, iv_bytes, data, &enc,
                                          &err))
                    return fail(&resp, err, out_response_json);
                if (mode != "ecb") resp.set("iv", hex_encode(iv_bytes));
                out = hex_encode(enc);
            } else {
                std::string cipher;
                if (!hex_decode(text->as_string(), &cipher, &err)) {
                    return fail(&resp, "密文 " + err, out_response_json);
                }
                std::string plain;
                if (!box::crypto::aes_raw("decrypt", mode, key_bytes, iv_bytes, cipher,
                                          &plain, &err))
                    return fail(&resp, err, out_response_json);
                if (pad && !box::crypto::unpad_pkcs7(&plain, &err)) {
                    return fail(&resp, err + "（密钥错误或密文损坏）", out_response_json);
                }
                if (mode == "ecb" && padding == "none" && plain.empty())
                    return fail(&resp, "ECB + padding=none 不支持空输入", out_response_json);
                out = plain;
            }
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
        {"name":"mode","type":"string","options":["cbc","ctr","ecb","gcm"],"default":"cbc"},
        {"name":"bits","type":"number","default":128},
        {"name":"padding","type":"string","options":["pkcs7","none"],"default":"pkcs7"},
        {"name":"iv","type":"string","placeholder":"CBC/CTR/GCM 用：16 或 12 字节 hex；ECB 不需要"},
        {"name":"salt","type":"string"},
        {"name":"tag","type":"string","placeholder":"GCM 解密（分离字段）用：16 字节 tag 的 base64"},
        {"name":"aad","type":"string","placeholder":"仅 GCM：附加认证数据"},
        {"name":"combined","type":"bool","default":false,"placeholder":"仅 GCM：text 为 base64(nonce+密文+tag) 单串"}])",
    R"({"type":"json-tree"})",
    &invoke,
    R"({"workspace":"security-lab"})",
};

BOX_REGISTER_MODULE(box_module_aes)

} // namespace

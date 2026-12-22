// security.legacy —— 常见旧算法加解密：DES / 3DES（ECB、CBC，PKCS7）、RC4（流）
// security.sm    —— 国密 SM4（ECB、CBC，PKCS7）
// format=cryptojs（legacy）/ openssl（sm）：口令信封（"Salted__"+盐，EVP_BytesToKey 派生，
//   与 CryptoJS 默认输出 / `openssl enc -md md5` 互通）；format=raw：显式 hex 密钥与 IV，密文用 hex 表示。
// 两个模块共用同一套参数解析与执行逻辑，仅算法集合与信封格式名不同（DEV-30）。
#include "abi/registry.hpp"
#include "box/box.h"
#include "support/crypto.hpp"
#include "support/json.hpp"

#include <cstdint>
#include <string>

namespace {

using box::json::Value;

/* ---- 编码小工具（与 security.aes 同口径，模块本地私有） ---- */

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
    for (char c : in) {
        if (c == '=' || c == '\n' || c == '\r' || c == ' ' || c == '\t') continue;
        compact.push_back(c);
    }
    if (compact.size() % 4 == 1) {
        *err = "Base64 长度非法";
        return false;
    }
    out->clear();
    uint32_t buf = 0;
    int bits = 0;
    for (char c : compact) {
        const int8_t v = rev[uint8_t(c)];
        if (v < 0) {
            *err = "非法 Base64 字符";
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
        *err = "长度必须为偶数";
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
            *err = "包含非法的十六进制字符";
            return false;
        }
        out->push_back(char(hi * 16 + lo));
    }
    return true;
}

/* 算法画像：块长（0 = 流密码）、raw 密钥长度约束、信封类型名 */
struct Algo {
    const char* name;
    const char* label; // 提示文案用的展示名
    size_t block;
    size_t key_min;
    size_t key_max;
    const char* key_hint;
    bool insecure;
};

const Algo k_des = {"des", "DES", 8, 8, 8, "DES 密钥必须是 16 个 hex 字符（8 字节）", true};
const Algo k_3des = {"3des", "3DES", 8, 16, 24,
                     "3DES 密钥必须是 48 个 hex 字符（24 字节）或 32 个（16 字节双密钥）", true};
const Algo k_rc4 = {"rc4", "RC4", 0, 1, 256, "RC4 密钥必须是 2 到 512 个 hex 字符（1 到 256 字节）",
                    true};
const Algo k_sm4 = {"sm4", "SM4", 16, 16, 16, "SM4 密钥必须是 32 个 hex 字符（16 字节）", false};

/* 分组/流运算分发：algo 已确定，op 为 encrypt/decrypt，in 长度已对齐 */
bool run_algo(const Algo& algo, const std::string& op, const std::string& mode,
              const std::string& key, const std::string& iv, const std::string& in,
              std::string* out, std::string* err) {
    if (algo.block == 0) return box::crypto::rc4_raw(key, in, out, err);
    if (algo.block == 8) return box::crypto::des_raw(op, mode, key, iv, in, out, err);
    return box::crypto::sm4_raw(op, mode, key, iv, in, out, err);
}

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

/* 入参名：仅用于错误文案前缀（security.legacy / security.sm） */
int invoke_common(const char* mod, const char* envelope_format, const Algo* const* algos,
                  size_t algo_count, const char* request_json, char** out_response_json) {
    if (!request_json || !out_response_json) {
        box::set_error(std::string(mod) + ": null argument");
        return BOX_ERR_ARGS;
    }
    std::string err;
    Value req = Value::parse(request_json, &err);
    if (!err.empty()) {
        box::set_error(std::string(mod) + ": 请求不是合法 JSON: " + err);
        return BOX_ERR_ARGS;
    }
    const Value* text = req.find("text");
    if (!text || !text->is_string()) {
        box::set_error(std::string(mod) + ": 缺少字符串参数 text");
        return BOX_ERR_ARGS;
    }
    const Value* key = req.find("key");
    if (!key || !key->is_string() || key->as_string().empty()) {
        box::set_error(std::string(mod) + ": 缺少非空字符串参数 key");
        return BOX_ERR_ARGS;
    }
    std::string op = "encrypt";
    if (const Value* v = req.find("op"); v && v->is_string()) op = v->as_string();
    std::string format;
    if (const Value* v = req.find("format"); v && v->is_string()) format = v->as_string();
    std::string mode = "cbc";
    if (const Value* v = req.find("mode"); v && v->is_string()) mode = v->as_string();
    std::string padding = "pkcs7";
    if (const Value* v = req.find("padding"); v && v->is_string()) padding = v->as_string();
    std::string algo_name;
    if (const Value* v = req.find("algo"); v && v->is_string()) algo_name = v->as_string();

    Value resp = Value::object();
    resp.set("ok", true);
    resp.set("op", op);

    // 算法：多算法模块由 algo 指定；单算法模块取唯一项
    const Algo* algo = nullptr;
    if (algo_count > 1) {
        for (size_t i = 0; i < algo_count; i++)
            if (algo_name == algos[i]->name) algo = algos[i];
    } else if (algo_name.empty() || algo_name == algos[0]->name) {
        algo = algos[0];
    }
    if (!algo) {
        std::string names;
        for (size_t i = 0; i < algo_count; i++) names += i ? " / " + std::string(algos[i]->name)
                                                           : std::string(algos[i]->name);
        return fail(&resp, "不支持的算法 '" + algo_name + "'（可选：" + names + "）",
                    out_response_json);
    }
    // 信封格式缺省值：legacy 默认口令信封（与 CryptoJS 习惯一致），sm 默认 raw
    if (format.empty()) format = algo_count > 1 ? envelope_format : "raw";
    resp.set("algo", algo->name);
    resp.set("format", format);

    if (op != "encrypt" && op != "decrypt")
        return fail(&resp, "不支持的操作 '" + op + "'（可选：encrypt / decrypt）",
                    out_response_json);
    if (format != envelope_format && format != "raw")
        return fail(&resp, "不支持的格式 '" + format + "'（可选：" + std::string(envelope_format) +
                              " / raw）",
                    out_response_json);
    if (mode != "cbc" && mode != "ecb")
        return fail(&resp, "不支持的模式 '" + mode + "'（可选：cbc / ecb）",
                    out_response_json);
    if (padding != "pkcs7" && padding != "none")
        return fail(&resp, "padding 必须是 pkcs7 或 none", out_response_json);
    const bool stream = algo->block == 0;
    if (stream && mode == "ecb")
        return fail(&resp, "RC4 是流密码，不支持 ecb 模式", out_response_json);
    if (!stream && format == envelope_format && mode == "ecb")
        return fail(&resp,
                    std::string(envelope_format) + " 信封仅支持 cbc（ecb 请改用 raw 格式）",
                    out_response_json);
    resp.set("mode", mode);
    resp.set("padding", padding);
    if (!stream && mode == "ecb")
        resp.set("ecb_warning",
                 "ECB 模式不隐藏数据模式特征，仅用于教学与互操作，勿用于真实数据保护");
    if (algo->insecure)
        resp.set("warning", std::string(algo->label) + " 已不安全，仅用于兼容历史数据");

    std::string out;
    if (format == envelope_format) {
        // 口令信封：key 即口令
        if (op == "encrypt") {
            std::string salt;
            if (!take_salt(req, &salt, &err)) return fail(&resp, err, out_response_json);
            std::string env;
            if (!box::crypto::legacy_envelope(algo->name, "encrypt", key->as_string(), salt,
                                              text->as_string(), &env, &err))
                return fail(&resp, err, out_response_json);
            resp.set("salt", hex_encode(salt));
            out = b64_encode(env);
        } else {
            std::string env;
            if (!b64_decode(text->as_string(), &env, &err))
                return fail(&resp, err, out_response_json);
            if (!box::crypto::legacy_envelope(algo->name, "decrypt", key->as_string(), "", env,
                                              &out, &err))
                return fail(&resp, err, out_response_json);
        }
    } else {
        // 裸格式：key 是 hex；分组算法 CBC 另需 IV
        std::string key_bytes;
        if (!hex_decode(key->as_string(), &key_bytes, &err))
            return fail(&resp, "密钥 " + err, out_response_json);
        if (key_bytes.size() < algo->key_min || key_bytes.size() > algo->key_max)
            return fail(&resp, algo->key_hint, out_response_json);
        if (algo->block == 8 && key_bytes.size() == 16)
            resp.set("keyVariant", "16 字节密钥按 K1,K2,K1 展开为 3DES（等价 des-ede）");

        std::string iv_bytes;
        if (!stream && mode == "cbc") {
            const size_t iv_hex = algo->block * 2;
            if (const Value* v = req.find("iv"); v && v->is_string() && !v->as_string().empty()) {
                if (!hex_decode(v->as_string(), &iv_bytes, &err))
                    return fail(&resp, "IV " + err, out_response_json);
            } else if (const Value* e = req.find("_box_entropy");
                       e && e->is_string() && e->as_string().size() >= 16 + iv_hex) {
                if (!hex_decode(e->as_string().substr(16, iv_hex), &iv_bytes, &err))
                    return fail(&resp, "IV " + err, out_response_json);
            } else {
                return fail(&resp,
                            "raw 格式 CBC 需要显式 IV（" + std::to_string(iv_hex) + " 个 hex 字符）",
                            out_response_json);
            }
            if (iv_bytes.size() != algo->block)
                return fail(&resp,
                            "IV 必须是 " + std::to_string(algo->block * 2) + " 个 hex 字符（" +
                                std::to_string(algo->block) + " 字节）",
                            out_response_json);
        }

        const bool pad = !stream && padding == "pkcs7";
        if (op == "encrypt") {
            if (text->as_string().empty() && !pad)
                return fail(&resp, "空输入需要 PKCS7 填充（padding=none 不支持空明文）",
                            out_response_json);
            const std::string data = pad ? box::crypto::pad_pkcs7_n(text->as_string(), algo->block)
                                         : text->as_string();
            std::string enc;
            if (!run_algo(*algo, "encrypt", mode, key_bytes, iv_bytes, data, &enc, &err))
                return fail(&resp, err, out_response_json);
            if (!iv_bytes.empty()) resp.set("iv", hex_encode(iv_bytes));
            out = hex_encode(enc);
        } else {
            std::string cipher;
            if (!hex_decode(text->as_string(), &cipher, &err))
                return fail(&resp, "密文 " + err, out_response_json);
            if (cipher.empty())
                return fail(&resp, "密文不能为空", out_response_json);
            std::string plain;
            if (!run_algo(*algo, "decrypt", mode, key_bytes, iv_bytes, cipher, &plain, &err))
                return fail(&resp, err, out_response_json);
            if (pad && !box::crypto::unpad_pkcs7_n(&plain, algo->block, &err))
                return fail(&resp, err + "（密钥错误或密文损坏）", out_response_json);
            out = plain;
        }
    }

    resp.set("text", out);
    *out_response_json = box::dup_cstr(resp.dump());
    return *out_response_json ? BOX_OK : BOX_ERR_INTERNAL;
}

const Algo* const k_legacy_algos[] = {&k_des, &k_3des, &k_rc4};

int invoke_legacy(const char* request_json, char** out_response_json) {
    return invoke_common("security.legacy", "cryptojs", k_legacy_algos, 3, request_json,
                         out_response_json);
}

int invoke_sm(const char* request_json, char** out_response_json) {
    static const Algo* const k_sm_algos[] = {&k_sm4};
    return invoke_common("security.sm", "openssl", k_sm_algos, 1, request_json,
                         out_response_json);
}

static const box::Module box_module_legacy = {
    "security.legacy",
    "security",
    "DES / 3DES / RC4",
    R"([{"name":"text","type":"string","multiline":true,"required":true},
        {"name":"key","type":"string","required":true,"placeholder":"cryptojs=口令；raw=hex 密钥"},
        {"name":"op","type":"string","options":["encrypt","decrypt"],"default":"encrypt"},
        {"name":"algo","type":"string","options":["des","3des","rc4"],"default":"des"},
        {"name":"format","type":"string","options":["cryptojs","raw"],"default":"cryptojs"},
        {"name":"mode","type":"string","options":["cbc","ecb"],"default":"cbc","placeholder":"RC4 忽略"},
        {"name":"padding","type":"string","options":["pkcs7","none"],"default":"pkcs7"},
        {"name":"iv","type":"string","placeholder":"CBC 用：DES/3DES 为 16 个 hex 字符；留空由界面注入熵"},
        {"name":"salt","type":"string","placeholder":"cryptojs 加密用：16 个 hex 字符"}])",
    R"({"type":"json-tree"})",
    &invoke_legacy,
    // 收敛进安全工作台（security-lab「对称加解密」分区）；直链与命令面板仍可达
    R"({"hidden":true,"workspace":"security-lab"})",
};

static const box::Module box_module_sm = {
    "security.sm",
    "security",
    "SM4 加解密",
    R"([{"name":"text","type":"string","multiline":true,"required":true},
        {"name":"key","type":"string","required":true,"placeholder":"raw=hex 密钥；openssl=口令"},
        {"name":"op","type":"string","options":["encrypt","decrypt"],"default":"encrypt"},
        {"name":"format","type":"string","options":["raw","openssl"],"default":"raw"},
        {"name":"mode","type":"string","options":["cbc","ecb"],"default":"cbc"},
        {"name":"padding","type":"string","options":["pkcs7","none"],"default":"pkcs7"},
        {"name":"iv","type":"string","placeholder":"CBC 用：32 个 hex 字符；留空由界面注入熵"},
        {"name":"salt","type":"string","placeholder":"openssl 加密用：16 个 hex 字符"}])",
    R"({"type":"json-tree"})",
    &invoke_sm,
    // 收敛进安全工作台（security-lab「对称加解密」分区）；直链与命令面板仍可达
    R"({"hidden":true,"workspace":"security-lab"})",
};

BOX_REGISTER_MODULE(box_module_legacy)
BOX_REGISTER_MODULE(box_module_sm)

} // namespace

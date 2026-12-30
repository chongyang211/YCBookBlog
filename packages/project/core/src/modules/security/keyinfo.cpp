// security.key.info —— PEM/DER 密钥与证书解析：X.509 / PKCS#1 / PKCS#8 / SPKI / SEC1
// 输出结构化字段 + SHA-256 指纹（对 DER 全文）。未知 OID 原样展示；解析失败报偏移。
#include "abi/registry.hpp"
#include "box/box.h"
#include "support/asn1.hpp"
#include "support/datetime.hpp"
#include "support/hash.hpp"
#include "support/json.hpp"
#include "support/numparse.hpp"

#include <cctype>
#include <cstdint>
#include <ctime>
#include <string>
#include <string_view>

namespace {

using box::asn1::Tlv;
using box::json::Value;

int fail(Value* resp, const std::string& msg, char** out_response_json) {
    resp->set("ok", false);
    resp->set("error", msg);
    *out_response_json = box::dup_cstr(resp->dump());
    return *out_response_json ? BOX_OK : BOX_ERR_INTERNAL;
}

/* AlgorithmIdentifier（SEQUENCE body）→ 算法短名 */
std::string algorithm_name(const std::string& body) {
    Tlv oid;
    if (!box::asn1::read_tlv(body, 0, &oid, nullptr) || oid.tag != 0x06) return "";
    return box::asn1::oid_name(box::asn1::oid_to_dotted(oid.body));
}

/* SPKI SEQUENCE body → 填 algorithm/curve/bits/description */
bool parse_spki(const std::string& body, Value* out, std::string* err) {
    Tlv alg, bits;
    size_t p = 0;
    if (!box::asn1::read_tlv(body, p, &alg, nullptr) || alg.tag != 0x10) {
        *err = "SPKI 结构非法（缺 AlgorithmIdentifier）";
        return false;
    }
    p += alg.header + alg.body.size();
    if (!box::asn1::read_tlv(body, p, &bits, nullptr) || bits.tag != 0x03) {
        *err = "SPKI 结构非法（缺 subjectPublicKey BIT STRING）";
        return false;
    }
    const std::string alg_name = algorithm_name(alg.body);
    std::string desc;
    if (alg_name == "rsaEncryption") {
        // BIT STRING 首字节为未用位数（0），其余是 PKCS#1 RSAPublicKey DER
        Tlv seq;
        const std::string inner = bits.body.substr(1);
        if (!box::asn1::read_tlv(inner, 0, &seq, nullptr) || seq.tag != 0x10) {
            *err = "RSA 公钥结构非法";
            return false;
        }
        std::string n, e;
        if (!box::asn1::rsa_public_params(seq.body, &n, &e, err)) return false;
        while (!n.empty() && uint8_t(n[0]) == 0) n.erase(0, 1); // 去符号前导零
        const int nbits = int(n.size() * 8);
        out->set("bits", nbits);
        desc = "RSA " + std::to_string(nbits) + " 位";
    } else if (alg_name == "ecPublicKey") {
        Tlv oid, param;
        // alg.body = { OID, params }；params 在 OID 之后
        if (box::asn1::read_tlv(alg.body, 0, &oid, nullptr) && oid.tag == 0x06 &&
            box::asn1::read_tlv(alg.body, oid.header + oid.body.size(), &param,
                                nullptr)) {
            if (param.tag == 0x06) {
                const std::string curve =
                    box::asn1::oid_name(box::asn1::oid_to_dotted(param.body));
                out->set("curve", curve);
                desc = "EC " + curve;
            } else if (param.tag == 0x10) {
                desc = "EC（显式参数曲线）";
            } else {
                desc = "EC";
            }
        }
    } else if (alg_name == "Ed25519") {
        out->set("bits", 256);
        desc = "Ed25519";
    } else {
        desc = alg_name.empty() ? "未知算法" : alg_name;
    }
    out->set("algorithm", alg_name.empty() ? "未知" : alg_name);
    out->set("description", desc);
    return true;
}

/* PKCS#1 RSAPrivateKey body → RSA 位数（body 结构：{version, n, e, d, …}） */
bool parse_pkcs1_rsa(const std::string& body, Value* out, std::string* err) {
    Tlv ver, n;
    size_t p = 0;
    if (!box::asn1::read_tlv(body, p, &ver, nullptr) || ver.tag != 0x02) {
        *err = "RSA 私钥结构非法（缺 version）";
        return false;
    }
    p += ver.header + ver.body.size();
    if (!box::asn1::read_tlv(body, p, &n, nullptr) || n.tag != 0x02) {
        *err = "RSA 私钥结构非法（缺 modulus）";
        return false;
    }
    std::string modulus = n.body;
    while (!modulus.empty() && uint8_t(modulus[0]) == 0) modulus.erase(0, 1);
    const int bits = int(modulus.size() * 8);
    out->set("algorithm", "rsaEncryption");
    out->set("bits", bits);
    out->set("description", "RSA " + std::to_string(bits) + " 位");
    return true;
}

/* SEC1 ECPrivateKey body → 曲线/位数 */
bool parse_sec1_ec(const std::string& body, Value* out, std::string* err) {
    Tlv ver, priv;
    size_t p = 0;
    if (!box::asn1::read_tlv(body, p, &ver, nullptr) || ver.tag != 0x02) {
        *err = "EC 私钥结构非法（缺 version）";
        return false;
    }
    p += ver.header + ver.body.size();
    if (!box::asn1::read_tlv(body, p, &priv, nullptr) || priv.tag != 0x04) {
        *err = "EC 私钥结构非法（缺 privateKey）";
        return false;
    }
    p += priv.header + priv.body.size();
    std::string curve;
    Tlv ctx;
    if (box::asn1::read_tlv(body, p, &ctx, nullptr) && ctx.cls == 2 && ctx.tag == 0) {
        // [0] EXPLICIT { OID curve }
        Tlv oid;
        if (box::asn1::read_tlv(ctx.body, 0, &oid, nullptr) && oid.tag == 0x06) {
            curve = box::asn1::oid_name(box::asn1::oid_to_dotted(oid.body));
        }
    }
    out->set("algorithm", "ecPublicKey");
    if (!curve.empty()) {
        out->set("curve", curve);
        out->set("bits", int(priv.body.size() * 8));
    }
    out->set("description",
             "EC" + (curve.empty() ? "" : " " + curve) + " " +
                 std::to_string(priv.body.size() * 8) + " 位");
    return true;
}

/* "YYYY-MM-DD HH:MM:SSZ" → epoch 秒（UTC 口径）。
 * 纯算术换算（不依赖 timegm：Windows 无此函数），任一字段缺失/非数字返回 0。 */
time_t utc_to_epoch(const std::string& iso) {
    if (iso.size() < 19) return 0;
    const auto field = [&](size_t pos, size_t n) -> long long {
        long long v = 0;
        return box::numparse::parse_int(std::string_view(iso).substr(pos, n), &v) ? v : -1;
    };
    const long long y = field(0, 4), mo = field(5, 2), d = field(8, 2);
    const long long h = field(11, 2), mi = field(14, 2), s = field(17, 2);
    if (y < 0 || mo < 1 || mo > 12 || d < 1 || d > 31 || h < 0 || h > 23 || mi < 0 || mi > 59 ||
        s < 0 || s > 60)
        return 0;
    return time_t(box::datetime::civil_to_epoch(y, unsigned(mo), unsigned(d), unsigned(h),
                                                 unsigned(mi), unsigned(s)));
}

/* SAN 扩展值（OCTET STRING 内的 SEQUENCE OF GeneralName）→ 字符串数组 */
bool parse_sans(const std::string& ext_value, Value* out, std::string* err) {
    Tlv seq;
    if (!box::asn1::read_tlv(ext_value, 0, &seq, nullptr) || seq.tag != 0x10) {
        *err = "SAN 扩展结构非法";
        return false;
    }
    Value arr = Value::array();
    size_t off = 0;
    while (off < seq.body.size()) {
        Tlv gn;
        if (!box::asn1::read_tlv(seq.body, off, &gn, nullptr)) break;
        off += gn.header + gn.body.size();
        if (gn.cls != 2) continue;
        std::string item;
        if (gn.tag == 2) {
            item = "dns:" + gn.body;
        } else if (gn.tag == 1) {
            item = "email:" + gn.body;
        } else if (gn.tag == 6) {
            item = "uri:" + gn.body;
        } else if (gn.tag == 7) {
            if (gn.body.size() == 4) {
                item = "ip:" + std::to_string(uint8_t(gn.body[0])) + "." +
                       std::to_string(uint8_t(gn.body[1])) + "." +
                       std::to_string(uint8_t(gn.body[2])) + "." +
                       std::to_string(uint8_t(gn.body[3]));
            } else {
                item = "ip:" +
                       box::hash::to_hex(reinterpret_cast<const uint8_t*>(gn.body.data()),
                                         gn.body.size());
            }
        } else {
            continue; // otherName/x400/ediName/registeredID 不展开
        }
        arr.push(Value(item));
    }
    *out = arr;
    return true;
}

/* X.509 证书解析。der 为 Certificate DER 全文；指纹在调用方统一计算。 */
bool parse_x509(const std::string& der, Value* resp, std::string* err) {
    Tlv cert, tbs;
    if (!box::asn1::read_tlv(der, 0, &cert, err) || cert.tag != 0x10) {
        if (err->empty()) *err = "X.509 结构非法（顶层不是 SEQUENCE）";
        return false;
    }
    if (!box::asn1::read_tlv(cert.body, 0, &tbs, err) || tbs.tag != 0x10) {
        if (err->empty()) *err = "X.509 结构非法（缺 tbsCertificate）";
        return false;
    }

    size_t p = 0;
    int version = 1;
    Tlv t;
    if (box::asn1::read_tlv(tbs.body, p, &t, nullptr) && t.cls == 2 && t.tag == 0) {
        Tlv vint;
        if (box::asn1::read_tlv(t.body, 0, &vint, nullptr) && vint.tag == 0x02 &&
            !vint.body.empty()) {
            version = int(uint8_t(vint.body[0])) + 1;
        }
        p += t.header + t.body.size();
    }
    resp->set("version", version);

    if (!box::asn1::read_tlv(tbs.body, p, &t, nullptr) || t.tag != 0x02) {
        *err = "X.509 结构非法（缺 serialNumber）";
        return false;
    }
    resp->set("serialNumber",
              box::hash::to_hex(reinterpret_cast<const uint8_t*>(t.body.data()),
                                t.body.size()));
    resp->set("serialNumberDec", box::asn1::integer_to_dec(t.body));
    p += t.header + t.body.size();

    if (!box::asn1::read_tlv(tbs.body, p, &t, nullptr) || t.tag != 0x10) {
        *err = "X.509 结构非法（缺 signature AlgorithmIdentifier）";
        return false;
    }
    resp->set("signatureAlgorithm", algorithm_name(t.body));
    p += t.header + t.body.size();

    if (!box::asn1::read_tlv(tbs.body, p, &t, nullptr) || t.tag != 0x10) {
        *err = "X.509 结构非法（缺 issuer）";
        return false;
    }
    resp->set("issuer", box::asn1::decode_name(t.body));
    p += t.header + t.body.size();

    if (!box::asn1::read_tlv(tbs.body, p, &t, nullptr) || t.tag != 0x10) {
        *err = "X.509 结构非法（缺 validity）";
        return false;
    }
    const size_t vp = p;
    p += t.header + t.body.size();

    if (!box::asn1::read_tlv(tbs.body, p, &t, nullptr) || t.tag != 0x10) {
        *err = "X.509 结构非法（缺 subject）";
        return false;
    }
    resp->set("subject", box::asn1::decode_name(t.body));
    p += t.header + t.body.size();

    if (!box::asn1::read_tlv(tbs.body, p, &t, nullptr) || t.tag != 0x10) {
        *err = "X.509 结构非法（缺 subjectPublicKeyInfo）";
        return false;
    }
    Value pk = Value::object();
    if (!parse_spki(t.body, &pk, err)) return false;
    resp->set("public_key", pk);
    resp->set("publicKey", pk.find("description") ? pk.find("description")->as_string()
                                                  : "");
    p += t.header + t.body.size();

    // validity 时间（在 subject 之后解析，避免中断字段收集顺序）
    Tlv t1, t2;
    std::string tf, tt;
    if (!box::asn1::read_tlv(tbs.body, vp, &t, nullptr) || t.tag != 0x10 ||
        !box::asn1::read_tlv(t.body, 0, &t1, nullptr) ||
        !box::asn1::read_tlv(t.body, t1.header + t1.body.size(), &t2, nullptr) ||
        !box::asn1::decode_time(t1, &tf, err) ||
        !box::asn1::decode_time(t2, &tt, err)) {
        *err = err->empty() ? "X.509 时间解析失败" : *err;
        return false;
    }
    const std::string from = tf.substr(0, 10) + "T" + tf.substr(11);
    const std::string to = tt.substr(0, 10) + "T" + tt.substr(11);
    resp->set("validFrom", from);
    resp->set("validTo", to);
    resp->set("expired", utc_to_epoch(to) < time(nullptr));

    // 扩展：[3] EXPLICIT SEQUENCE OF Extension
    while (p < tbs.body.size()) {
        Tlv exts;
        if (!box::asn1::read_tlv(tbs.body, p, &exts, nullptr)) break;
        p += exts.header + exts.body.size();
        if (!(exts.cls == 2 && exts.tag == 3)) continue;
        Tlv seq;
        if (!box::asn1::read_tlv(exts.body, 0, &seq, nullptr) || seq.tag != 0x10) continue;
        size_t off = 0;
        while (off < seq.body.size()) {
            Tlv ext;
            if (!box::asn1::read_tlv(seq.body, off, &ext, nullptr)) break;
            off += ext.header + ext.body.size();
            // Extension ::= SEQUENCE { OID, critical?, OCTET STRING }
            Tlv oid;
            size_t ep = 0;
            if (!box::asn1::read_tlv(ext.body, ep, &oid, nullptr) || oid.tag != 0x06)
                continue;
            ep += oid.header + oid.body.size();
            Tlv val;
            if (!box::asn1::read_tlv(ext.body, ep, &val, nullptr) || val.tag != 0x04)
                continue;
            const std::string dotted = box::asn1::oid_to_dotted(oid.body);
            if (dotted == "2.5.29.17") { // subjectAltName
                Value sans = Value::array();
                std::string serr;
                if (parse_sans(val.body, &sans, &serr)) {
                    resp->set("san", sans);
                }
            }
        }
    }
    return true;
}

/* 无 PEM 标签（裸 hex DER）时的结构嗅探 */
std::string sniff_kind(const std::string& der) {
    Tlv outer, first;
    if (!box::asn1::read_tlv(der, 0, &outer, nullptr) || outer.tag != 0x10) return "";
    if (!box::asn1::read_tlv(outer.body, 0, &first, nullptr)) return "";
    if (first.cls == 2 && first.tag == 0) return "x509";
    if (first.cls == 2 && first.tag == 3) return "x509"; // 无版本字段极罕见
    if (first.tag == 0x10) return "spki";
    if (first.tag == 0x02) {
        Tlv second;
        if (box::asn1::read_tlv(outer.body, first.header + first.body.size(), &second,
                                nullptr)) {
            if (second.tag == 0x02) return "pkcs1"; // version, n → RSA
            if (second.tag == 0x04) return "sec1";  // version, OCTET → EC
        }
        return "pkcs1";
    }
    return "";
}

int invoke(const char* request_json, char** out_response_json) {
    if (!request_json || !out_response_json) {
        box::set_error("security.key.info: null argument");
        return BOX_ERR_ARGS;
    }
    std::string err;
    Value req = Value::parse(request_json, &err);
    if (!err.empty()) {
        box::set_error("security.key.info: 请求不是合法 JSON: " + err);
        return BOX_ERR_ARGS;
    }
    const Value* text = req.find("text");
    if (!text || !text->is_string() || text->as_string().empty()) {
        box::set_error("security.key.info: 缺少非空字符串参数 text");
        return BOX_ERR_ARGS;
    }

    Value resp = Value::object();
    resp.set("ok", true);
    const std::string input = text->as_string();
    std::string der, label;

    if (input.find("-----BEGIN") != std::string::npos) {
        if (!box::asn1::pem_to_der(input, &label, &der, &err)) {
            return fail(&resp, err, out_response_json);
        }
    } else {
        // 裸 hex DER（容忍空白）
        std::string hex;
        for (char c : input) {
            if (std::isspace(static_cast<unsigned char>(c))) continue;
            hex.push_back(c);
        }
        const auto hv = [](char c, bool* ok) -> int {
            if (c >= '0' && c <= '9') return c - '0';
            if (c >= 'a' && c <= 'f') return c - 'a' + 10;
            if (c >= 'A' && c <= 'F') return c - 'A' + 10;
            *ok = false;
            return 0;
        };
        bool ok = true;
        if (hex.size() % 2 != 0) ok = false;
        for (size_t i = 0; ok && i < hex.size(); i += 2) {
            const int hi = hv(hex[i], &ok);
            const int lo = ok ? hv(hex[i + 1], &ok) : 0;
            der.push_back(char(hi * 16 + lo));
        }
        if (!ok) {
            return fail(&resp,
                        "输入既不是 PEM（缺 -----BEGIN 头）也不是合法 hex DER",
                        out_response_json);
        }
        label = sniff_kind(der);
        if (label.empty()) {
            return fail(&resp, "无法识别 DER 结构（不是 X.509/SPKI/PKCS#1/SEC1）",
                        out_response_json);
        }
    }

    if (label == "CERTIFICATE") {
        resp.set("kind", "x509");
        if (!parse_x509(der, &resp, &err)) return fail(&resp, err, out_response_json);
    } else if (label == "PUBLIC KEY" || label == "spki") {
        resp.set("kind", "spki");
        Tlv outer;
        if (!box::asn1::read_tlv(der, 0, &outer, &err) || outer.tag != 0x10) {
            return fail(&resp, "SPKI 结构非法", out_response_json);
        }
        Value pk = Value::object();
        if (!parse_spki(outer.body, &pk, &err)) return fail(&resp, err, out_response_json);
        resp.set("public_key", pk);
        resp.set("publicKey",
                 pk.find("description") ? pk.find("description")->as_string() : "");
    } else if (label == "RSA PRIVATE KEY") {
        resp.set("kind", "pkcs1");
        Tlv outer;
        if (!box::asn1::read_tlv(der, 0, &outer, &err) || outer.tag != 0x10) {
            return fail(&resp, "PKCS#1 结构非法", out_response_json);
        }
        if (!parse_pkcs1_rsa(outer.body, &resp, &err))
            return fail(&resp, err, out_response_json);
    } else if (label == "EC PRIVATE KEY") {
        resp.set("kind", "sec1");
        Tlv outer;
        if (!box::asn1::read_tlv(der, 0, &outer, &err) || outer.tag != 0x10) {
            return fail(&resp, "SEC1 结构非法", out_response_json);
        }
        if (!parse_sec1_ec(outer.body, &resp, &err))
            return fail(&resp, err, out_response_json);
    } else if (label == "PRIVATE KEY" || label == "pkcs8") {
        resp.set("kind", "pkcs8");
        Tlv outer, ver, alg, priv;
        size_t p = 0;
        if (!box::asn1::read_tlv(der, 0, &outer, &err) || outer.tag != 0x10 ||
            !box::asn1::read_tlv(outer.body, p, &ver, nullptr) || ver.tag != 0x02) {
            return fail(&resp, "PKCS#8 结构非法（缺 version）", out_response_json);
        }
        p += ver.header + ver.body.size();
        if (!box::asn1::read_tlv(outer.body, p, &alg, nullptr) || alg.tag != 0x10) {
            return fail(&resp, "PKCS#8 结构非法（缺 AlgorithmIdentifier）",
                        out_response_json);
        }
        p += alg.header + alg.body.size();
        if (!box::asn1::read_tlv(outer.body, p, &priv, nullptr) || priv.tag != 0x04) {
            return fail(&resp, "PKCS#8 结构非法（缺 privateKey）", out_response_json);
        }
        const std::string alg_name = algorithm_name(alg.body);
        resp.set("algorithm", alg_name.empty() ? "未知" : alg_name);
        if (alg_name == "rsaEncryption") {
            Tlv inner;
            if (!box::asn1::read_tlv(priv.body, 0, &inner, nullptr) ||
                inner.tag != 0x10) {
                return fail(&resp, "PKCS#8 内层 RSA 私钥结构非法", out_response_json);
            }
            if (!parse_pkcs1_rsa(inner.body, &resp, &err))
                return fail(&resp, err, out_response_json);
        } else if (alg_name == "ecPublicKey") {
            Tlv inner;
            if (!box::asn1::read_tlv(priv.body, 0, &inner, nullptr) ||
                inner.tag != 0x10) {
                return fail(&resp, "PKCS#8 内层 EC 私钥结构非法", out_response_json);
            }
            if (!parse_sec1_ec(inner.body, &resp, &err))
                return fail(&resp, err, out_response_json);
            // 内层 SEC1 无 [0] 曲线参数时，从 PKCS#8 AlgorithmIdentifier 取
            if (!resp.find("curve")) {
                Tlv oid, param;
                if (box::asn1::read_tlv(alg.body, 0, &oid, nullptr) && oid.tag == 0x06 &&
                    box::asn1::read_tlv(alg.body, oid.header + oid.body.size(), &param,
                                        nullptr) &&
                    param.tag == 0x06) {
                    const std::string curve =
                        box::asn1::oid_name(box::asn1::oid_to_dotted(param.body));
                    resp.set("curve", curve);
                    resp.set("description",
                             "EC " + curve + " " +
                                 std::to_string(
                                     resp.find("bits") ? int(resp.find("bits")->as_number())
                                                       : 0) +
                                 " 位");
                }
            }
        } else if (alg_name.empty()) {
            return fail(&resp, "PKCS#8 AlgorithmIdentifier 无法解析", out_response_json);
        } else {
            resp.set("description", alg_name);
        }
    } else if (label == "ENCRYPTED PRIVATE KEY") {
        return fail(&resp, "加密的 PKCS#8（EncryptedPrivateKeyInfo）不支持解析",
                    out_response_json);
    } else if (label == "CERTIFICATE REQUEST" || label == "CRL" || label == "NEW CERTIFICATE REQUEST") {
        return fail(&resp, "暂不支持解析 '" + label + "' 类型（仅支持证书与密钥）",
                    out_response_json);
    } else {
        return fail(&resp, "无法识别 PEM 标签 '" + label + "'", out_response_json);
    }

    resp.set("fingerprint",
             box::hash::sha256_hex(der)); // 指纹 = SHA-256(DER) 小写 hex
    *out_response_json = box::dup_cstr(resp.dump());
    return *out_response_json ? BOX_OK : BOX_ERR_INTERNAL;
}

static const box::Module box_module_keyinfo = {
    "security.key.info",
    "security",
    "密钥/证书解析",
    R"([{"name":"text","type":"string","multiline":true,"required":true,"placeholder":"PEM（证书/私钥/公钥）或 hex DER"}])",
    R"({"type":"cert"})",
    &invoke,
    // 收敛进安全工作台（security-lab「密钥/证书」分区）
    R"({"hidden":true})",
};

BOX_REGISTER_MODULE(box_module_keyinfo)

} // namespace

#include "support/asn1.hpp"

#include <cctype>
#include <vector>

namespace box::asn1 {
namespace {

/* 宽松 Base64 解码（容忍换行/空白）；失败置 err */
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

std::string trim(const std::string& s) {
    size_t b = s.find_first_not_of(" \t\r\n");
    if (b == std::string::npos) return "";
    size_t e = s.find_last_not_of(" \t\r\n");
    return s.substr(b, e - b + 1);
}

} // namespace

bool read_tlv(const std::string& der, size_t off, Tlv* out, std::string* err) {
    if (off >= der.size()) {
        if (err) *err = "DER 越界（偏移 " + std::to_string(off) + "）";
        return false;
    }
    const uint8_t id = uint8_t(der[off]);
    out->cls = id >> 6;
    out->tag = id & 0x1F;
    out->header = 1;
    if (out->tag == 0x1F) {
        if (err) *err = "不支持多字节 DER tag（偏移 " + std::to_string(off) + "）";
        return false;
    }
    size_t p = off + 1;
    if (p >= der.size()) {
        if (err) *err = "DER 长度字段缺失（偏移 " + std::to_string(off) + "）";
        return false;
    }
    const uint8_t lb = uint8_t(der[p]);
    size_t len = 0;
    if (lb < 0x80) {
        len = lb;
        p += 1;
    } else if (lb == 0x80) {
        if (err) *err = "不支持 DER 不定长（偏移 " + std::to_string(off) + "）";
        return false;
    } else {
        const size_t n = lb & 0x7F;
        if (n > 4 || p + n >= der.size()) {
            if (err) *err = "DER 长度字段非法（偏移 " + std::to_string(off + 1) + "）";
            return false;
        }
        p += 1;
        for (size_t i = 0; i < n; i++) len = (len << 8) | uint8_t(der[p + i]);
        p += n;
    }
    out->header = p - off;
    if (p + len > der.size()) {
        if (err) *err = "DER 内容越界（偏移 " + std::to_string(off) + "，声明长度 " +
                        std::to_string(len) + "）";
        return false;
    }
    out->body = der.substr(p, len);
    return true;
}

bool pem_to_der(const std::string& pem, std::string* label, std::string* der,
                std::string* err) {
    const std::string begin = "-----BEGIN ";
    const size_t b = pem.find(begin);
    if (b == std::string::npos) {
        if (err) *err = "找不到 PEM 头（-----BEGIN …-----）";
        return false;
    }
    const size_t lstart = b + begin.size();
    const size_t lend = pem.find("-----", lstart);
    if (lend == std::string::npos) {
        if (err) *err = "PEM 头不完整";
        return false;
    }
    if (label) *label = trim(pem.substr(lstart, lend - lstart));
    const std::string end_tag = "-----END " + pem.substr(lstart, lend - lstart) + "-----";
    const size_t e = pem.find(end_tag, lend);
    if (e == std::string::npos) {
        if (err) *err = "找不到 PEM 尾（" + end_tag + "）";
        return false;
    }
    const std::string b64 = pem.substr(lend + 5, e - lend - 5);
    if (!b64_decode(b64, der, err)) {
        if (err && !err->empty()) *err = "PEM 内 base64 解码失败：" + *err;
        return false;
    }
    return true;
}

std::string oid_to_dotted(const std::string& body) {
    if (body.empty()) return "";
    size_t i = 0;
    const uint8_t first = uint8_t(body[0]);
    std::string out = std::to_string(first / 40) + "." + std::to_string(first % 40);
    uint32_t acc = 0;
    for (i = 1; i < body.size(); i++) {
        const uint8_t b = uint8_t(body[i]);
        acc = (acc << 7) | (b & 0x7F);
        if (!(b & 0x80)) {
            out += "." + std::to_string(acc);
            acc = 0;
        }
    }
    return out;
}

std::string oid_name(const std::string& dotted) {
    static const struct { const char* oid; const char* name; } k_tab[] = {
        {"1.2.840.113549.1.1.1", "rsaEncryption"},
        {"1.2.840.113549.1.1.4", "md5WithRSAEncryption"},
        {"1.2.840.113549.1.1.5", "sha1WithRSAEncryption"},
        {"1.2.840.113549.1.1.10", "rsassaPss"},
        {"1.2.840.113549.1.1.11", "sha256WithRSAEncryption"},
        {"1.2.840.113549.1.1.12", "sha384WithRSAEncryption"},
        {"1.2.840.113549.1.1.13", "sha512WithRSAEncryption"},
        {"1.2.840.113549.1.7.1", "pkcs7-data"},
        {"1.2.840.113549.2.5", "md5"},
        {"1.3.14.3.2.26", "sha1"},
        {"2.16.840.1.101.3.4.2.1", "sha256"},
        {"2.16.840.1.101.3.4.2.2", "sha384"},
        {"2.16.840.1.101.3.4.2.3", "sha512"},
        {"1.2.840.10040.4.1", "dsa"},
        {"1.2.840.10045.2.1", "ecPublicKey"},
        {"1.2.840.10045.3.1.7", "prime256v1"},
        {"1.3.132.0.34", "secp384r1"},
        {"1.3.132.0.35", "secp521r1"},
        {"1.3.101.112", "Ed25519"},
        {"1.3.101.113", "Ed448"},
        {"2.5.4.3", "CN"},
        {"2.5.4.5", "serialNumber"},
        {"2.5.4.6", "C"},
        {"2.5.4.7", "L"},
        {"2.5.4.8", "ST"},
        {"2.5.4.9", "street"},
        {"2.5.4.10", "O"},
        {"2.5.4.11", "OU"},
        {"2.5.4.12", "title"},
        {"2.5.4.42", "GN"},
        {"2.5.4.43", "initials"},
        {"2.5.4.46", "dnQualifier"},
        {"2.5.4.65", "pseudonym"},
        {"1.2.840.113549.1.9.1", "emailAddress"},
        {"0.9.2342.19200300.100.1.25", "DC"},
        {"0.9.2342.19200300.100.1.1", "UID"},
        {"2.5.29.15", "keyUsage"},
        {"2.5.29.17", "subjectAltName"},
        {"2.5.29.19", "basicConstraints"},
        {"2.5.29.31", "cRLDistributionPoints"},
        {"2.5.29.32", "certificatePolicies"},
        {"2.5.29.35", "authorityKeyIdentifier"},
        {"2.5.29.37", "extKeyUsage"},
        {"2.5.29.14", "subjectKeyIdentifier"},
        {"1.3.6.1.5.5.7.1.1", "authorityInfoAccess"},
        {"1.3.6.1.5.5.7.1.24", "tlsFeature"},
        {"1.3.6.1.4.1.11129.2.4.2", "signedCertificateTimestampList"},
    };
    for (const auto& e : k_tab) {
        if (dotted == e.oid) return e.name;
    }
    return dotted;
}

std::string integer_to_dec(const std::string& body) {
    // DER INTEGER：去掉开头的 0x00（正数符号字节），剩余按大端无符号解读
    std::string bytes = body;
    size_t start = 0;
    while (start < bytes.size() && uint8_t(bytes[start]) == 0) start++;
    if (start == bytes.size()) return "0";
    bytes = bytes.substr(start);
    std::vector<uint8_t> digits{0}; // 十进制位，低到高
    for (unsigned char c : bytes) {
        uint32_t carry = c;
        for (auto& d : digits) {
            const uint32_t v = d * 256 + carry;
            d = uint8_t(v % 10);
            carry = v / 10;
        }
        while (carry) {
            digits.push_back(uint8_t(carry % 10));
            carry /= 10;
        }
    }
    std::string out;
    for (auto it = digits.rbegin(); it != digits.rend(); ++it) out.push_back(char('0' + *it));
    return out;
}

std::string decode_name(const std::string& body) {
    // body = SEQUENCE OF (SET OF (SEQUENCE {OID, value})) 的内容
    std::string out;
    size_t off = 0;
    bool first_rdn = true;
    while (off < body.size()) {
        Tlv set;
        if (!read_tlv(body, off, &set, nullptr)) break;
        off += set.header + set.body.size();
        if (!first_rdn) out += ", ";
        first_rdn = false;
        std::string rdn;
        size_t soff = 0;
        bool first_attr = true;
        while (soff < set.body.size()) {
            Tlv seq;
            if (!read_tlv(set.body, soff, &seq, nullptr)) break;
            soff += seq.header + seq.body.size();
            // seq.body = SEQUENCE { OID, value }（RDN SET 内可能是嵌套 SEQUENCE）
            Tlv oid;
            size_t p = 0;
            if (!read_tlv(seq.body, p, &oid, nullptr) ||
                (oid.tag != 0x06)) {
                continue;
            }
            p += oid.header + oid.body.size();
            Tlv val;
            if (!read_tlv(seq.body, p, &val, nullptr)) continue;
            const std::string dotted = oid_to_dotted(oid.body);
            std::string text = val.body;
            if (val.tag == 0x1E) { // BMPString：UCS-2BE → UTF-8
                text.clear();
                for (size_t i = 0; i + 1 < val.body.size(); i += 2) {
                    const uint32_t cp =
                        (uint8_t(val.body[i]) << 8) | uint8_t(val.body[i + 1]);
                    if (cp < 0x80) {
                        text.push_back(char(cp));
                    } else if (cp < 0x800) {
                        text.push_back(char(0xC0 | (cp >> 6)));
                        text.push_back(char(0x80 | (cp & 0x3F)));
                    } else {
                        text.push_back(char(0xE0 | (cp >> 12)));
                        text.push_back(char(0x80 | ((cp >> 6) & 0x3F)));
                        text.push_back(char(0x80 | (cp & 0x3F)));
                    }
                }
            }
            if (!first_attr) rdn += "+";
            first_attr = false;
            rdn += oid_name(dotted) + "=" + text;
        }
        if (!rdn.empty()) out += rdn;
    }
    return out;
}

bool decode_time(const Tlv& t, std::string* out, std::string* err) {
    // 仅接受 Z 结尾的 UTC 口径
    const std::string& s = t.body;
    std::string digits;
    for (char c : s) {
        if (c >= '0' && c <= '9') digits.push_back(c);
    }
    if (t.tag == 0x17 && digits.size() >= 12) {
        // UTCTime YYMMDDHHMMSS：yy >= 50 → 19xx，否则 20xx
        const int yy = (digits[0] - '0') * 10 + (digits[1] - '0');
        const std::string year = yy >= 50 ? "19" + digits.substr(0, 2)
                                          : "20" + digits.substr(0, 2);
        *out = year + "-" + digits.substr(2, 2) + "-" + digits.substr(4, 2) + " " +
               digits.substr(6, 2) + ":" + digits.substr(8, 2) + ":" + digits.substr(10, 2) +
               "Z";
        return true;
    }
    if (t.tag == 0x18 && digits.size() >= 14) {
        *out = digits.substr(0, 4) + "-" + digits.substr(4, 2) + "-" + digits.substr(6, 2) +
               " " + digits.substr(8, 2) + ":" + digits.substr(10, 2) + ":" +
               digits.substr(12, 2) + "Z";
        return true;
    }
    if (err) *err = "无法解析证书时间（tag " + std::to_string(t.tag) + "）";
    return false;
}

bool rsa_public_params(const std::string& pkcs1_body, std::string* n, std::string* e,
                       std::string* err) {
    Tlv n_tlv;
    size_t p = 0;
    if (!read_tlv(pkcs1_body, p, &n_tlv, nullptr) || n_tlv.tag != 0x02) {
        if (err) *err = "RSA 公钥结构非法（缺 modulus）";
        return false;
    }
    p += n_tlv.header + n_tlv.body.size();
    Tlv e_tlv;
    if (!read_tlv(pkcs1_body, p, &e_tlv, nullptr) || e_tlv.tag != 0x02) {
        if (err) *err = "RSA 公钥结构非法（缺 exponent）";
        return false;
    }
    *n = n_tlv.body;
    *e = e_tlv.body;
    return true;
}

} // namespace box::asn1

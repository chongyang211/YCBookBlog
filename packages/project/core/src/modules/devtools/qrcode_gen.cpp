// devtools.qrcode —— 二维码：生成（Nayuki QR-Code-generator）+ 内容模板拼装 + 识别结果解析
// op=gen（默认）：text/ecc/version → 矩阵；op=template：type+fields → payload 文本；
// op=parse：payload 文本 → {kind, fields, label}（与 template 互逆，供识别结果结构化）
#include "abi/registry.hpp"
#include "box/box.h"
#include "support/json.hpp"
#include "third_party/qrcodegen/qrcodegen.hpp"

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

namespace {

using box::json::Value;
using qrcodegen::QrCode;

/* ---- 业务失败响应（与 codec/hash 同款：ok=false + error，返回 BOX_OK） ---- */

int fail(Value* resp, const std::string& msg, char** out_response_json) {
    resp->set("ok", false);
    resp->set("error", msg);
    *out_response_json = box::dup_cstr(resp->dump());
    return *out_response_json ? BOX_OK : BOX_ERR_INTERNAL;
}

/* ---- 转义：WiFi/MeCARD 值中 \ ; , : " 前加 \ ---- */

std::string escape_wifi(const std::string& v) {
    std::string out;
    out.reserve(v.size());
    for (char c : v) {
        if (c == '\\' || c == ';' || c == ',' || c == ':' || c == '"') out.push_back('\\');
        out.push_back(c);
    }
    return out;
}

// 去转义：删除值中的转义反斜杠（与 escape_wifi 互逆）
std::string unescape_wifi(const std::string& v) {
    std::string out;
    out.reserve(v.size());
    for (size_t i = 0; i < v.size(); i++) {
        if (v[i] == '\\' && i + 1 < v.size()) i++;
        out.push_back(v[i]);
    }
    return out;
}

/* ---- 转义：vCard 3.0 值中换行/;/,  ---- */

std::string escape_vcard(const std::string& v) {
    std::string out;
    out.reserve(v.size());
    for (char c : v) {
        if (c == '\n') out += "\\n";
        else if (c == ';') out += "\\;";
        else if (c == ',') out += "\\,";
        else if (c == '\\') out += "\\\\";
        else out.push_back(c);
    }
    return out;
}

/* ---- mailto query 的 percent-encode（UTF-8，保留 unreserved 与少量安全字符） ---- */

std::string percent_encode(const std::string& v) {
    static const char* k_hex = "0123456789ABCDEF";
    std::string out;
    out.reserve(v.size() * 3);
    for (char c : v) {
        const uint8_t b = uint8_t(c);
        if ((b >= 'A' && b <= 'Z') || (b >= 'a' && b <= 'z') || (b >= '0' && b <= '9') ||
            b == '-' || b == '_' || b == '.' || b == '~') {
            out.push_back(c);
        } else {
            out.push_back('%');
            out.push_back(k_hex[b >> 4]);
            out.push_back(k_hex[b & 15]);
        }
    }
    return out;
}

std::string percent_decode(const std::string& v) {
    auto hex = [](char c) -> int {
        if (c >= '0' && c <= '9') return c - '0';
        if (c >= 'a' && c <= 'f') return c - 'a' + 10;
        if (c >= 'A' && c <= 'F') return c - 'A' + 10;
        return -1;
    };
    std::string out;
    out.reserve(v.size());
    for (size_t i = 0; i < v.size(); i++) {
        if (v[i] == '%' && i + 2 < v.size() && hex(v[i + 1]) >= 0 && hex(v[i + 2]) >= 0) {
            out.push_back(char(hex(v[i + 1]) * 16 + hex(v[i + 2])));
            i += 2;
        } else {
            out.push_back(v[i]);
        }
    }
    return out;
}

/* ---- fields 取值：string 原样，number 转最短往返文本 ---- */

std::string fmt_double(double d) {
    char buf[40];
    for (int prec = 1; prec <= 17; prec++) {
        std::snprintf(buf, sizeof buf, "%.*g", prec, d);
        if (std::strtod(buf, nullptr) == d) return buf;
    }
    return buf;
}

std::string field_str(const Value& fields, const char* key, bool* found = nullptr) {
    const Value* v = fields.find(key);
    if (!v) {
        if (found) *found = false;
        return "";
    }
    if (found) *found = true;
    if (v->is_string()) return v->as_string();
    if (v->is_number()) {
        const double d = v->as_number();
        if (d == double(int64_t(d))) return std::to_string(int64_t(d));
        return fmt_double(d);
    }
    return v->dump();
}

bool field_bool(const Value& fields, const char* key) {
    const Value* v = fields.find(key);
    return v && v->is_bool() && v->as_bool();
}

/* ---- op=template：九类 payload 拼装 ---- */

bool build_template(const std::string& type, const Value& fields, std::string* out,
                    std::string* err) {
    if (type == "text") {
        const std::string text = field_str(fields, "text");
        if (text.empty()) {
            *err = "text 模板需要非空 text 字段";
            return false;
        }
        *out = text;
        return true;
    }
    if (type == "url") {
        const std::string url = field_str(fields, "url");
        if (url.empty()) {
            *err = "url 模板需要非空 url 字段";
            return false;
        }
        *out = url;
        return true;
    }
    if (type == "wifi") {
        const std::string ssid = field_str(fields, "ssid");
        if (ssid.empty()) {
            *err = "wifi 模板需要非空 ssid 字段";
            return false;
        }
        std::string enc = field_str(fields, "encryption");
        if (enc.empty()) enc = "WPA";
        if (enc != "WPA" && enc != "WEP" && enc != "nopass") {
            *err = "encryption 必须是 WPA / WEP / nopass";
            return false;
        }
        *out = "WIFI:T:" + enc + ";S:" + escape_wifi(ssid) + ";";
        if (enc != "nopass") {
            const std::string pass = field_str(fields, "password");
            *out += "P:" + escape_wifi(pass) + ";";
        }
        if (field_bool(fields, "hidden")) *out += "H:true;";
        *out += ";";
        return true;
    }
    if (type == "vcard") {
        auto has = [&](const char* k) {
            const Value* v = fields.find(k);
            return v && v->is_string() && !v->as_string().empty();
        };
        if (!has("full_name")) {
            *err = "vcard 模板需要非空 full_name 字段";
            return false;
        }
        *out = "BEGIN:VCARD\nVERSION:3.0\nFN:" + escape_vcard(field_str(fields, "full_name")) +
               "\nN:" + escape_vcard(field_str(fields, "full_name")) + ";;;";
        if (has("org")) *out += "\nORG:" + escape_vcard(field_str(fields, "org"));
        if (has("title")) *out += "\nTITLE:" + escape_vcard(field_str(fields, "title"));
        if (has("phone")) *out += "\nTEL;TYPE=CELL:" + escape_vcard(field_str(fields, "phone"));
        if (has("email")) *out += "\nEMAIL:" + escape_vcard(field_str(fields, "email"));
        if (has("url")) *out += "\nURL:" + escape_vcard(field_str(fields, "url"));
        if (has("address")) *out += "\nADR:;;" + escape_vcard(field_str(fields, "address"));
        if (has("note")) *out += "\nNOTE:" + escape_vcard(field_str(fields, "note"));
        *out += "\nEND:VCARD";
        return true;
    }
    if (type == "mecard") {
        const std::string name = field_str(fields, "name");
        if (name.empty()) {
            *err = "mecard 模板需要非空 name 字段";
            return false;
        }
        *out = "MECARD:N:" + escape_wifi(name) + ";";
        auto put = [&](const char* key, const char* tag) {
            const Value* v = fields.find(key);
            if (v && v->is_string() && !v->as_string().empty())
                *out += std::string(tag) + ":" + escape_wifi(v->as_string()) + ";";
        };
        put("phone", "TEL");
        put("email", "EMAIL");
        put("url", "URL");
        put("memo", "NOTE");
        *out += ";";
        return true;
    }
    if (type == "sms") {
        const std::string phone = field_str(fields, "phone");
        if (phone.empty()) {
            *err = "sms 模板需要非空 phone 字段";
            return false;
        }
        *out = "SMSTO:" + phone + ":" + field_str(fields, "message");
        return true;
    }
    if (type == "mailto") {
        const std::string email = field_str(fields, "email");
        if (email.empty()) {
            *err = "mailto 模板需要非空 email 字段";
            return false;
        }
        *out = "mailto:" + email;
        const std::string subject = field_str(fields, "subject");
        const std::string body = field_str(fields, "body");
        if (!subject.empty() || !body.empty()) {
            *out += "?subject=" + percent_encode(subject) + "&body=" + percent_encode(body);
        }
        return true;
    }
    if (type == "tel") {
        const std::string phone = field_str(fields, "phone");
        if (phone.empty()) {
            *err = "tel 模板需要非空 phone 字段";
            return false;
        }
        *out = "tel:" + phone;
        return true;
    }
    if (type == "geo") {
        bool fl = false, fg = false;
        const std::string lat = field_str(fields, "lat", &fl);
        const std::string lng = field_str(fields, "lng", &fg);
        if (!fl || !fg || lat.empty() || lng.empty()) {
            *err = "geo 模板需要非空 lat 与 lng 字段";
            return false;
        }
        *out = "geo:" + lat + "," + lng;
        return true;
    }
    *err = "不支持的模板类型 '" + type + "'（可选：text/url/wifi/vcard/mecard/sms/mailto/tel/geo）";
    return false;
}

/* ---- op=parse：按未转义分隔符切段（\ 保持转义对不被拆开） ---- */

std::vector<std::string> split_unescaped(const std::string& s, char sep) {
    std::vector<std::string> parts;
    std::string cur;
    for (size_t i = 0; i < s.size(); i++) {
        if (s[i] == '\\' && i + 1 < s.size()) {
            cur.push_back(s[i]);
            cur.push_back(s[i + 1]);
            i++;
        } else if (s[i] == sep) {
            parts.push_back(cur);
            cur.clear();
        } else {
            cur.push_back(s[i]);
        }
    }
    parts.push_back(cur);
    return parts;
}

// 取 "K:V" 段的值（首个 ':' 之后），未命中返回空并置 found=false
std::string kv_value(const std::string& part, const std::string& key, bool* found = nullptr) {
    if (found) *found = false;
    if (part.rfind(key + ":", 0) != 0) return "";
    if (found) *found = true;
    return part.substr(key.size() + 1);
}

bool parse_payload(const std::string& text, Value* fields, std::string* kind, std::string* label) {
    auto set = [&](const char* k, const std::string& v) { fields->set(k, v); };

    if (text.rfind("WIFI:", 0) == 0) {
        *kind = "wifi";
        *label = "WiFi 网络";
        for (const std::string& part : split_unescaped(text.substr(5), ';')) {
            if (part.empty()) continue;
            if (auto v = kv_value(part, "T"); !v.empty()) set("encryption", v);
            else if (auto s = kv_value(part, "S"); !s.empty()) set("ssid", unescape_wifi(s));
            else if (auto p = kv_value(part, "P"); !p.empty()) set("password", unescape_wifi(p));
            else if (auto h = kv_value(part, "H"); !h.empty())
                fields->set("hidden", h == "true");
        }
        return true;
    }
    if (text.rfind("MECARD:", 0) == 0) {
        *kind = "mecard";
        *label = "MeCard 名片";
        for (const std::string& part : split_unescaped(text.substr(7), ';')) {
            if (part.empty()) continue;
            if (auto v = kv_value(part, "N"); !v.empty()) set("name", unescape_wifi(v));
            else if (auto v = kv_value(part, "TEL"); !v.empty()) set("phone", v);
            else if (auto v = kv_value(part, "EMAIL"); !v.empty()) set("email", v);
            else if (auto v = kv_value(part, "URL"); !v.empty()) set("url", v);
            else if (auto v = kv_value(part, "NOTE"); !v.empty()) set("memo", unescape_wifi(v));
        }
        return true;
    }
    if (text.rfind("BEGIN:VCARD", 0) == 0) {
        *kind = "vcard";
        *label = "vCard 名片";
        size_t pos = 0;
        while (pos < text.size()) {
            size_t eol = text.find('\n', pos);
            if (eol == std::string::npos) eol = text.size();
            const std::string line = text.substr(pos, eol - pos);
            pos = eol + 1;
            const size_t colon = line.find(':');
            if (colon == std::string::npos) continue;
            const std::string key = line.substr(0, colon);
            const std::string val = line.substr(colon + 1);
            if (key == "FN") set("full_name", val);
            else if (key == "ORG") set("org", val);
            else if (key == "TITLE") set("title", val);
            else if (key == "TEL") set("phone", val);
            else if (key == "EMAIL") set("email", val);
            else if (key == "URL") set("url", val);
            else if (key == "ADR") set("address", val);
            else if (key == "NOTE") set("note", val);
        }
        return true;
    }
    if (text.rfind("SMSTO:", 0) == 0) {
        *kind = "sms";
        *label = "短信";
        const size_t colon = text.find(':', 6);
        if (colon == std::string::npos) {
            set("phone", text.substr(6));
        } else {
            set("phone", text.substr(6, colon - 6));
            set("message", text.substr(colon + 1));
        }
        return true;
    }
    if (text.rfind("mailto:", 0) == 0) {
        *kind = "mailto";
        *label = "邮件";
        const std::string rest = text.substr(7);
        const size_t q = rest.find('?');
        if (q == std::string::npos) {
            set("email", rest);
        } else {
            set("email", rest.substr(0, q));
            for (const std::string& part : split_unescaped(rest.substr(q + 1), '&')) {
                // query 参数是 key=value（= 分隔），与 WIFI/MeCARD 的 K:V 不同
                if (part.rfind("subject=", 0) == 0) set("subject", percent_decode(part.substr(8)));
                else if (part.rfind("body=", 0) == 0) set("body", percent_decode(part.substr(5)));
            }
        }
        return true;
    }
    if (text.rfind("tel:", 0) == 0) {
        *kind = "tel";
        *label = "电话";
        set("phone", text.substr(4));
        return true;
    }
    if (text.rfind("geo:", 0) == 0) {
        *kind = "geo";
        *label = "地理位置";
        const std::string rest = text.substr(4);
        const size_t comma = rest.find(',');
        if (comma != std::string::npos) {
            set("lat", rest.substr(0, comma));
            set("lng", rest.substr(comma + 1));
        } else {
            set("lat", rest);
        }
        return true;
    }
    if (text.rfind("http://", 0) == 0 || text.rfind("https://", 0) == 0) {
        *kind = "url";
        *label = "网址";
        set("url", text);
        return true;
    }
    *kind = "text";
    *label = "纯文本";
    set("text", text);
    return true;
}

/* ---- op=gen：矩阵生成（兼容现状 + version 指定） ---- */

int invoke(const char* request_json, char** out_response_json) {
    if (!request_json || !out_response_json) {
        box::set_error("devtools.qrcode: null argument");
        return BOX_ERR_ARGS;
    }
    std::string err;
    Value req = Value::parse(request_json, &err);
    if (!err.empty()) {
        box::set_error("devtools.qrcode: 请求不是合法 JSON: " + err);
        return BOX_ERR_ARGS;
    }

    std::string op = "gen";
    if (const Value* v = req.find("op"); v && v->is_string()) op = v->as_string();

    Value resp = Value::object();
    resp.set("ok", true);
    resp.set("op", op);

    if (op == "template") {
        std::string type;
        if (const Value* v = req.find("type"); v && v->is_string()) type = v->as_string();
        const Value* fields = req.find("fields");
        if (!fields || !fields->is_object()) return fail(&resp, "template 需要 fields 对象", out_response_json);
        std::string text;
        if (!build_template(type, *fields, &text, &err)) return fail(&resp, err, out_response_json);
        resp.set("text", text);
        resp.set("payload_type", type);
        *out_response_json = box::dup_cstr(resp.dump());
        return *out_response_json ? BOX_OK : BOX_ERR_INTERNAL;
    }

    if (op == "parse") {
        const Value* text = req.find("text");
        if (!text || !text->is_string() || text->as_string().empty())
            return fail(&resp, "parse 需要非空字符串参数 text", out_response_json);
        Value fields = Value::object();
        std::string kind, label;
        parse_payload(text->as_string(), &fields, &kind, &label);
        resp.set("kind", kind);
        resp.set("label", label);
        resp.set("fields", std::move(fields));
        *out_response_json = box::dup_cstr(resp.dump());
        return *out_response_json ? BOX_OK : BOX_ERR_INTERNAL;
    }

    if (op != "gen")
        return fail(&resp, "不支持的操作 '" + op + "'（可选：gen / template / parse）", out_response_json);

    // ---- gen ----
    const Value* text = req.find("text");
    if (!text || !text->is_string() || text->as_string().empty()) {
        box::set_error("devtools.qrcode: 缺少非空字符串参数 text");
        return BOX_ERR_ARGS;
    }
    std::string ecc = "M";
    if (const Value* v = req.find("ecc")) ecc = v->as_string();
    QrCode::Ecc level = QrCode::Ecc::MEDIUM;
    if (ecc == "L") level = QrCode::Ecc::LOW;
    else if (ecc == "M") level = QrCode::Ecc::MEDIUM;
    else if (ecc == "Q") level = QrCode::Ecc::QUARTILE;
    else if (ecc == "H") level = QrCode::Ecc::HIGH;
    else return fail(&resp, "不支持的纠错级别 '" + ecc + "'（可选：L / M / Q / H）", out_response_json);

    // version：0/auto = 自动选版本；1–40 = 指定最小版本（min=max 锁定）
    int want_version = 0;
    if (const Value* v = req.find("version"); v && v->is_number()) want_version = int(v->as_number());
    if (want_version < 0 || want_version > 40)
        return fail(&resp, "version 必须在 0（自动）或 1–40 之间", out_response_json);

    // 文本过长（超出 v40 容量）时提前报业务错
    if (text->as_string().size() > 2953)
        return fail(&resp, "文本过长（v40 版本最大容量 2953 字节）", out_response_json);

    int size = 0, version = 0;
    std::string modules;
    bool ok = true;
    try {
        const QrCode qr =
            want_version > 0
                ? QrCode::encodeSegments(
                      std::vector<qrcodegen::QrSegment>{qrcodegen::QrSegment::makeBytes(
                          std::vector<uint8_t>(text->as_string().begin(), text->as_string().end()))},
                      level, want_version, want_version, -1, false)
                : QrCode::encodeText(text->as_string().c_str(), level);
        size = qr.getSize();
        version = qr.getVersion();
        modules.reserve(size_t(size) * size);
        for (int y = 0; y < size; y++)
            for (int x = 0; x < size; x++) modules.push_back(qr.getModule(x, y) ? '1' : '0');
    } catch (const std::exception&) {
        ok = false;
    }
    if (!ok) {
        if (want_version > 0)
            return fail(&resp, "文本在指定版本 v" + std::to_string(want_version) +
                                   "（" + ecc + " 级纠错）下放不下，请提高版本号或降低纠错级别",
                        out_response_json);
        return fail(&resp, "文本在当前纠错级别下放不进任何二维码版本，请缩短或降低纠错级别",
                    out_response_json);
    }

    resp.set("size", size);
    resp.set("version", version);
    resp.set("ecc", ecc);
    resp.set("modules", modules);
    *out_response_json = box::dup_cstr(resp.dump());
    return *out_response_json ? BOX_OK : BOX_ERR_INTERNAL;
}

static const box::Module box_module_qrcode = {
    "devtools.qrcode",
    "devtools",
    "二维码工作室",
    R"([{"name":"op","type":"string","options":["gen","template","parse"],"default":"gen"},
        {"name":"text","type":"string","multiline":true,"required":true,"placeholder":"gen：二维码内容"},
        {"name":"ecc","type":"string","options":["L","M","Q","H"],"default":"M","placeholder":"仅 gen：纠错级别"},
        {"name":"version","type":"number","default":0,"placeholder":"仅 gen：0=自动，1-40=指定版本"},
        {"name":"type","type":"string","options":["text","url","wifi","vcard","mecard","sms","mailto","tel","geo"],"default":"text","placeholder":"仅 template：内容类型"},
        {"name":"fields","type":"object","required":false,"placeholder":"仅 template：字段对象，如 {\"ssid\":\"...\"}"}])",
    R"({"type":"qrcode","copyable":true})",
    &invoke,
    R"({"workspace":"qr-studio"})", // manifest v2：前端把 devtools.qrcode 分派到二维码工作室
};

BOX_REGISTER_MODULE(box_module_qrcode)

} // namespace

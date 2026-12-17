// devtools.curl —— curl 命令行解析与代码片段生成（离线纯函数）
// 口径（spec DEV-11 §4.1）：常用旗标子集 -X/-H/-d 系列/-u/-I/-L/-A/-e/--compressed；
// 引号切分 POSIX 语义（单引号无转义、双引号支持 \" \\ \$ \`）；多 -d 按 curl 用 & 拼接；
// $()、反引号、管道/重定向/后台等 shell 元字符明确报错（不做完整 shell 解析）。
// gen 支持 curl / fetch / python 三语言；curl 语言 parse→gen→parse 往返等价。
#include "abi/registry.hpp"
#include "box/box.h"
#include "support/json.hpp"

#include <cctype>
#include <string>
#include <vector>

namespace {

using box::json::Value;

int fail(Value* resp, const std::string& msg, char** out_response_json) {
    resp->set("ok", false);
    resp->set("error", msg);
    *out_response_json = box::dup_cstr(resp->dump());
    return *out_response_json ? BOX_OK : BOX_ERR_INTERNAL;
}

int ok(Value* resp, char** out_response_json) {
    *out_response_json = box::dup_cstr(resp->dump());
    return *out_response_json ? BOX_OK : BOX_ERR_INTERNAL;
}

/* ---- mini base64（Auth Basic 还原用；避免跨模块依赖） ---- */
std::string b64encode(const std::string& in) {
    static const char* TBL = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    std::string out;
    out.reserve(((in.size() + 2) / 3) * 4);
    size_t i = 0;
    while (i + 3 <= in.size()) {
        const uint32_t v = (uint8_t(in[i]) << 16) | (uint8_t(in[i + 1]) << 8) | uint8_t(in[i + 2]);
        out += TBL[(v >> 18) & 63];
        out += TBL[(v >> 12) & 63];
        out += TBL[(v >> 6) & 63];
        out += TBL[v & 63];
        i += 3;
    }
    const size_t rem = in.size() - i;
    if (rem == 1) {
        const uint32_t v = uint8_t(in[i]) << 16;
        out += TBL[(v >> 18) & 63];
        out += TBL[(v >> 12) & 63];
        out += "==";
    } else if (rem == 2) {
        const uint32_t v = (uint8_t(in[i]) << 16) | (uint8_t(in[i + 1]) << 8);
        out += TBL[(v >> 18) & 63];
        out += TBL[(v >> 12) & 63];
        out += TBL[(v >> 6) & 63];
        out += "=";
    }
    return out;
}

/* ---- percent 编解码 ---- */
bool hexv(char c) {
    if (c >= '0' && c <= '9') return true;
    return (c >= 'a' && c <= 'f') || (c >= 'A' && c <= 'F');
}
int hexval(char c) {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    return c - 'A' + 10;
}

std::string percent_decode(const std::string& v) {
    std::string out;
    out.reserve(v.size());
    for (size_t i = 0; i < v.size(); i++) {
        // curl query 语义：%XX 解码；'+' 保留原样（不是 form 语义）
        if (v[i] == '%' && i + 2 < v.size() && hexv(v[i + 1]) && hexv(v[i + 2])) {
            out.push_back(char(hexval(v[i + 1]) * 16 + hexval(v[i + 2])));
            i += 2;
        } else {
            out.push_back(v[i]);
        }
    }
    return out;
}

std::string percent_encode(const std::string& v) {
    static const char* HEX = "0123456789ABCDEF";
    std::string out;
    out.reserve(v.size() * 3);
    for (unsigned char c : v) {
        const bool unreserved = std::isalnum(c) || c == '-' || c == '.' || c == '_' || c == '~';
        if (unreserved) {
            out.push_back(char(c));
        } else {
            out.push_back('%');
            out.push_back(HEX[c >> 4]);
            out.push_back(HEX[c & 15]);
        }
    }
    return out;
}

/* ---- shell 词法切分 ---- */
std::vector<std::string> shell_split(const std::string& s, std::string* err) {
    std::vector<std::string> out;
    size_t i = 0;
    while (i < s.size()) {
        while (i < s.size() && std::isspace(static_cast<unsigned char>(s[i]))) i++;
        if (i >= s.size()) break;
        std::string tok;
        bool broken = false;
        while (i < s.size()) {
            const char c = s[i];
            // 空格断 token：引号内的空格已在引号分支整段吞并，不会走到这里
            if (std::isspace(static_cast<unsigned char>(c))) break;
            if (c == '\'') {
                const size_t close = s.find('\'', i + 1);
                if (close == std::string::npos) {
                    *err = "单引号未闭合";
                    broken = true;
                    break;
                }
                tok += s.substr(i + 1, close - i - 1);
                i = close + 1;
                continue;
            }
            if (c == '"') {
                size_t j = i + 1;
                bool closed = false;
                while (j < s.size()) {
                    if (s[j] == '\\' && j + 1 < s.size() &&
                        (s[j + 1] == '"' || s[j + 1] == '\\' || s[j + 1] == '$' || s[j + 1] == '`')) {
                        tok += s[j + 1];
                        j += 2;
                        continue;
                    }
                    if (s[j] == '"') {
                        closed = true;
                        break;
                    }
                    tok += s[j];
                    j++;
                }
                if (!closed) {
                    *err = "双引号未闭合";
                    broken = true;
                    break;
                }
                i = j + 1;
                continue;
            }
            if (c == '`') {
                *err = "命令替换（反引号）不支持";
                broken = true;
                break;
            }
            if (c == '$' && i + 1 < s.size() && s[i + 1] == '(') {
                *err = "命令替换 $() 不支持";
                broken = true;
                break;
            }
            if (c == '$' && i + 1 < s.size() && s[i + 1] == '\'') {
                *err = "ANSI-C 引用 $'…' 不支持";
                broken = true;
                break;
            }
            if (c == '|' || c == ';' || c == '&' || c == '>' || c == '<') {
                *err = "检测到 shell 控制字符（管道/重定向/后台），本工具只解析单条 curl 命令";
                broken = true;
                break;
            }            tok += c;
            i++;
        }
        if (broken) return {};
        if (!tok.empty()) out.push_back(tok);
    }
    return out;
}

/* ---- 旗标取值：--flag=value 与 --flag value 两式归一 ---- */
bool take_value(const std::string& flag_tok, size_t sep_len, std::vector<std::string>& toks,
                size_t& idx, std::string* out, std::string* err) {
    if (flag_tok.size() > sep_len) {
        *out = flag_tok.substr(sep_len);
        return true;
    }
    if (idx + 1 >= toks.size()) {
        *err = "旗标 " + flag_tok + " 缺少参数值";
        return false;
    }
    *out = toks[++idx];
    return true;
}

/* ---- URL / query 拆分（query 值 %XX 解码，'+' 保留） ---- */
bool split_url_query(const std::string& raw, std::string* base, Value* query, std::string* err) {
    const size_t scheme = raw.find("://");
    if (scheme == std::string::npos || scheme == 0) {
        *err = "URL 缺少协议（需要 http:// 或 https:// 开头）：" + raw;
        return false;
    }
    const size_t qmark = raw.find('?');
    *base = qmark == std::string::npos ? raw : raw.substr(0, qmark);
    if (qmark != std::string::npos) {
        const std::string qs = raw.substr(qmark + 1);
        size_t pos = 0;
        while (pos <= qs.size()) {
            const size_t amp = qs.find('&', pos);
            const std::string part = qs.substr(pos, amp == std::string::npos ? std::string::npos
                                                                             : amp - pos);
            pos = amp == std::string::npos ? qs.size() + 1 : amp + 1;
            if (part.empty()) continue;
            const size_t eq = part.find('=');
            Value pair = Value::array();
            if (eq == std::string::npos) {
                pair.push(Value(percent_decode(part)));
                pair.push(Value(""));
            } else {
                pair.push(Value(percent_decode(part.substr(0, eq))));
                pair.push(Value(percent_decode(part.substr(eq + 1))));
            }
            query->push(std::move(pair));
        }
    }
    return true;
}

/* ---- parse ---- */
int do_parse(const std::string& text, Value* resp, char** out_response_json) {
    std::string trimmed = text;
    const size_t first = trimmed.find_first_not_of(" \t\r\n");
    const size_t last = trimmed.find_last_not_of(" \t\r\n");
    if (first == std::string::npos) return fail(resp, "输入为空", out_response_json);
    trimmed = trimmed.substr(first, last - first + 1);
    if (trimmed.compare(0, 4, "curl") != 0 ||
        (trimmed.size() > 4 && !std::isspace(static_cast<unsigned char>(trimmed[4])))) {
        return fail(resp, "不是 curl 命令（需要以 curl 开头）", out_response_json);
    }

    std::string err;
    std::vector<std::string> toks = shell_split(trimmed, &err);
    if (!err.empty()) return fail(resp, err, out_response_json);
    if (toks.empty() || toks[0] != "curl") return fail(resp, "不是 curl 命令", out_response_json);

    std::string method, url;
    bool has_url = false, has_body_flag = false, follow = false;
    std::string body;
    Value headers = Value::array();
    Value query = Value::array();
    std::string auth_user, auth_pass;
    bool has_auth = false;
    Value notes = Value::array();

    auto push_header = [&](const std::string& kv, const std::string& flag) -> bool {
        const size_t colon = kv.find(':');
        if (colon == std::string::npos || colon == 0) {
            err = flag + " 参数需要 \"头名: 值\" 形式：" + kv;
            return false;
        }
        std::string k = kv.substr(0, colon);
        std::string v = kv.substr(colon + 1);
        while (!k.empty() && std::isspace(static_cast<unsigned char>(k.back()))) k.pop_back();
        size_t vs = 0;
        while (vs < v.size() && std::isspace(static_cast<unsigned char>(v[vs]))) vs++;
        v = v.substr(vs);
        Value pair = Value::array();
        pair.push(Value(k));
        pair.push(Value(v));
        headers.push(std::move(pair));
        return true;
    };

    for (size_t idx = 1; idx < toks.size(); idx++) {
        const std::string& t = toks[idx];
        std::string val;
        if (t.size() >= 2 && t[0] == '-') {
            if (t == "-X" || t == "--request" || (t.size() > 2 && t[1] == 'X')) {
                if (!take_value(t, t == "--request" ? 9 : 2, toks, idx, &val, &err))
                    return fail(resp, err, out_response_json);
                method = val;
                for (char& c : method) c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
            } else if (t == "-H" || t == "--header" || (t.size() > 2 && t[1] == 'H')) {
                if (!take_value(t, t == "--header" ? 9 : 2, toks, idx, &val, &err))
                    return fail(resp, err, out_response_json);
                if (!push_header(val, t)) return fail(resp, err, out_response_json);
            } else if (t == "-d" || t == "--data" || t == "--data-raw" || t == "--data-binary") {
                if (!take_value(t, t.size(), toks, idx, &val, &err))
                    return fail(resp, err, out_response_json);
                if (has_body_flag) body += '&';
                body += val;
                has_body_flag = true;
            } else if (t == "--data-urlencode") {
                if (!take_value(t, t.size(), toks, idx, &val, &err))
                    return fail(resp, err, out_response_json);
                const size_t eq = val.find('=');
                std::string k, v;
                if (eq == std::string::npos) {
                    k = "content";
                    v = val;
                } else {
                    k = val.substr(0, eq);
                    v = val.substr(eq + 1);
                }
                if (has_body_flag) body += '&';
                body += percent_encode(k) + "=" + percent_encode(v);
                has_body_flag = true;
                notes.push(Value("--data-urlencode 已做 percent 编码"));
            } else if (t == "-u" || t == "--user" || (t.size() > 2 && t[1] == 'u')) {
                if (!take_value(t, t == "--user" ? 6 : 2, toks, idx, &val, &err))
                    return fail(resp, err, out_response_json);
                const size_t colon = val.find(':');
                has_auth = true;
                if (colon == std::string::npos) {
                    auth_user = val;
                    auth_pass = "";
                } else {
                    auth_user = val.substr(0, colon);
                    auth_pass = val.substr(colon + 1);
                }
            } else if (t == "-I" || t == "--head") {
                method = "HEAD";
            } else if (t == "-L" || t == "--location") {
                follow = true;
            } else if (t == "-A" || t == "--user-agent") {
                if (!take_value(t, t == "--user-agent" ? 12 : 2, toks, idx, &val, &err))
                    return fail(resp, err, out_response_json);
                if (!push_header("User-Agent: " + val, t)) return fail(resp, err, out_response_json);
            } else if (t == "-e" || t == "--referer") {
                if (!take_value(t, t == "--referer" ? 10 : 2, toks, idx, &val, &err))
                    return fail(resp, err, out_response_json);
                if (!push_header("Referer: " + val, t)) return fail(resp, err, out_response_json);
            } else if (t == "--compressed") {
                notes.push(Value("已忽略 --compressed"));
            } else {
                return fail(resp,
                            "不支持的旗标 " + t + "（当前支持 -X -H -d/--data/--data-raw/"
                            "--data-binary/--data-urlencode -u -I -L -A -e --compressed）",
                            out_response_json);
            }
            continue;
        }
        // 位置参数：URL
        if (has_url) {
            return fail(resp, "暂不支持多个 URL：" + t, out_response_json);
        }
        url = t;
        has_url = true;
    }

    if (!has_url) return fail(resp, "缺少 URL 参数", out_response_json);

    std::string base;
    if (!split_url_query(url, &base, &query, &err)) return fail(resp, err, out_response_json);
    if (method.empty()) method = has_body_flag ? "POST" : "GET";

    Value req = Value::object();
    req.set("method", method);
    req.set("url", base);
    req.set("query", std::move(query));
    req.set("headers", std::move(headers));
    req.set("body", body);
    if (has_auth) {
        Value auth = Value::object();
        auth.set("type", "basic");
        auth.set("user", auth_user);
        auth.set("pass", auth_pass);
        req.set("auth", std::move(auth));
    }
    req.set("follow", follow);
    resp->set("request", std::move(req));
    resp->set("notes", std::move(notes));
    return ok(resp, out_response_json);
}

/* ---- gen：转义辅助 ---- */
std::string sh_quote(const std::string& v) { // POSIX 单引号
    std::string out = "'";
    for (char c : v) {
        if (c == '\'') out += "'\\''";
        else out += c;
    }
    out += "'";
    return out;
}

std::string js_str(const std::string& v) {
    std::string out = "\"";
    for (size_t i = 0; i < v.size(); i++) {
        const char c = v[i];
        if (c == '\\') out += "\\\\";
        else if (c == '"') out += "\\\"";
        else if (c == '\n') out += "\\n";
        else if (c == '\r') out += "\\r";
        else if (c == '\t') out += "\\t";
        else if (c == '$' && i + 1 < v.size() && v[i + 1] == '{') out += "\\${";
        else out += c;
    }
    out += "\"";
    return out;
}

std::string py_str(const std::string& v) {
    std::string out = "'";
    for (size_t i = 0; i < v.size(); i++) {
        const char c = v[i];
        if (c == '\\') out += "\\\\";
        else if (c == '\'') out += "\\'";
        else if (c == '\n') out += "\\n";
        else if (c == '\r') out += "\\r";
        else out += c;
    }
    out += "'";
    return out;
}

bool build_request(const Value& req, std::string* method, std::string* url, Value* headers,
                   std::string* body, std::string* auth_header, std::string* curl_u,
                   std::string* err) {
    *method = "GET";
    if (const Value* m = req.find("method"); m && m->is_string() && !m->as_string().empty())
        *method = m->as_string();
    for (char& c : *method) c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));

    const Value* u = req.find("url");
    if (!u || !u->is_string() || u->as_string().empty()) {
        *err = "gen：缺少非空参数 request.url";
        return false;
    }
    std::string base = u->as_string();
    if (base.find("://") == std::string::npos) {
        *err = "gen：request.url 缺少协议（http:// 或 https://）";
        return false;
    }
    *url = base;
    if (const Value* q = req.find("query"); q && q->is_array() && q->items().size()) {
        std::string qs;
        for (const auto& pair : q->items()) {
            if (!pair.is_array() || pair.items().size() != 2) continue;
            if (!qs.empty()) qs += '&';
            qs += percent_encode(pair.items()[0].as_string()) + "=" +
                  percent_encode(pair.items()[1].as_string());
        }
        if (!qs.empty()) *url += "?" + qs;
    }

    if (const Value* hs = req.find("headers"); hs && hs->is_array()) {
        for (const auto& pair : hs->items()) {
            if (!pair.is_array() || pair.items().size() != 2) continue;
            Value h = Value::array();
            h.push(pair.items()[0]);
            h.push(pair.items()[1]);
            headers->push(std::move(h));
        }
    }

    if (const Value* b = req.find("body"); b && b->is_string()) *body = b->as_string();

    if (const Value* a = req.find("auth"); a && a->is_object()) {
        const std::string type = a->find("type") ? a->find("type")->as_string() : "";
        if (type == "basic") {
            const std::string user = a->find("user") ? a->find("user")->as_string() : "";
            const std::string pass = a->find("pass") ? a->find("pass")->as_string() : "";
            *curl_u = user + ":" + pass; // curl 语言还原为 -u
            *auth_header = "Authorization: Basic " + b64encode(user + ":" + pass);
        } else if (type == "bearer") {
            const Value* tk = a->find("token");
            *auth_header = "Authorization: Bearer " + (tk ? tk->as_string() : "");
        } else if (type == "api_key") {
            const std::string key = a->find("key") ? a->find("key")->as_string() : "";
            const std::string in = a->find("in") ? a->find("in")->as_string() : "header";
            const std::string name = a->find("name") ? a->find("name")->as_string() : "X-API-Key";
            if (in == "query") {
                *url += (url->find('?') == std::string::npos ? '?' : '&') +
                        percent_encode(name) + "=" + percent_encode(key);
            } else {
                *auth_header = name + ": " + key;
            }
        }
    }
    return true;
}

int do_gen(const Value& req_json, const std::string& lang, Value* resp, char** out_response_json) {
    std::string method, url, body, auth_header, curl_u, err;
    Value headers = Value::array();
    const Value* req = req_json.find("request");
    if (!req || !req->is_object()) return fail(resp, "gen：缺少 request 对象", out_response_json);
    if (!build_request(*req, &method, &url, &headers, &body, &auth_header, &curl_u, &err))
        return fail(resp, err, out_response_json);

    std::string code;
    if (lang == "curl") {
        code = "curl";
        if (method != "GET") code += " -X " + method;
        code += " " + sh_quote(url);
        for (const auto& h : headers.items())
            code += " -H " + sh_quote(h.items()[0].as_string() + ": " + h.items()[1].as_string());
        // Basic auth 还原为 -u（与 parse 输入形态一致）；其余 auth 类型以头形式还原
        if (!curl_u.empty()) {
            code += " -u " + sh_quote(curl_u);
        } else if (!auth_header.empty()) {
            const size_t colon = auth_header.find(':');
            code += " -H " + sh_quote(auth_header.substr(0, colon) + ": " +
                     auth_header.substr(colon + 2));
        }
        if (!body.empty()) code += " --data-raw " + sh_quote(body);
    } else if (lang == "fetch") {
        if (!auth_header.empty()) {
            const size_t colon = auth_header.find(':');
            Value pair = Value::array();
            pair.push(Value(auth_header.substr(0, colon)));
            pair.push(Value(auth_header.substr(colon + 2)));
            headers.push(std::move(pair));
        }
        code = "const resp = await fetch(" + js_str(url) + ", {\n";
        if (method != "GET" || !body.empty()) code += "  method: " + js_str(method) + ",\n";
        if (headers.items().size()) {
            code += "  headers: {\n";
            for (const auto& h : headers.items())
                code += "    " + js_str(h.items()[0].as_string()) + ": " +
                        js_str(h.items()[1].as_string()) + ",\n";
            code += "  },\n";
        }
        if (!body.empty()) code += "  body: " + js_str(body) + ",\n";
        code += "});";
    } else if (lang == "python") {
        if (!auth_header.empty()) {
            const size_t colon = auth_header.find(':');
            Value pair = Value::array();
            pair.push(Value(auth_header.substr(0, colon)));
            pair.push(Value(auth_header.substr(colon + 2)));
            headers.push(std::move(pair));
        }
        code = "import requests\n\nresp = requests.request(\n    " + py_str(method) + ",\n    " +
               py_str(url) + ",\n";
        if (headers.items().size()) {
            code += "    headers={\n";
            for (const auto& h : headers.items())
                code += "        " + py_str(h.items()[0].as_string()) + ": " +
                        py_str(h.items()[1].as_string()) + ",\n";
            code += "    },\n";
        }
        if (!body.empty()) code += "    data=" + py_str(body) + ",\n";
        code += ")";
    } else {
        return fail(resp, "gen：不支持的 lang（curl / fetch / python）", out_response_json);
    }
    resp->set("code", code);
    resp->set("lang", lang);
    return ok(resp, out_response_json);
}

/* ---- 模块 invoke ---- */
int invoke(const char* request_json, char** out_response_json) {
    if (!request_json || !out_response_json) {
        box::set_error("devtools.curl: null argument");
        return BOX_ERR_ARGS;
    }
    std::string err;
    Value req = Value::parse(request_json, &err);
    if (!err.empty()) {
        box::set_error("devtools.curl: 请求不是合法 JSON: " + err);
        return BOX_ERR_ARGS;
    }
    std::string op = "parse";
    if (const Value* v = req.find("op"); v && v->is_string()) op = v->as_string();

    Value resp = Value::object();
    resp.set("ok", true);
    resp.set("op", op);

    if (op == "parse") {
        const Value* text = req.find("text");
        if (!text || !text->is_string())
            return fail(&resp, "需要字符串参数 text（curl 命令）", out_response_json);
        return do_parse(text->as_string(), &resp, out_response_json);
    }
    if (op == "gen") {
        std::string lang = "curl";
        if (const Value* v = req.find("lang"); v && v->is_string()) lang = v->as_string();
        return do_gen(req, lang, &resp, out_response_json);
    }
    return fail(&resp, "不支持的 op（parse / gen）", out_response_json);
}

static const box::Module box_module_devtools_curl = {
    "devtools.curl",
    "devtools",
    "curl 解析与生成",
    R"([{"name":"op","type":"string","options":["parse","gen"],"default":"parse","label":"操作"},
        {"name":"text","type":"string","required":true,"multiline":true,"rows":6,"label":"输入（parse=curl 命令；gen=request JSON）","dependsOn":{"op":["parse","gen"]}},
        {"name":"lang","type":"string","options":["curl","fetch","python"],"default":"curl","label":"目标语言","dependsOn":{"op":["gen"]}}])",
    R"({"type":"json-tree"})",
    &invoke,
};

BOX_REGISTER_MODULE(box_module_devtools_curl)

} // namespace

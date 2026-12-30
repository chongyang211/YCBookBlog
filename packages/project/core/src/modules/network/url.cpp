// network.url —— URL 结构拆解（纯函数，离线）：scheme//userinfo@host:port/path?query#fragment
// 只拆「结构组成」不做 WHATWG 等价判断；query 键值保留顺序并解码（+→空格、%XX）
#include "abi/registry.hpp"
#include "box/box.h"
#include "support/json.hpp"
#include "support/numparse.hpp"

#include <string>

namespace {

using box::json::Value;

int fail(Value* resp, const std::string& msg, char** out_response_json) {
    resp->set("ok", false);
    resp->set("error", msg);
    *out_response_json = box::dup_cstr(resp->dump());
    return *out_response_json ? BOX_OK : BOX_ERR_INTERNAL;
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
        } else if (v[i] == '+') {
            out.push_back(' ');
        } else {
            out.push_back(v[i]);
        }
    }
    return out;
}

int invoke(const char* request_json, char** out_response_json) {
    if (!request_json || !out_response_json) {
        box::set_error("network.url: null argument");
        return BOX_ERR_ARGS;
    }
    std::string err;
    Value req = Value::parse(request_json, &err);
    if (!err.empty()) {
        box::set_error("network.url: 请求不是合法 JSON: " + err);
        return BOX_ERR_ARGS;
    }
    Value resp = Value::object();
    resp.set("ok", true);
    const Value* text = req.find("text");
    if (!text || !text->is_string() || text->as_string().empty())
        return fail(&resp, "缺少非空字符串参数 text", out_response_json);

    std::string s = text->as_string();
    // 无 scheme：协议输出默认 https（不参与后续拆解，避免命中 // 里的斜杠）
    size_t scheme_sep = s.find("://");
    bool has_scheme = false;
    if (scheme_sep != std::string::npos && scheme_sep > 0 &&
        s.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789+-.") ==
            scheme_sep) {
        resp.set("protocol", s.substr(0, scheme_sep));
        has_scheme = true;
        s = s.substr(scheme_sep + 3);
    } else {
        resp.set("protocol", "https");
    }
    resp.set("scheme_added", !has_scheme);

    // fragment
    std::string fragment;
    const size_t hash = s.find('#');
    if (hash != std::string::npos) {
        fragment = s.substr(hash + 1);
        s = s.substr(0, hash);
    }
    // query
    std::string query_raw;
    const size_t qmark = s.find('?');
    if (qmark != std::string::npos) {
        query_raw = s.substr(qmark + 1);
        s = s.substr(0, qmark);
    }
    // path
    std::string path;
    const size_t slash = s.find('/');
    if (slash != std::string::npos) {
        path = s.substr(slash);
        s = s.substr(0, slash);
    }
    // userinfo@host:port
    std::string userinfo, hostport = s;
    const size_t at = hostport.rfind('@');
    if (at != std::string::npos) {
        userinfo = hostport.substr(0, at);
        hostport = hostport.substr(at + 1);
    }
    // IPv6 [host]:port
    std::string host, port;
    bool has_port = false;
    if (!hostport.empty() && hostport[0] == '[') {
        const size_t close = hostport.find(']');
        if (close == std::string::npos)
            return fail(&resp, "IPv6 字面量缺少右方括号", out_response_json);
        host = hostport.substr(1, close - 1);
        if (close + 1 < hostport.size()) {
            if (hostport[close + 1] != ':')
                return fail(&resp, "方括号后应为端口", out_response_json);
            port = hostport.substr(close + 2);
            has_port = true;
        }
    } else {
        const size_t first_colon = hostport.find(':');
        const size_t colon = hostport.rfind(':');
        if (colon != std::string::npos && first_colon != colon)
            return fail(&resp, "IPv6 地址需要方括号包裹（如 [::1]:8080）", out_response_json);
        if (colon != std::string::npos) {
            host = hostport.substr(0, colon);
            port = hostport.substr(colon + 1);
            has_port = true;
        } else {
            host = hostport;
        }
    }
    if (host.empty()) return fail(&resp, "URL 缺少 host", out_response_json);
    long long port_value = 0;
    if (has_port) {
        if (port.empty() || port.find_first_not_of("0123456789") != std::string::npos ||
            port.size() > 5 || !box::numparse::parse_int(port, &port_value) || port_value > 65535)
            return fail(&resp, "端口必须是 0-65535 的数字：" + port, out_response_json);
    }

    std::string protocol;
    if (const Value* v = resp.find("protocol")) protocol = v->as_string();
    resp.set("host", host);
    if (has_port) resp.set("port", double(port_value));
    resp.set("port_defaulted", !has_port);
    if (!has_port) {
        if (protocol == "http") resp.set("port", double(80));
        else if (protocol == "https") resp.set("port", double(443));
    }
    if (!userinfo.empty()) resp.set("userinfo", userinfo);
    resp.set("path", path.empty() ? "/" : path);
    if (!fragment.empty()) resp.set("hash", "#" + fragment);

    if (!query_raw.empty()) {
        Value pairs = Value::array();
        size_t pos = 0;
        while (pos <= query_raw.size()) {
            size_t amp = query_raw.find('&', pos);
            if (amp == std::string::npos) amp = query_raw.size();
            const std::string part = query_raw.substr(pos, amp - pos);
            pos = amp + 1;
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
            pairs.push(std::move(pair));
        }
        resp.set("query", std::move(pairs));
    }

    *out_response_json = box::dup_cstr(resp.dump());
    return *out_response_json ? BOX_OK : BOX_ERR_INTERNAL;
}

static const box::Module box_module_network_url = {
    "network.url",
    "network",
    "URL 解析",
    R"([{"name":"text","type":"string","required":true,"multiline":true,"placeholder":"要拆解的 URL（无协议默认 https）"}])",
    R"({"type":"json-tree"})",
    &invoke,
};

BOX_REGISTER_MODULE(box_module_network_url)

} // namespace

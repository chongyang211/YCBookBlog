// devtools.json —— JSON 工具箱（nlohmann/json 实现）：格式化/压缩/校验/转义/统计
// 替换自 yyjson 版本（方案 D2 按用户拍板切换）：键序默认保留（ordered_json）；
// sort_keys 经 std::map 重建实现；超出 uint64 的整数不再保留原文文本；无 JSON5 宽松读
#include "abi/registry.hpp"
#include "box/box.h"
#include "support/json.hpp"
#include "third_party/nlohmann/json.hpp"

#include <functional>
#include <map>
#include <string>

namespace {

using box::json::Value;
using nlohmann::ordered_json;

/* 严格解析；失败时 err 为 nlohmann 的 parse_error 详情（含行列位置） */
ordered_json parse_strict(const std::string& text, std::string* err) {
    try {
        return ordered_json::parse(text);
    } catch (const ordered_json::parse_error& e) {
        *err = e.what();
        return ordered_json();
    }
}

/* 递归重建：对象键按字节序排序（ordered_json 不带排序写旗标） */
ordered_json sort_copy(const ordered_json& j) {
    if (j.is_object()) {
        std::map<std::string, ordered_json> sorted;
        for (const auto& [k, v] : j.items()) sorted.emplace(k, v);
        ordered_json out = ordered_json::object();
        for (const auto& [k, v] : sorted) out[k] = v; // 插入序 = 字节序
        return out;
    }
    if (j.is_array()) {
        ordered_json out = ordered_json::array();
        for (const auto& v : j) out.push_back(sort_copy(v));
        return out;
    }
    return j;
}

int invoke(const char* request_json, char** out_response_json) {
    if (!request_json || !out_response_json) {
        box::set_error("devtools.json: null argument");
        return BOX_ERR_ARGS;
    }
    std::string err;
    Value req = Value::parse(request_json, &err);
    if (!err.empty()) {
        box::set_error("devtools.json: 请求不是合法 JSON: " + err);
        return BOX_ERR_ARGS;
    }
    const Value* text = req.find("text");
    if (!text || !text->is_string()) {
        box::set_error("devtools.json: 缺少字符串参数 text");
        return BOX_ERR_ARGS;
    }
    std::string op = "pretty";
    if (const Value* v = req.find("op")) op = v->as_string();
    int indent = 2;
    if (const Value* v = req.find("indent")) indent = int(v->as_number(2));
    if (indent < 0) indent = 0;
    if (indent > 8) indent = 8;
    const bool lenient = req.find("lenient") && req.find("lenient")->as_bool();
    const bool sort_keys = req.find("sort_keys") && req.find("sort_keys")->as_bool();

    Value resp = Value::object();
    resp.set("ok", true);
    resp.set("op", op);

    if (op == "escape") {
        // 与文档无关：把任意文本变成 JSON 字符串字面量
        std::string out = "\"";
        static const char* k_hex = "0123456789abcdef";
        for (unsigned char c : text->as_string()) {
            switch (c) {
            case '"': out += "\\\""; break;
            case '\\': out += "\\\\"; break;
            case '\n': out += "\\n"; break;
            case '\r': out += "\\r"; break;
            case '\t': out += "\\t"; break;
            case '\b': out += "\\b"; break;
            case '\f': out += "\\f"; break;
            default:
                if (c < 0x20) {
                    out += "\\u00";
                    out.push_back(k_hex[c >> 4]);
                    out.push_back(k_hex[c & 0xF]);
                } else {
                    out.push_back(char(c));
                }
            }
        }
        out += "\"";
        resp.set("text", out);
        *out_response_json = box::dup_cstr(resp.dump());
        return *out_response_json ? BOX_OK : BOX_ERR_INTERNAL;
    }
    if (op == "unescape") {
        // 输入必须是一个 JSON 字符串字面量
        std::string perr;
        const ordered_json j = parse_strict(text->as_string(), &perr);
        if (!perr.empty()) {
            resp.set("ok", false);
            resp.set("valid", false);
            resp.set("error", perr);
            *out_response_json = box::dup_cstr(resp.dump());
            return *out_response_json ? BOX_OK : BOX_ERR_INTERNAL;
        }
        if (!j.is_string()) {
            resp.set("ok", false);
            resp.set("valid", false);
            resp.set("error", "输入必须是一个 JSON 字符串字面量（带引号）");
            *out_response_json = box::dup_cstr(resp.dump());
            return *out_response_json ? BOX_OK : BOX_ERR_INTERNAL;
        }
        resp.set("valid", true);
        resp.set("text", j.get<std::string>());
        *out_response_json = box::dup_cstr(resp.dump());
        return *out_response_json ? BOX_OK : BOX_ERR_INTERNAL;
    }

    // 其余操作都要求文档合法
    std::string perr;
    const ordered_json doc = parse_strict(text->as_string(), &perr);
    if (!perr.empty()) {
        resp.set("ok", false);
        resp.set("valid", false);
        resp.set("error", lenient
                              ? perr + "（JSON5 宽松读已随解析库切换下线，当前仅支持严格 JSON）"
                              : perr);
        *out_response_json = box::dup_cstr(resp.dump());
        return *out_response_json ? BOX_OK : BOX_ERR_INTERNAL;
    }
    resp.set("valid", true);

    if (op == "validate") {
        // 只报校验通过
    } else if (op == "pretty" || op == "minify") {
        const ordered_json out = sort_keys ? sort_copy(doc) : doc;
        resp.set("text", op == "pretty" ? out.dump(indent) : out.dump());
    } else if (op == "stats") {
        size_t keys = 0, arrays = 0, objects = 0, strings = 0, numbers = 0, bools = 0,
               nulls = 0, max_depth = 0, nodes = 0;
        // 递归遍历：值自身的嵌套层级记为 depth（根对象为 1）；nodes 为全部节点总数
        const std::function<void(const ordered_json&, size_t)> walk =
            [&](const ordered_json& v, size_t depth) {
                nodes++;
                if (depth > max_depth) max_depth = depth;
                if (v.is_object()) {
                    objects++;
                    for (const auto& [k, item] : v.items()) {
                        (void)k;
                        keys++;
                        walk(item, depth + 1);
                    }
                } else if (v.is_array()) {
                    arrays++;
                    for (const auto& item : v) walk(item, depth + 1);
                } else if (v.is_string()) strings++;
                else if (v.is_number()) numbers++;
                else if (v.is_boolean()) bools++;
                else if (v.is_null()) nulls++;
            };
        walk(doc, 1);
        size_t chars = 0;
        for (unsigned char c : text->as_string())
            if ((c & 0xC0) != 0x80) chars++; // UTF-8 码点数
        Value st = Value::object();
        st.set("bytes", int64_t(text->as_string().size()));
        st.set("chars", int64_t(chars));
        st.set("nodes", int64_t(nodes));
        st.set("keys", int64_t(keys));
        st.set("max_depth", int64_t(max_depth));
        st.set("objects", int64_t(objects));
        st.set("arrays", int64_t(arrays));
        st.set("strings", int64_t(strings));
        st.set("numbers", int64_t(numbers));
        st.set("bools", int64_t(bools));
        st.set("nulls", int64_t(nulls));
        resp.set("stats", std::move(st));
    } else {
        resp.set("ok", false);
        resp.set("error", "不支持的操作 '" + op +
                              "'（可选：pretty / minify / validate / escape / unescape / stats）");
        *out_response_json = box::dup_cstr(resp.dump());
        return *out_response_json ? BOX_OK : BOX_ERR_INTERNAL;
    }

    *out_response_json = box::dup_cstr(resp.dump());
    return *out_response_json ? BOX_OK : BOX_ERR_INTERNAL;
}

static const box::Module box_module_json = {
    "devtools.json",
    "devtools",
    "JSON 工具箱",
    R"([{"name":"text","type":"string","multiline":true,"required":true},
        {"name":"op","type":"string","options":["pretty","minify","validate","escape","unescape","stats"],"default":"pretty"},
        {"name":"indent","type":"int","min":0,"max":8,"default":2},
        {"name":"sort_keys","type":"bool","default":false},
        {"name":"lenient","type":"bool","default":false}])",
    R"({"type":"string","copyable":true})",
    &invoke,
    R"({"workspace":"json-lab"})", // manifest v2：前端按此把 devtools.json 分派到 JSON 实验室工作台
};

BOX_REGISTER_MODULE(box_module_json)

} // namespace

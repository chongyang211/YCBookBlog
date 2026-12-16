// devtools.regex —— 正则测试：匹配列表 / 分组捕获 / 替换预览（std::regex ECMAScript）
#include "abi/registry.hpp"
#include "box/box.h"
#include "support/json.hpp"

#include <regex>
#include <string>
#include <vector>

namespace {

using box::json::Value;

std::regex::flag_type parse_flags(const Value* flags, std::string* err) {
    std::regex::flag_type f = std::regex_constants::ECMAScript;
    if (!flags || !flags->is_string()) return f;
    for (char c : flags->as_string()) {
        switch (c) {
        case 'i': f |= std::regex_constants::icase; break;
        case 'm': f |= std::regex_constants::multiline; break;
        case 'g': break; // 全局匹配是默认行为
        case ' ':
        case ',': break;
        default:
            *err = std::string("不支持的旗标 '") + c + "'（可选：i / m / g）";
            return f;
        }
    }
    return f;
}

int invoke(const char* request_json, char** out_response_json) {
    if (!request_json || !out_response_json) {
        box::set_error("devtools.regex: null argument");
        return BOX_ERR_ARGS;
    }
    std::string err;
    Value req = Value::parse(request_json, &err);
    if (!err.empty()) {
        box::set_error("devtools.regex: 请求不是合法 JSON: " + err);
        return BOX_ERR_ARGS;
    }
    const Value* pattern = req.find("pattern");
    const Value* text = req.find("text");
    if (!pattern || !pattern->is_string() || !text || !text->is_string()) {
        box::set_error("devtools.regex: 缺少字符串参数 pattern / text");
        return BOX_ERR_ARGS;
    }

    std::string ferr;
    const std::regex::flag_type flags = parse_flags(req.find("flags"), &ferr);
    if (!ferr.empty()) {
        Value resp = Value::object();
        resp.set("ok", false);
        resp.set("error", ferr);
        *out_response_json = box::dup_cstr(resp.dump());
        return *out_response_json ? BOX_OK : BOX_ERR_INTERNAL;
    }

    std::regex re;
    try {
        re.assign(pattern->as_string(), flags);
    } catch (const std::regex_error& e) {
        Value resp = Value::object();
        resp.set("ok", false);
        resp.set("error", std::string("正则编译失败：") + e.what());
        *out_response_json = box::dup_cstr(resp.dump());
        return *out_response_json ? BOX_OK : BOX_ERR_INTERNAL;
    }

    Value resp = Value::object();
    resp.set("ok", true);

    // 匹配列表（含分组），上限 200 条防极端输出膨胀
    Value matches = Value::array();
    const std::string& s = text->as_string();
    auto begin = std::sregex_iterator(s.begin(), s.end(), re);
    const auto end = std::sregex_iterator();
    size_t count = 0;
    bool truncated = false;
    for (auto it = begin; it != end; ++it, ++count) {
        if (count >= 200) {
            truncated = true;
            break;
        }
        Value m = Value::object();
        m.set("match", it->str(0));
        m.set("index", int64_t(static_cast<size_t>(it->position(0))));
        Value groups = Value::array();
        for (size_t g = 1; g < it->size(); g++) groups.push(Value(it->str(g)));
        m.set("groups", std::move(groups));
        matches.push(std::move(m));
    }
    resp.set("count", int64_t(matches.items().size()));
    if (truncated) {
        resp.set("truncated", true);
        resp.set("note", "仅展示前 200 处匹配");
    }
    resp.set("matches", std::move(matches));

    // 替换预览：$1 等分组引用语义与 ECMAScript 一致
    if (const Value* r = req.find("replace"); r && r->is_string()) {
        resp.set("replaced", std::regex_replace(s, re, r->as_string()));
    }
    *out_response_json = box::dup_cstr(resp.dump());
    return *out_response_json ? BOX_OK : BOX_ERR_INTERNAL;
}

static const box::Module box_module_regex = {
    "devtools.regex",
    "devtools",
    "正则测试",
    R"([{"name":"pattern","type":"string","required":true},
        {"name":"text","type":"string","multiline":true,"required":true},
        {"name":"flags","type":"string"},
        {"name":"replace","type":"string"}])",
    R"({"type":"regex"})",
    &invoke,
};

BOX_REGISTER_MODULE(box_module_regex)

} // namespace

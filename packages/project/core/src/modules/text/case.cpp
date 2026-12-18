// text.case —— 命名风格转换：camelCase / PascalCase / snake_case / kebab-case / CONSTANT_CASE
// 支持多行批量（每行一个标识符），自动识别源风格
#include "abi/registry.hpp"
#include "box/box.h"
#include "support/json.hpp"

#include <cctype>
#include <string>
#include <vector>

namespace {

using box::json::Value;

/* 是否目标风格名 */
bool valid_style(const std::string& s) {
    return s == "camel" || s == "pascal" || s == "snake" || s == "kebab" ||
           s == "constant";
}

/* 把一个标识符切成小写词序列：分隔符（_ - 空白）与大小写边界都断词 */
std::vector<std::string> tokenize(const std::string& id) {
    std::vector<std::string> words;
    std::string cur;
    auto flush = [&]() {
        if (!cur.empty()) {
            for (char& c : cur) c = char(std::tolower(static_cast<unsigned char>(c)));
            words.push_back(cur);
            cur.clear();
        }
    };
    auto is_sep = [](char c) { return c == '_' || c == '-' || c == ' ' || c == '\t' ||
                                       c == '.'; };
    auto is_up = [](char c) { return c >= 'A' && c <= 'Z'; };
    auto is_lo = [](char c) { return c >= 'a' && c <= 'z'; };

    for (size_t i = 0; i < id.size(); i++) {
        const char c = id[i];
        if (is_sep(c)) {
            flush();
            continue;
        }
        if (is_up(c)) {
            // 大写边界：前一字符非大写即断词；连续大写后跟小写（HTTPServer → HTTP Server）也断
            const char prev = cur.empty() ? '\0' : cur.back();
            const bool prev_is_upper = is_up(prev);
            const bool next_is_lower = i + 1 < id.size() && is_lo(id[i + 1]);
            if (!cur.empty() && (!prev_is_upper || next_is_lower)) flush();
            cur.push_back(c);
        } else {
            // 小写或数字：数字前若已有字母词则接上（parse2 → parse2）
            cur.push_back(c);
        }
    }
    flush();
    return words;
}

/* 源风格识别：kebab / snake / constant / pascal / camel / lower / unknown */
std::string detect(const std::string& id) {
    bool has_dash = false, has_under = false, has_upper = false, has_lower = false;
    for (char c : id) {
        if (c == '-') has_dash = true;
        else if (c == '_') has_under = true;
        else if (c >= 'A' && c <= 'Z') has_upper = true;
        else if (c >= 'a' && c <= 'z') has_lower = true;
    }
    if (has_dash) return "kebab";
    if (has_under) return has_lower ? "snake" : "constant";
    if (!has_upper && has_lower) return "lower";
    if (has_upper && !has_lower) return "upper";
    if (has_upper && has_lower)
        return id.empty() || !(id[0] >= 'A' && id[0] <= 'Z') ? "camel" : "pascal";
    return "unknown";
}

/* 词序列 → 目标风格字符串（词已全小写） */
std::string to_upper_copy(const std::string& w);
std::string join_words(const std::vector<std::string>& words, const std::string& style) {
    auto cap = [](const std::string& w) {
        std::string r = w;
        if (!r.empty() && r[0] >= 'a' && r[0] <= 'z') r[0] = char(r[0] - 'a' + 'A');
        return r;
    };
    if (style == "camel") {
        std::string out;
        for (size_t i = 0; i < words.size(); i++)
            out += i == 0 ? words[0] : cap(words[i]);
        return out;
    }
    if (style == "pascal") {
        std::string out;
        for (const std::string& w : words) out += cap(w);
        return out;
    }
    std::string sep = style == "kebab" ? "-" : "_";
    std::string out;
    for (size_t i = 0; i < words.size(); i++) {
        if (i) out += sep;
        out += style == "constant" ? to_upper_copy(words[i]) : words[i];
    }
    return out;
}

std::string to_upper_copy(const std::string& w) {
    std::string r = w;
    for (char& c : r) c = char(std::toupper(static_cast<unsigned char>(c)));
    return r;
}

int invoke(const char* request_json, char** out_response_json) {
    if (!request_json || !out_response_json) {
        box::set_error("text.case: null argument");
        return BOX_ERR_ARGS;
    }
    std::string err;
    Value req = Value::parse(request_json, &err);
    if (!err.empty()) {
        box::set_error("text.case: 请求不是合法 JSON: " + err);
        return BOX_ERR_ARGS;
    }
    const Value* text = req.find("text");
    if (!text || !text->is_string()) {
        box::set_error("text.case: 缺少字符串参数 text");
        return BOX_ERR_ARGS;
    }
    std::string style = "snake";
    if (const Value* v = req.find("style"); v && v->is_string()) style = v->as_string();
    if (!valid_style(style)) {
        Value r = Value::object();
        r.set("ok", false);
        r.set("error", "不支持的命名风格 " + style +
                       "（可选 camel/pascal/snake/kebab/constant）");
        *out_response_json = box::dup_cstr(r.dump());
        return *out_response_json ? BOX_OK : BOX_ERR_INTERNAL;
    }

    const std::string& s = text->as_string();
    Value items = Value::array();
    std::string joined;
    int64_t count = 0;
    size_t start = 0;
    while (start <= s.size()) {
        size_t end = s.find('\n', start);
        if (end == std::string::npos) end = s.size();
        std::string line = s.substr(start, end - start);
        // 去首尾空白与 \r
        while (!line.empty() && (line.front() == ' ' || line.front() == '\t' ||
                                 line.front() == '\r'))
            line.erase(line.begin());
        while (!line.empty() && (line.back() == ' ' || line.back() == '\t' ||
                                 line.back() == '\r'))
            line.pop_back();
        if (!line.empty()) {
            const std::vector<std::string> words = tokenize(line);
            if (words.empty()) {
                Value r = Value::object();
                r.set("ok", false);
                r.set("error", "第 " + std::to_string(count + 1) +
                               " 个标识符无法解析：" + line);
                *out_response_json = box::dup_cstr(r.dump());
                return *out_response_json ? BOX_OK : BOX_ERR_INTERNAL;
            }
            const std::string result = join_words(words, style);
            Value item = Value::object();
            item.set("input", line);
            item.set("detected", detect(line));
            item.set("result", result);
            items.push(std::move(item));
            if (count) joined += "\n";
            joined += result;
            count++;
        }
        if (end == s.size()) break;
        start = end + 1;
    }

    if (count == 0) {
        Value r = Value::object();
        r.set("ok", false);
        r.set("error", "输入为空，请提供至少一个标识符");
        *out_response_json = box::dup_cstr(r.dump());
        return *out_response_json ? BOX_OK : BOX_ERR_INTERNAL;
    }

    Value resp = Value::object();
    resp.set("ok", true);
    resp.set("style", style);
    resp.set("count", count);
    resp.set("items", std::move(items));
    resp.set("text", joined);
    *out_response_json = box::dup_cstr(resp.dump());
    return *out_response_json ? BOX_OK : BOX_ERR_INTERNAL;
}

static const box::Module box_module_case = {
    "text.case",
    "text",
    "命名风格转换",
    R"([{"name":"text","type":"string","multiline":true,"required":true},
        {"name":"style","type":"string","options":["camel","pascal","snake","kebab","constant"],"default":"snake"}])",
    R"({"type":"string","copyable":true})",
    &invoke,
};

BOX_REGISTER_MODULE(box_module_case)

} // namespace

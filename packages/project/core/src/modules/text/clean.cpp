// text.clean —— 文本批量清洗：trim / 去空行 / 正则删行 / 去重 / 排序 组合管线
// 管线固定顺序：拆行 → trim → 正则删行 → 去空行 → 去重（保序）→ 排序
#include "abi/registry.hpp"
#include "box/box.h"
#include "support/json.hpp"

#include <algorithm>
#include <memory>
#include <regex>
#include <set>
#include <string>
#include <vector>

namespace {

using box::json::Value;

std::string trim_line(const std::string& s) {
    size_t b = 0, e = s.size();
    while (b < e && (s[b] == ' ' || s[b] == '\t' || s[b] == '\r')) b++;
    while (e > b && (s[e - 1] == ' ' || s[e - 1] == '\t' || s[e - 1] == '\r')) e--;
    return s.substr(b, e - b);
}

bool valid_sort(const std::string& s) {
    return s == "none" || s == "asc" || s == "desc" || s == "length_asc" || s == "length_desc";
}

int invoke(const char* request_json, char** out_response_json) {
    if (!request_json || !out_response_json) {
        box::set_error("text.clean: null argument");
        return BOX_ERR_ARGS;
    }
    std::string err;
    Value req = Value::parse(request_json, &err);
    if (!err.empty()) {
        box::set_error("text.clean: 请求不是合法 JSON: " + err);
        return BOX_ERR_ARGS;
    }
    const Value* text = req.find("text");
    if (!text || !text->is_string()) {
        box::set_error("text.clean: 缺少字符串参数 text");
        return BOX_ERR_ARGS;
    }
    bool do_trim = true;
    if (const Value* v = req.find("trim"); v && v->is_bool()) do_trim = v->as_bool();
    bool remove_empty = false;
    if (const Value* v = req.find("remove_empty"); v && v->is_bool()) remove_empty = v->as_bool();
    bool unique = false;
    if (const Value* v = req.find("unique"); v && v->is_bool()) unique = v->as_bool();
    std::string sort = "none";
    if (const Value* v = req.find("sort"); v && v->is_string()) sort = v->as_string();
    if (!valid_sort(sort)) {
        Value r = Value::object();
        r.set("ok", false);
        r.set("error", "不支持的排序方式 " + sort +
                       "（可选 none/asc/desc/length_asc/length_desc）");
        *out_response_json = box::dup_cstr(r.dump());
        return *out_response_json ? BOX_OK : BOX_ERR_INTERNAL;
    }
    std::string remove_regex_src;
    if (const Value* v = req.find("remove_regex"); v && v->is_string()) remove_regex_src = v->as_string();

    // 非法正则提前报错（用户输入级：ok=false JSON）
    std::unique_ptr<std::regex> re;
    if (!remove_regex_src.empty()) {
        try {
            re = std::make_unique<std::regex>(remove_regex_src, std::regex_constants::ECMAScript);
        } catch (const std::regex_error& e) {
            Value r = Value::object();
            r.set("ok", false);
            r.set("error", std::string("正则表达式无效：") + e.what());
            *out_response_json = box::dup_cstr(r.dump());
            return *out_response_json ? BOX_OK : BOX_ERR_INTERNAL;
        }
    }

    // 拆行
    const std::string& s = text->as_string();
    std::vector<std::string> lines;
    size_t start = 0;
    while (start <= s.size()) {
        size_t end = s.find('\n', start);
        if (end == std::string::npos) end = s.size();
        lines.push_back(s.substr(start, end - start));
        if (end == s.size()) break;
        start = end + 1;
    }
    const size_t count_in = lines.size();

    size_t removed_empty = 0, removed_dup = 0, removed_regex = 0;
    std::vector<std::string> out;
    std::set<std::string> seen;
    for (std::string line : lines) {
        if (do_trim) line = trim_line(line);
        if (re && std::regex_search(line, *re)) {
            removed_regex++;
            continue;
        }
        if (remove_empty && line.empty()) {
            removed_empty++;
            continue;
        }
        if (unique && !seen.insert(line).second) {
            removed_dup++;
            continue;
        }
        out.push_back(line);
    }

    if (sort == "asc") std::sort(out.begin(), out.end());
    else if (sort == "desc") std::sort(out.rbegin(), out.rend());
    else if (sort == "length_asc")
        std::stable_sort(out.begin(), out.end(), [](const std::string& a, const std::string& b) {
            return a.size() < b.size();
        });
    else if (sort == "length_desc")
        std::stable_sort(out.begin(), out.end(), [](const std::string& a, const std::string& b) {
            return a.size() > b.size();
        });

    std::string joined;
    for (size_t i = 0; i < out.size(); i++) {
        if (i) joined += "\n";
        joined += out[i];
    }

    Value resp = Value::object();
    resp.set("ok", true);
    resp.set("count_in", int64_t(count_in));
    resp.set("count_out", int64_t(out.size()));
    Value removed = Value::object();
    removed.set("empty", int64_t(removed_empty));
    removed.set("duplicate", int64_t(removed_dup));
    removed.set("regex", int64_t(removed_regex));
    resp.set("removed", std::move(removed));
    resp.set("text", joined);
    *out_response_json = box::dup_cstr(resp.dump());
    return *out_response_json ? BOX_OK : BOX_ERR_INTERNAL;
}

static const box::Module box_module_clean = {
    "text.clean",
    "text",
    "文本批量清洗",
    R"([{"name":"text","type":"string","multiline":true,"required":true},
        {"name":"trim","type":"bool","default":true},
        {"name":"remove_empty","type":"bool","default":false},
        {"name":"unique","type":"bool","default":false},
        {"name":"sort","type":"string","options":["none","asc","desc","length_asc","length_desc"],"default":"none"},
        {"name":"remove_regex","type":"string","required":false,"placeholder":"正则匹配的行将被删除（留空跳过）"}])",
    R"({"type":"string","copyable":true})",
    &invoke,
};

BOX_REGISTER_MODULE(box_module_clean)

} // namespace

// devtools.json.diff —— 两份 JSON 的结构化差异（路径级增/删/改清单，nlohmann/json 实现）
#include "abi/registry.hpp"
#include "box/box.h"
#include "support/json.hpp"
#include "third_party/nlohmann/json.hpp"

#include <string>
#include <vector>

namespace {

using box::json::Value;
using nlohmann::ordered_json;

constexpr size_t k_snippet_max = 160;

/* 值的单行 JSON 快照（截断） */
std::string snippet(const ordered_json& v) {
    std::string out = v.dump();
    if (out.size() > k_snippet_max) out = out.substr(0, k_snippet_max) + "…";
    return out;
}

struct Change {
    std::string path;
    std::string kind; // added | removed | changed
    std::string from;
    std::string to;
};

/* 两标量是否等价：nlohmann 的 == 对数字做跨类型数值比较（1 == 1.0） */
bool val_equal(const ordered_json& a, const ordered_json& b) {
    if (a.is_object() || a.is_array() || b.is_object() || b.is_array()) return false;
    if (a.type() != b.type()) {
        // 数字与数字跨整型/浮型也算数值比较
        return a.is_number() && b.is_number() && a == b;
    }
    return a == b;
}

void walk(const ordered_json& a, const ordered_json& b, const std::string& path,
          std::vector<Change>& out) {
    if (a.is_object() && b.is_object()) {
        // A 的键：有则递归，无则 removed
        for (const auto& [k, va] : a.items()) {
            const std::string child = path + "." + k;
            if (b.contains(k)) walk(va, b.at(k), child, out);
            else out.push_back({child, "removed", snippet(va), "(无)"});
        }
        // B 独有的键
        for (const auto& [k, vb] : b.items())
            if (!a.contains(k))
                out.push_back({path + "." + k, "added", "(无)", snippet(vb)});
        return;
    }
    if (a.is_array() && b.is_array()) {
        const size_t na = a.size(), nb = b.size();
        const size_t common = na < nb ? na : nb;
        for (size_t i = 0; i < common; i++)
            walk(a[i], b[i], path + "[" + std::to_string(i) + "]", out);
        for (size_t i = common; i < na; i++)
            out.push_back({path + "[" + std::to_string(i) + "]", "removed",
                           snippet(a[i]), "(无)"});
        for (size_t i = common; i < nb; i++)
            out.push_back({path + "[" + std::to_string(i) + "]", "added", "(无)",
                           snippet(b[i])});
        return;
    }
    // 标量对标量，或容器对标量（类型不匹配按整值替换）
    if (a.type() == b.type() || (a.is_number() && b.is_number())) {
        if (val_equal(a, b)) return;
        out.push_back({path, "changed", snippet(a), snippet(b)});
        return;
    }
    out.push_back({path, "changed", snippet(a), snippet(b)});
}

/* 严格解析；失败时 err 为 parse_error 详情 */
bool parse_doc(const std::string& text, ordered_json* out, std::string* err) {
    try {
        *out = ordered_json::parse(text);
        return true;
    } catch (const ordered_json::parse_error& e) {
        *err = e.what();
        return false;
    }
}

int invoke(const char* request_json, char** out_response_json) {
    if (!request_json || !out_response_json) {
        box::set_error("devtools.json.diff: null argument");
        return BOX_ERR_ARGS;
    }
    std::string err;
    Value req = Value::parse(request_json, &err);
    if (!err.empty()) {
        box::set_error("devtools.json.diff: 请求不是合法 JSON: " + err);
        return BOX_ERR_ARGS;
    }
    const Value* a_text = req.find("a");
    const Value* b_text = req.find("b");
    if (!a_text || !a_text->is_string() || !b_text || !b_text->is_string()) {
        box::set_error("devtools.json.diff: 缺少字符串参数 a / b");
        return BOX_ERR_ARGS;
    }

    ordered_json da, db;
    std::string aerr, berr;
    const bool a_ok = parse_doc(a_text->as_string(), &da, &aerr);
    const bool b_ok = parse_doc(b_text->as_string(), &db, &berr);
    Value resp = Value::object();
    resp.set("ok", true);
    if (!a_ok || !b_ok) {
        resp.set("valid", false);
        resp.set("error", !a_ok ? "A 不是合法 JSON：" + aerr : "B 不是合法 JSON：" + berr);
        *out_response_json = box::dup_cstr(resp.dump());
        return *out_response_json ? BOX_OK : BOX_ERR_INTERNAL;
    }

    std::vector<Change> changes;
    walk(da, db, "$", changes);
    size_t added = 0, removed = 0, changed = 0;
    Value arr = Value::array();
    for (const auto& c : changes) {
        if (c.kind == "added") added++;
        else if (c.kind == "removed") removed++;
        else changed++;
        Value item = Value::object();
        item.set("path", c.path);
        item.set("kind", c.kind);
        item.set("from", c.from);
        item.set("to", c.to);
        arr.push(std::move(item));
    }
    Value counts = Value::object();
    counts.set("added", int64_t(added));
    counts.set("removed", int64_t(removed));
    counts.set("changed", int64_t(changed));
    resp.set("valid", true);
    resp.set("same", changes.empty());
    resp.set("counts", std::move(counts));
    resp.set("changes", std::move(arr));
    *out_response_json = box::dup_cstr(resp.dump());
    return *out_response_json ? BOX_OK : BOX_ERR_INTERNAL;
}

static const box::Module box_module_json_diff = {
    "devtools.json.diff",
    "devtools",
    "JSON 对比",
    R"([{"name":"a","type":"string","multiline":true,"required":true},
        {"name":"b","type":"string","multiline":true,"required":true}])",
    R"({"type":"json_diff"})",
    &invoke,
    // 收敛进 JSON 工具箱（json-lab「对比」操作）
    R"({"hidden":true})",
};

BOX_REGISTER_MODULE(box_module_json_diff)

} // namespace

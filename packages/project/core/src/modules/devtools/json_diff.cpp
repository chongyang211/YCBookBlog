// devtools.json.diff —— 两份 JSON 的结构化差异（路径级增/删/改清单，yyjson 实现）
#include "abi/registry.hpp"
#include "box/box.h"
#include "support/json.hpp"
#include "third_party/yyjson/yyjson.h"

#include <cstdlib>
#include <string>
#include <vector>

namespace {

using box::json::Value;

constexpr size_t k_snippet_max = 160;

/* 值的单行 JSON 快照（截断） */
std::string snippet(yyjson_val* v) {
    if (!v) return "(无)";
    char* s = yyjson_val_write(v, 0, nullptr);
    if (!s) return "(不可序列化)";
    std::string out = s;
    free(s);
    if (out.size() > k_snippet_max) out = out.substr(0, k_snippet_max) + "…";
    return out;
}

struct Change {
    std::string path;
    std::string kind; // added | removed | changed
    std::string from;
    std::string to;
};

/* 两值是否等价：AS_RAW 读入下数字都是 RAW 类型，先比原文再退回数值比较 */
bool val_equal(yyjson_val* a, yyjson_val* b) {
    if (yyjson_is_raw(a) && yyjson_is_raw(b)) {
        const char* ra = yyjson_get_raw(a);
        const char* rb = yyjson_get_raw(b);
        if (ra && rb && std::string(ra) == std::string(rb)) return true;
        return std::strtod(ra ? ra : "", nullptr) == std::strtod(rb ? rb : "", nullptr);
    }
    if (yyjson_is_num(a) && yyjson_is_num(b)) {
        return yyjson_get_num(a) == yyjson_get_num(b);
    }
    if (yyjson_get_tag(a) != yyjson_get_tag(b)) return false;
    if (yyjson_is_str(a)) return std::string(yyjson_get_str(a)) == std::string(yyjson_get_str(b));
    if (yyjson_is_bool(a)) return yyjson_get_bool(a) == yyjson_get_bool(b);
    if (yyjson_is_null(a)) return true;
    return false; // 容器在 walk 里单独处理，不会走到这里
}

void walk(yyjson_val* a, yyjson_val* b, const std::string& path, std::vector<Change>& out) {
    const bool a_obj = yyjson_is_obj(a), b_obj = yyjson_is_obj(b);
    const bool a_arr = yyjson_is_arr(a), b_arr = yyjson_is_arr(b);
    if (a_obj && b_obj) {
        // A 的键：有则递归，无则 removed
        size_t idx, max;
        yyjson_val *key, *val;
        yyjson_obj_foreach(a, idx, max, key, val) {
            const std::string k = yyjson_get_str(key);
            yyjson_val* other = yyjson_obj_get(b, k.c_str());
            const std::string child = path + "." + k;
            if (other) walk(val, other, child, out);
            else out.push_back({child, "removed", snippet(val), "(无)"});
        }
        // B 独有的键
        yyjson_obj_foreach(b, idx, max, key, val) {
            const std::string k = yyjson_get_str(key);
            if (!yyjson_obj_get(a, k.c_str()))
                out.push_back({path + "." + k, "added", "(无)", snippet(val)});
        }
        return;
    }
    if (a_arr && b_arr) {
        const size_t na = yyjson_arr_size(a), nb = yyjson_arr_size(b);
        const size_t common = na < nb ? na : nb;
        for (size_t i = 0; i < common; i++)
            walk(yyjson_arr_get(a, i), yyjson_arr_get(b, i),
                 path + "[" + std::to_string(i) + "]", out);
        for (size_t i = common; i < na; i++)
            out.push_back({path + "[" + std::to_string(i) + "]", "removed",
                           snippet(yyjson_arr_get(a, i)), "(无)"});
        for (size_t i = common; i < nb; i++)
            out.push_back({path + "[" + std::to_string(i) + "]", "added", "(无)",
                           snippet(yyjson_arr_get(b, i))});
        return;
    }
    // 标量对标量，或容器对标量（类型不匹配按整值替换）
    if (a && b && yyjson_get_tag(a) == yyjson_get_tag(b) && !a_obj && !a_arr) {
        if (val_equal(a, b)) return;
        out.push_back({path, "changed", snippet(a), snippet(b)});
        return;
    }
    out.push_back({path, "changed", snippet(a), snippet(b)});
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

    yyjson_read_err aerr, berr;
    yyjson_doc* da = yyjson_read(a_text->as_string().data(), a_text->as_string().size(),
                                 YYJSON_READ_NUMBER_AS_RAW);
    yyjson_doc* db = yyjson_read(b_text->as_string().data(), b_text->as_string().size(),
                                 YYJSON_READ_NUMBER_AS_RAW);
    Value resp = Value::object();
    resp.set("ok", true);
    if (!da || !db) {
        resp.set("valid", false);
        resp.set("error", !da ? "A 不是合法 JSON" : "B 不是合法 JSON");
        if (da) yyjson_doc_free(da);
        if (db) yyjson_doc_free(db);
        *out_response_json = box::dup_cstr(resp.dump());
        return *out_response_json ? BOX_OK : BOX_ERR_INTERNAL;
    }

    std::vector<Change> changes;
    walk(yyjson_doc_get_root(da), yyjson_doc_get_root(db), "$", changes);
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
    yyjson_doc_free(da);
    yyjson_doc_free(db);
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
};

BOX_REGISTER_MODULE(box_module_json_diff)

} // namespace

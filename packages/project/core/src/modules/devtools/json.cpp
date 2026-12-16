// devtools.json —— JSON 工具箱（yyjson 实现）：格式化/压缩/校验/转义/统计
// 升级自 devtools.json.pretty：数字保真（NUMBER_AS_RAW）、可选 JSON5 宽松读、键排序
#include "abi/registry.hpp"
#include "box/box.h"
#include "support/json.hpp"
#include "third_party/yyjson/yyjson.h"

#include <algorithm>
#include <cstdlib>
#include <utility>
#include <vector>

namespace {

using box::json::Value;

/* 请求里的 _box_* 前缀是桥接元数据（如 _box_entropy），模块忽略即可 */

std::string read_err_string(const std::string& text, yyjson_read_err err) {
    return "offset " + std::to_string(err.pos) + ": " + (err.msg ? err.msg : "解析失败");
}

/* 标量 → mut 值；数字优先保留原文（NUMBER_AS_RAW 读入时数字都是 RAW 类型） */
yyjson_mut_val* copy_scalar(yyjson_val* v, yyjson_mut_doc* md) {
    if (yyjson_is_str(v)) return yyjson_mut_strcpy(md, yyjson_get_str(v));
    if (yyjson_is_null(v)) return yyjson_mut_null(md);
    if (yyjson_is_bool(v)) return yyjson_mut_bool(md, yyjson_get_bool(v));
    if (yyjson_is_raw(v)) {
        if (const char* raw = yyjson_get_raw(v)) return yyjson_mut_rawcpy(md, raw);
    }
    if (yyjson_is_num(v)) {
        if (const char* raw = yyjson_get_raw(v)) return yyjson_mut_rawcpy(md, raw);
        return yyjson_mut_real(md, yyjson_get_num(v));
    }
    return nullptr;
}

/* 递归重建：对象键按 strcmp 排序（yyjson 写侧不支持排序，先复制成 mut 文档） */
yyjson_mut_val* sort_copy(yyjson_val* v, yyjson_mut_doc* md) {
    if (yyjson_is_obj(v)) {
        std::vector<std::pair<std::string, yyjson_val*>> items;
        size_t idx, max;
        yyjson_val *key, *val;
        yyjson_obj_foreach(v, idx, max, key, val)
            items.emplace_back(yyjson_get_str(key), val);
        std::sort(items.begin(), items.end(),
                  [](const auto& a, const auto& b) { return a.first < b.first; });
        yyjson_mut_val* obj = yyjson_mut_obj(md);
        for (const auto& [k, item] : items)
            yyjson_mut_obj_add(obj, yyjson_mut_strcpy(md, k.c_str()), sort_copy(item, md));
        return obj;
    }
    if (yyjson_is_arr(v)) {
        yyjson_mut_val* arr = yyjson_mut_arr(md);
        size_t idx, max;
        yyjson_val* elem;
        yyjson_arr_foreach(v, idx, max, elem)
            yyjson_mut_arr_append(arr, sort_copy(elem, md));
        return arr;
    }
    return copy_scalar(v, md);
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
    bool lenient = false;
    if (const Value* v = req.find("lenient")) lenient = v->as_bool();
    bool sort_keys = false;
    if (const Value* v = req.find("sort_keys")) sort_keys = v->as_bool();

    Value resp = Value::object();
    resp.set("ok", true);
    resp.set("op", op);

    yyjson_read_flag rflags = YYJSON_READ_NUMBER_AS_RAW;
    if (lenient) rflags |= YYJSON_READ_JSON5;

    yyjson_read_err rerr;
    yyjson_doc* doc =
        yyjson_read_opts(const_cast<char*>(text->as_string().data()), text->as_string().size(),
                         rflags, nullptr, &rerr);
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
        if (!doc) {
            resp.set("ok", false);
            resp.set("valid", false);
            resp.set("error", read_err_string(text->as_string(), rerr));
            *out_response_json = box::dup_cstr(resp.dump());
            return *out_response_json ? BOX_OK : BOX_ERR_INTERNAL;
        }
        yyjson_val* root = yyjson_doc_get_root(doc);
        if (!yyjson_is_str(root)) {
            resp.set("ok", false);
            resp.set("valid", false);
            resp.set("error", "输入必须是一个 JSON 字符串字面量（带引号）");
            *out_response_json = box::dup_cstr(resp.dump());
            return *out_response_json ? BOX_OK : BOX_ERR_INTERNAL;
        }
        resp.set("valid", true);
        resp.set("text", yyjson_get_str(root));
        *out_response_json = box::dup_cstr(resp.dump());
        return *out_response_json ? BOX_OK : BOX_ERR_INTERNAL;
    }

    // 其余操作都要求文档合法
    if (!doc) {
        resp.set("ok", false);
        resp.set("valid", false);
        resp.set("error", read_err_string(text->as_string(), rerr));
        *out_response_json = box::dup_cstr(resp.dump());
        return *out_response_json ? BOX_OK : BOX_ERR_INTERNAL;
    }
    resp.set("valid", true);

    if (op == "validate") {
        // 只报校验通过
    } else if (op == "pretty" || op == "minify") {
        std::string out;
        if (sort_keys) {
            yyjson_mut_doc* md = yyjson_mut_doc_new(nullptr);
            yyjson_mut_val* copy = sort_copy(yyjson_doc_get_root(doc), md);
            yyjson_write_flag wflags = 0;
            if (op == "pretty") {
                wflags = YYJSON_WRITE_PRETTY;
                if (indent == 2) wflags |= YYJSON_WRITE_PRETTY_TWO_SPACES;
            }
            char* s = yyjson_mut_val_write(copy, wflags, nullptr);
            if (s) out = s;
            free(s);
            yyjson_mut_doc_free(md);
        } else {
            yyjson_write_flag wflags = 0;
            if (op == "pretty") {
                wflags = YYJSON_WRITE_PRETTY;
                if (indent == 2) wflags |= YYJSON_WRITE_PRETTY_TWO_SPACES;
            }
            char* s = yyjson_val_write(yyjson_doc_get_root(doc), wflags, nullptr);
            if (s) out = s;
            free(s);
        }
        resp.set("text", out);
    } else if (op == "stats") {
        size_t keys = 0, arrays = 0, objects = 0, strings = 0, numbers = 0, bools = 0,
               nulls = 0, max_depth = 0;
        // 迭代栈遍历（避免深文档递归爆栈）
        std::vector<std::pair<yyjson_val*, size_t>> stack;
        stack.emplace_back(yyjson_doc_get_root(doc), 1);
        while (!stack.empty()) {
            auto [v, depth] = stack.back();
            stack.pop_back();
            if (depth > max_depth) max_depth = depth;
            if (yyjson_is_obj(v)) {
                objects++;
                size_t idx, max;
                yyjson_val *key, *val;
                yyjson_obj_foreach(v, idx, max, key, val) {
                    keys++;
                    stack.emplace_back(val, depth + 1);
                }
            } else if (yyjson_is_arr(v)) {
                arrays++;
                size_t idx, max;
                yyjson_val* elem;
                yyjson_arr_foreach(v, idx, max, elem)
                    stack.emplace_back(elem, depth + 1);
            } else if (yyjson_is_str(v)) strings++;
            else if (yyjson_is_num(v) || yyjson_is_raw(v)) numbers++; // AS_RAW 下数字是 RAW 类型
            else if (yyjson_is_bool(v)) bools++;
            else if (yyjson_is_null(v)) nulls++;
        }
        size_t chars = 0;
        for (unsigned char c : text->as_string())
            if ((c & 0xC0) != 0x80) chars++; // UTF-8 码点数
        Value st = Value::object();
        st.set("bytes", int64_t(text->as_string().size()));
        st.set("chars", int64_t(chars));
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
        yyjson_doc_free(doc);
        *out_response_json = box::dup_cstr(resp.dump());
        return *out_response_json ? BOX_OK : BOX_ERR_INTERNAL;
    }

    yyjson_doc_free(doc);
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
};

BOX_REGISTER_MODULE(box_module_json)

} // namespace

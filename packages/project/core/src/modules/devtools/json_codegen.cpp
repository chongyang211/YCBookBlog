// devtools.json.codegen —— JSON → TS/Java/C#/Go/Python 类型定义生成
// 结构推断：对象→嵌套命名类型（路径命名），数组→同构元素类型，空/异构→语言侧 any
#include "abi/registry.hpp"
#include "box/box.h"
#include "support/json.hpp"
#include "third_party/nlohmann/json.hpp"

#include <cctype>
#include <set>
#include <string>
#include <vector>

namespace {

using box::json::Value;
using nlohmann::ordered_json;

/* ---- 命名转换：snake_case / kebab-case / 空格分词 → 各语言惯例 ---- */

std::vector<std::string> words(const std::string& key) {
    std::vector<std::string> out;
    std::string cur;
    for (char c : key) {
        if (c == '_' || c == '-' || c == ' ') {
            if (!cur.empty()) out.push_back(cur);
            cur.clear();
        } else {
            cur.push_back(c);
        }
    }
    if (!cur.empty()) out.push_back(cur);
    return out;
}

std::string pascal(const std::string& key) {
    std::string out;
    for (const auto& w : words(key)) {
        if (w.empty()) continue;
        out.push_back(char(toupper(uint8_t(w[0]))));
        out += w.substr(1);
    }
    return out.empty() ? "Field" : out;
}

std::string camel(const std::string& key) {
    std::string p = pascal(key);
    p[0] = char(tolower(uint8_t(p[0])));
    return p;
}

std::string snake(const std::string& key) {
    std::string out;
    for (const auto& w : words(key)) {
        if (!out.empty()) out.push_back('_');
        for (char c : w) out.push_back(char(tolower(uint8_t(c))));
    }
    return out.empty() ? "field" : out;
}

/* ---- 类型推断 ---- */

enum class JKind { Str, Num, Bool, Null, Obj, Arr, Any };

struct TypeRef {
    std::string name;
    bool nullable = false;
};

struct Gen {
    std::string lang;
    std::vector<std::string> decls;   // 按发现顺序生成的类型声明
    std::set<std::string> used_names; // 类型名去重

    std::string unique_name(std::string base) {
        if (base.empty()) base = "Item";
        std::string candidate = base;
        int n = 2;
        while (used_names.count(candidate)) candidate = base + std::to_string(n++);
        used_names.insert(candidate);
        return candidate;
    }

    std::string prim(JKind k) const {
        if (lang == "ts") {
            switch (k) {
            case JKind::Str: return "string";
            case JKind::Num: return "number";
            case JKind::Bool: return "boolean";
            default: return "unknown";
            }
        }
        if (lang == "java") {
            switch (k) {
            case JKind::Str: return "String";
            case JKind::Num: return "double";
            case JKind::Bool: return "boolean";
            default: return "Object";
            }
        }
        if (lang == "csharp") {
            switch (k) {
            case JKind::Str: return "string";
            case JKind::Num: return "double";
            case JKind::Bool: return "bool";
            default: return "object";
            }
        }
        if (lang == "go") {
            switch (k) {
            case JKind::Str: return "string";
            case JKind::Num: return "float64";
            case JKind::Bool: return "bool";
            default: return "any";
            }
        }
        switch (k) { // python
        case JKind::Str: return "str";
        case JKind::Num: return "float";
        case JKind::Bool: return "bool";
        default: return "Any";
        }
    }

    /* null / 可空标注 */
    std::string nullable_of(const std::string& t) const {
        if (lang == "ts") return t + " | null";
        if (lang == "java") {
            if (t == "double") return "Double";
            if (t == "boolean") return "Boolean";
            return t;
        }
        if (lang == "csharp") return t + "?";
        if (lang == "go") return t == "any" ? t : "*" + t;
        return "Optional[" + t + "]";
    }

    std::string array_of(const std::string& t) const {
        if (lang == "ts") return t + "[]";
        if (lang == "java") {
            std::string inner = t;
            if (inner == "double") inner = "Double";
            else if (inner == "boolean") inner = "Boolean";
            return "List<" + inner + ">";
        }
        if (lang == "csharp") return "List<" + t + ">";
        if (lang == "go") return "[]" + t;
        return "list[" + t + "]";
    }

    /* 数组名启发式单数化：users → User（仅用于命名，不完美可接受） */
    static std::string singular_hint(const std::string& name) {
        if (name.size() > 3 && name.back() == 's' && name[name.size() - 2] != 's')
            return name.substr(0, name.size() - 1);
        return name;
    }

    /* 递归推断：对象生成命名类型并登记声明 */
    TypeRef infer(const ordered_json& v, const std::string& type_hint) {
        if (v.is_string()) return {prim(JKind::Str), false};
        if (v.is_boolean()) return {prim(JKind::Bool), false};
        if (v.is_number()) return {prim(JKind::Num), false};
        if (v.is_null()) return {prim(JKind::Null), true}; // 包裹在 emit 统一做
        if (v.is_object()) {
            const std::string name = unique_name(type_hint);
            emit_object(v, name);
            return {name, false};
        }
        if (v.is_array()) {
            if (v.empty()) return {prim(JKind::Any), false};
            TypeRef elem;
            bool first = true, homogeneous = true;
            for (const auto& item : v) {
                TypeRef t = infer(item, singular_hint(type_hint));
                if (first) {
                    elem = t;
                    first = false;
                } else if (elem.name != t.name || elem.nullable != t.nullable) {
                    homogeneous = false; // 仍继续遍历，保证嵌套对象声明都登记
                }
            }
            if (!homogeneous) return {prim(JKind::Any), false};
            return {array_of(elem.name), false};
        }
        return {prim(JKind::Any), false};
    }

    void emit_object(const ordered_json& obj, const std::string& name) {
        struct Field {
            std::string key, field_name, type;
        };
        std::vector<Field> fields;
        for (const auto& [k, val] : obj.items()) {
            Field f;
            f.key = k;
            f.field_name = (lang == "go" || lang == "csharp") ? pascal(k) : camel(k);
            const TypeRef t = infer(val, pascal(name + " " + k));
            f.type = t.nullable ? nullable_of(t.name) : t.name;
            fields.push_back(std::move(f));
        }

        std::string d;
        if (lang == "ts") {
            d += "export interface " + name + " {\n";
            for (const auto& f : fields) d += "  " + f.field_name + ": " + f.type + ";\n";
            d += "}\n";
        } else if (lang == "java") {
            d += "public class " + name + " {\n";
            for (const auto& f : fields)
                d += "    private " + f.type + " " + f.field_name + ";\n";
            d += "\n";
            for (const auto& f : fields) {
                std::string cap = f.field_name;
                cap[0] = char(toupper(uint8_t(cap[0])));
                d += "    public " + f.type + " get" + cap + "() { return " + f.field_name +
                     "; }\n";
                d += "    public void set" + cap + "(" + f.type + " " + f.field_name +
                     ") { this." + f.field_name + " = " + f.field_name + "; }\n";
            }
            d += "}\n";
        } else if (lang == "csharp") {
            d += "public class " + name + "\n{\n";
            for (const auto& f : fields)
                d += "    public " + f.type + " " + f.field_name + " { get; set; }\n";
            d += "}\n";
        } else if (lang == "go") {
            d += "type " + name + " struct {\n";
            for (const auto& f : fields)
                d += "    " + f.field_name + " " + f.type + " `json:\"" + f.key + "\"`\n";
            d += "}\n";
        } else { // python
            d += "@dataclass\nclass " + name + ":\n";
            if (fields.empty()) d += "    pass\n";
            for (const auto& f : fields)
                d += "    " + snake(f.key) + ": " + f.type + "\n";
        }
        decls.push_back(std::move(d));
    }
};

int invoke(const char* request_json, char** out_response_json) {
    if (!request_json || !out_response_json) {
        box::set_error("devtools.json.codegen: null argument");
        return BOX_ERR_ARGS;
    }
    std::string err;
    Value req = Value::parse(request_json, &err);
    if (!err.empty()) {
        box::set_error("devtools.json.codegen: 请求不是合法 JSON: " + err);
        return BOX_ERR_ARGS;
    }
    const Value* text = req.find("text");
    if (!text || !text->is_string()) {
        box::set_error("devtools.json.codegen: 缺少字符串参数 text");
        return BOX_ERR_ARGS;
    }
    std::string lang = "ts";
    if (const Value* v = req.find("lang")) lang = v->as_string();
    if (lang != "ts" && lang != "java" && lang != "csharp" && lang != "go" &&
        lang != "python") {
        Value resp = Value::object();
        resp.set("ok", false);
        resp.set("error",
                 "不支持的目标语言 '" + lang + "'（可选：ts / java / csharp / go / python）");
        *out_response_json = box::dup_cstr(resp.dump());
        return *out_response_json ? BOX_OK : BOX_ERR_INTERNAL;
    }
    std::string root_name = "Root";
    if (const Value* v = req.find("root"); v && v->is_string() && !v->as_string().empty())
        root_name = pascal(v->as_string());

    ordered_json doc;
    std::string perr;
    try {
        doc = ordered_json::parse(text->as_string());
    } catch (const ordered_json::parse_error& e) {
        perr = e.what();
    }
    if (!perr.empty()) {
        Value resp = Value::object();
        resp.set("ok", false);
        resp.set("error", perr);
        *out_response_json = box::dup_cstr(resp.dump());
        return *out_response_json ? BOX_OK : BOX_ERR_INTERNAL;
    }

    Gen gen;
    gen.lang = lang;
    gen.infer(doc, root_name);

    std::string out;
    if (lang == "python")
        out += "from dataclasses import dataclass\nfrom typing import Any, Optional\n\n";
    else if (lang == "java") out += "import java.util.List;\n\n";
    else if (lang == "csharp") out += "using System.Collections.Generic;\n\n";
    for (const auto& d : gen.decls) out += d + "\n";
    while (!out.empty() && out.back() == '\n') out.pop_back();

    Value resp = Value::object();
    resp.set("ok", true);
    resp.set("lang", lang);
    resp.set("text", out);
    *out_response_json = box::dup_cstr(resp.dump());
    return *out_response_json ? BOX_OK : BOX_ERR_INTERNAL;
}

static const box::Module box_module_json_codegen = {
    "devtools.json.codegen",
    "devtools",
    "JSON 转类型",
    R"([{"name":"text","type":"string","multiline":true,"required":true},
        {"name":"lang","type":"string","options":["ts","java","csharp","go","python"],"default":"ts"},
        {"name":"root","type":"string","default":"Root"}])",
    R"({"type":"string","copyable":true})",
    &invoke,
    // 收敛进 JSON 工具箱（json-lab「类型生成」操作）
    R"({"hidden":true})",
};

BOX_REGISTER_MODULE(box_module_json_codegen)

} // namespace

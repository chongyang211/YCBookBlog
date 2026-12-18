// devtools.json.convert —— JSON ↔ YAML / TOML / XML / CSV / QueryString 互转（DEV-7 spec §3.3）
// 解析：yaml-cpp 0.8.0 / toml++ v3.4.0 / pugixml v1.15；CSV 与 QueryString 自写。
// 口径（spec §8 已拍板）：
//   - 仅 JSON 与五种格式互转，格式间互转不支持（明确报错）
//   - TOML：null 跳过 + warning；混合类型数组跳过 + warning；顶层必须是表
//   - XML：属性 "@k"（可配前缀）、文本 "#text"、同名子元素成数组；空元素 ↔ null；
//     顶层非对象时包一层 xml_root（默认 root，数组子元素名 item）
//   - CSV：顶层必须是数组；对象数组 → 表头取键的先见序；单元格嵌套值 JSON 字符串化
//     （warning 一次）；空单元格 ↔ null；true/false/数字推断；csv_header 可关（数组套数组）
//   - QueryString：数组重复键；嵌套对象 JSON 字符串化（warning 一次）；null → 空值；
//     解析侧 '+' 视为空格、百分号解码
#include "abi/registry.hpp"
#include "box/box.h"
#include "support/json.hpp"
#include "third_party/nlohmann/json.hpp"
#include "third_party/tomlplusplus/toml.hpp"
#include "third_party/pugixml/pugixml.hpp"
#include "yaml-cpp/yaml.h"

#include <map>
#include <set>
#include <sstream>
#include <string>
#include <vector>

namespace {

using box::json::Value;
using nlohmann::ordered_json;

/* ---------- 公共小件 ---------- */

struct Ctx {
    std::string csv_delimiter = ",";
    bool csv_header = true;
    std::string xml_root = "root";
    std::string xml_attr_prefix = "@";
    std::vector<std::string> warnings;
};

std::string scalar_to_text(const ordered_json& j) {
    if (j.is_null()) return "";
    if (j.is_string()) return j.get<std::string>();
    return j.dump(); // bool / number 的字面量
}

/* 百分号编码：仅保留 unreserved A-Za-z0-9-._~（encodeURIComponent 语义） */
std::string encode_pct(const std::string& s) {
    static const char* hex = "0123456789ABCDEF";
    std::string out;
    for (unsigned char c : s) {
        if ((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') ||
            c == '-' || c == '.' || c == '_' || c == '~') {
            out.push_back(char(c));
        } else {
            out += '%';
            out.push_back(hex[c >> 4]);
            out.push_back(hex[c & 0xF]);
        }
    }
    return out;
}

int hex_val(char c) {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return -1;
}

/* 百分号解码；form 口径下 '+' 视为空格。非法序列原样保留 */
std::string decode_pct(const std::string& s, bool plus_as_space) {
    std::string out;
    for (size_t i = 0; i < s.size(); i++) {
        char c = s[i];
        if (c == '+' && plus_as_space) { out.push_back(' '); continue; }
        if (c == '%' && i + 2 < s.size()) {
            int h = hex_val(s[i + 1]), l = hex_val(s[i + 2]);
            if (h >= 0 && l >= 0) {
                out.push_back(char((h << 4) | l));
                i += 2;
                continue;
            }
        }
        out.push_back(c);
    }
    return out;
}

/* ---------- YAML（yaml-cpp） ---------- */

ordered_json yaml_scalar_to_json(const YAML::Node& n) {
    const std::string& s = n.Scalar();
    // 引号包裹的标量（含块标量）按 YAML 规范一定是字符串，不做类型推断
    if (n.Tag() == "tag:yaml.org,2002:str" || n.Tag() == "!" || n.Tag() == "!!str") return s;
    if (s.empty() || s == "null" || s == "~" || s == "Null" || s == "NULL") return nullptr;
    if (s == "true" || s == "True" || s == "TRUE") return true;
    if (s == "false" || s == "False" || s == "FALSE") return false;
    try {
        ordered_json j = ordered_json::parse(s);
        if (j.is_number()) return j;
    } catch (...) {
    }
    return s;
}

ordered_json yaml_to_json(const YAML::Node& n) {
    if (n.IsNull()) return nullptr;
    if (n.IsScalar()) return yaml_scalar_to_json(n);
    if (n.IsSequence()) {
        ordered_json arr = ordered_json::array();
        for (const auto& item : n) arr.push_back(yaml_to_json(item));
        return arr;
    }
    if (n.IsMap()) {
        ordered_json obj = ordered_json::object();
        for (const auto& kv : n) obj[kv.first.Scalar()] = yaml_to_json(kv.second);
        return obj;
    }
    return nullptr;
}

/* ---------- YAML 输出（自写，yaml-cpp Emitter 不给歧义字符串加引号，往返会丢类型） ---------- */

/* 字符串在块状 YAML 里能否以 plain 标量安全输出；歧义（数字/bool/null 形、指示符开头、
   含 ": "/" #"、首尾空格等）一律单引号，保证按字符串读回 */
bool yaml_plain_safe(const std::string& s) {
    if (s.empty()) return false;
    // 会被类型推断的形态
    if (s == "null" || s == "~" || s == "Null" || s == "NULL" ||
        s == "true" || s == "True" || s == "TRUE" ||
        s == "false" || s == "False" || s == "FALSE")
        return false;
    try {
        ordered_json j = ordered_json::parse(s);
        if (j.is_number()) return false;
    } catch (...) {
    }
    static const char* k_indicators = "-?:,[]{}#&*!|>'\"%@`";
    if (k_indicators && strchr(k_indicators, s[0])) return false;
    if (s.front() == ' ' || s.back() == ' ') return false;
    if (s.find(": ") != std::string::npos || s.find(" #") != std::string::npos) return false;
    if (s.back() == ':' || s.find('\n') != std::string::npos || s.find('\r') != std::string::npos ||
        s.find('\t') != std::string::npos)
        return false;
    return true;
}

std::string yaml_quote_if_needed(const std::string& s) {
    if (yaml_plain_safe(s)) return s;
    std::string out = "'";
    for (char c : s) {
        out.push_back(c);
        if (c == '\'') out.push_back('\''); // YAML 单引号转义：' → ''
    }
    out += '\'';
    return out;
}

bool yaml_is_container(const ordered_json& j) { return j.is_object() || j.is_array(); }

/* YAML 标量文本：数字/bool 用字面量，字符串过引号规则 */
std::string yaml_scalar_text(const ordered_json& j) {
    if (j.is_null()) return "null";
    if (j.is_string()) return yaml_quote_if_needed(j.get<std::string>());
    return j.dump(); // bool / number 字面量
}

void emit_block(std::string& out, const ordered_json& j, size_t indent);

/* 冒号后或短横线后的值：标量内联，容器换行成块 */
void emit_yaml_value(std::string& out, const ordered_json& j, size_t indent) {
    if (!yaml_is_container(j)) {
        out += ' ';
        out += yaml_scalar_text(j);
        return;
    }
    if (j.is_object() && j.empty()) { out += " {}"; return; }
    if (j.is_array() && j.empty()) { out += " []"; return; }
    out += '\n';
    emit_block(out, j, indent);
}

/* 按 indent 输出整个块（每行以 \n 结尾） */
void emit_block(std::string& out, const ordered_json& j, size_t indent) {
    if (j.is_object()) {
        for (const auto& [k, v] : j.items()) {
            out.append(indent, ' ');
            out += yaml_quote_if_needed(k);
            out += ':';
            emit_yaml_value(out, v, indent + 2);
            out += '\n';
        }
    } else {
        for (const auto& item : j) {
            out.append(indent, ' ');
            out += '-';
            if (!yaml_is_container(item)) {
                out += ' ';
                out += yaml_scalar_text(item);
            } else if (item.is_object() && item.empty()) {
                out += " {}";
            } else if (item.is_array() && item.empty()) {
                out += " []";
            } else if (item.is_object()) {
                // 首对内联 "- key: v"，其余行在 indent+2 对齐
                bool first = true;
                for (const auto& [k, v] : item.items()) {
                    if (first) {
                        out += ' ';
                        first = false;
                    } else {
                        out += '\n';
                        out.append(indent + 2, ' ');
                    }
                    out += yaml_quote_if_needed(k);
                    out += ':';
                    emit_yaml_value(out, v, indent + 2);
                }
            } else {
                out += '\n';
                emit_block(out, item, indent + 2);
            }
            out += '\n';
        }
    }
}

std::string yaml_emit_document(const ordered_json& j) {
    if (!yaml_is_container(j)) return yaml_scalar_text(j);
    if (j.is_object() && j.empty()) return "{}";
    if (j.is_array() && j.empty()) return "[]";
    std::string out;
    emit_block(out, j, 0);
    while (!out.empty() && out.back() == '\n') out.pop_back();
    return out;
}

/* ---------- TOML（toml++） ---------- */

ordered_json toml_to_json(const toml::node& n) {
    if (auto* v = n.as<toml::table>()) {
        ordered_json obj = ordered_json::object();
        for (const auto& [k, val] : *v) obj[std::string(k.str())] = toml_to_json(val);
        return obj;
    }
    if (auto* v = n.as<toml::array>()) {
        ordered_json arr = ordered_json::array();
        for (const auto& val : *v) arr.push_back(toml_to_json(val));
        return arr;
    }
    if (auto* v = n.as<std::string>()) return v->get();
    if (auto* v = n.as<int64_t>()) return int64_t(v->get());
    if (auto* v = n.as<double>()) return v->get();
    if (auto* v = n.as<bool>()) return v->get();
    // 日期/时间标量：按 TOML 字面串保留
    std::ostringstream ss;
    n.visit([&](auto&& el) { ss << el; });
    return ss.str();
}

enum class TomlKind { Table, Array, Int, Float, Bool, String, Other };

TomlKind toml_kind_of(const ordered_json& j) {
    if (j.is_object()) return TomlKind::Table;
    if (j.is_array()) return TomlKind::Array;
    if (j.is_number_integer()) return TomlKind::Int;
    if (j.is_number()) return TomlKind::Float;
    if (j.is_boolean()) return TomlKind::Bool;
    if (j.is_string()) return TomlKind::String;
    return TomlKind::Other; // null 等
}

toml::array json_to_toml_array(const ordered_json& j, const std::string& path, Ctx& ctx);

toml::table json_to_toml_table(const ordered_json& j, const std::string& path, Ctx& ctx) {
    toml::table t;
    for (const auto& [k, v] : j.items()) {
        const std::string p = path + "." + k;
        switch (toml_kind_of(v)) {
        case TomlKind::Table:
            t.insert_or_assign(k, json_to_toml_table(v, p, ctx));
            break;
        case TomlKind::Array:
            t.insert_or_assign(k, json_to_toml_array(v, p, ctx));
            break;
        case TomlKind::Int:
            t.insert_or_assign(k, static_cast<int64_t>(v.get<int64_t>()));
            break;
        case TomlKind::Float:
            t.insert_or_assign(k, v.get<double>());
            break;
        case TomlKind::Bool:
            t.insert_or_assign(k, v.get<bool>());
            break;
        case TomlKind::String:
            t.insert_or_assign(k, v.get<std::string>());
            break;
        case TomlKind::Other:
            ctx.warnings.push_back(p + "：TOML 不支持 null，已跳过");
            break;
        }
    }
    return t;
}

toml::array json_to_toml_array(const ordered_json& j, const std::string& path, Ctx& ctx) {
    toml::array a;
    // TOML 1.0 数组元素必须同类型；先做同型检查
    TomlKind kind = TomlKind::Other;
    bool homogeneous = true;
    for (const auto& v : j) {
        TomlKind k2 = toml_kind_of(v);
        if (k2 == TomlKind::Other) homogeneous = false;
        if (kind == TomlKind::Other) kind = k2;
        else if (k2 != kind) homogeneous = false;
    }
    if (!homogeneous && !j.empty()) {
        ctx.warnings.push_back(path + "：TOML 数组元素必须同类型，已跳过该数组");
        return a;
    }
    for (const auto& v : j) {
        switch (kind) {
        case TomlKind::Table: a.push_back(json_to_toml_table(v, path, ctx)); break;
        case TomlKind::Array: a.push_back(json_to_toml_array(v, path, ctx)); break;
        case TomlKind::Int: a.push_back(static_cast<int64_t>(v.get<int64_t>())); break;
        case TomlKind::Float: a.push_back(v.get<double>()); break;
        case TomlKind::Bool: a.push_back(v.get<bool>()); break;
        case TomlKind::String: a.push_back(v.get<std::string>()); break;
        default: break;
        }
    }
    return a;
}

/* ---------- XML（pugixml） ---------- */

ordered_json xml_elem_to_json(const pugi::xml_node& e, Ctx& ctx) {
    ordered_json attrs = ordered_json::object();
    for (const pugi::xml_attribute& a : e.attributes()) attrs[a.name()] = std::string(a.value());

    // 子元素按名分组（保序）：同名多个 → 数组；句柄按值保存（迭代器内部地址在循环后失效）
    std::vector<std::pair<std::string, pugi::xml_node>> children;
    std::map<std::string, int> counts;
    for (const pugi::xml_node& c : e.children()) {
        children.emplace_back(c.name(), c);
        counts[c.name()]++;
    }
    const std::string text = e.text().as_string();

    if (attrs.empty() && children.empty()) {
        if (text.empty()) return nullptr; // 空元素 ↔ null
        return text;
    }

    ordered_json obj = ordered_json::object();
    for (const auto& [k, v] : attrs.items()) obj[ctx.xml_attr_prefix + k] = v;
    if (!text.empty()) obj["#text"] = text;
    std::set<std::string> emitted;
    for (const auto& [name, node] : children) {
        if (counts[name] > 1) {
            if (emitted.count(name)) continue;
            emitted.insert(name);
            ordered_json arr = ordered_json::array();
            for (const auto& [n2, p2] : children)
                if (n2 == name) arr.push_back(xml_elem_to_json(p2, ctx));
            obj[name] = std::move(arr);
        } else {
            obj[name] = xml_elem_to_json(node, ctx);
        }
    }
    return obj;
}

void json_to_xml_elem(const ordered_json& j, pugi::xml_node parent, const std::string& path, Ctx& ctx);

void json_scalar_into(pugi::xml_node elem, const ordered_json& v) {
    if (!v.is_null()) elem.text().set(scalar_to_text(v).c_str());
}

void json_to_xml_elem(const ordered_json& j, pugi::xml_node parent, const std::string& path, Ctx& ctx) {
    if (j.is_object()) {
        for (const auto& [k, v] : j.items()) {
            const std::string p = path + "." + k;
            if (k.rfind(ctx.xml_attr_prefix, 0) == 0 && !v.is_object() && !v.is_array()) {
                parent.append_attribute(k.substr(ctx.xml_attr_prefix.size()).c_str())
                    .set_value(scalar_to_text(v).c_str());
            } else if (k == "#text") {
                json_scalar_into(parent, v);
            } else if (v.is_array()) {
                for (const auto& item : v) {
                    pugi::xml_node child = parent.append_child(k.c_str());
                    json_to_xml_elem(item, child, p, ctx);
                }
            } else {
                pugi::xml_node child = parent.append_child(k.c_str());
                json_to_xml_elem(v, child, p, ctx);
            }
        }
    } else {
        json_scalar_into(parent, j);
    }
}

/* ---------- CSV（自写） ---------- */

/* 解析一行/整体：支持引号包裹、引号双写转义、\r\n |\r |\n 换行 */
std::vector<std::vector<std::string>> csv_parse(const std::string& s, const std::string& delim) {
    std::vector<std::vector<std::string>> rows;
    std::vector<std::string> row;
    std::string cell;
    bool in_quotes = false;
    auto end_row = [&]() {
        row.push_back(cell);
        cell.clear();
        rows.push_back(std::move(row));
        row.clear();
    };
    for (size_t i = 0; i < s.size(); i++) {
        char c = s[i];
        if (in_quotes) {
            if (c == '"') {
                if (i + 1 < s.size() && s[i + 1] == '"') { cell.push_back('"'); i++; }
                else in_quotes = false;
            } else {
                cell.push_back(c);
            }
            continue;
        }
        if (c == '"' && cell.empty()) { in_quotes = true; continue; }
        if (s.compare(i, delim.size(), delim) == 0) {
            row.push_back(cell);
            cell.clear();
            i += delim.size() - 1;
            continue;
        }
        if (c == '\r' || c == '\n') {
            if (c == '\r' && i + 1 < s.size() && s[i + 1] == '\n') i++;
            end_row();
            continue;
        }
        cell.push_back(c);
    }
    if (!cell.empty() || !row.empty()) end_row();
    return rows;
}

ordered_json csv_cell_to_json(const std::string& s) {
    if (s.empty()) return nullptr;
    if (s == "true") return true;
    if (s == "false") return false;
    try {
        ordered_json j = ordered_json::parse(s);
        if (j.is_number()) return j;
    } catch (...) {
    }
    return s;
}

void csv_emit_cell(std::string& out, const std::string& text, const Ctx& ctx) {
    if (text.find(ctx.csv_delimiter) != std::string::npos ||
        text.find('"') != std::string::npos || text.find('\n') != std::string::npos ||
        text.find('\r') != std::string::npos) {
        out += '"';
        for (char c : text) {
            if (c == '"') out += "\"\"";
            else out.push_back(c);
        }
        out += '"';
    } else {
        out += text;
    }
}

/* ---------- QueryString（自写） ---------- */

ordered_json qs_parse(const std::string& s) {
    ordered_json obj = ordered_json::object();
    size_t start = 0;
    while (start <= s.size()) {
        size_t amp = s.find('&', start);
        std::string pair = s.substr(start, amp == std::string::npos ? amp : amp - start);
        start = (amp == std::string::npos) ? s.size() + 1 : amp + 1;
        if (pair.empty()) continue;
        size_t eq = pair.find('=');
        std::string key = decode_pct(pair.substr(0, eq), true);
        std::string val = eq == std::string::npos ? "" : decode_pct(pair.substr(eq + 1), true);
        auto it = obj.find(key);
        if (it != obj.end() && it->is_array()) {
            it->push_back(val);
        } else if (it != obj.end()) {
            ordered_json arr = ordered_json::array();
            arr.push_back(*it);
            arr.push_back(val);
            obj[key] = std::move(arr);
        } else {
            obj[key] = val;
        }
    }
    return obj;
}

std::string qs_emit(const ordered_json& j, Ctx& ctx) {
    std::string out;
    bool warned_nested = false;
    auto append = [&](const std::string& k, const ordered_json& v) {
        if (!out.empty()) out += '&';
        out += encode_pct(k) + '=';
        if (v.is_array()) {
            // 重复键形式（在 append 外处理）
        } else if (v.is_object()) {
            if (!warned_nested) {
                ctx.warnings.push_back("QueryString 仅支持标量与数组，嵌套对象已按 JSON 字符串写入");
                warned_nested = true;
            }
            out += encode_pct(v.dump());
        } else {
            out += encode_pct(scalar_to_text(v));
        }
    };
    for (const auto& [k, v] : j.items()) {
        if (v.is_array()) {
            for (const auto& item : v) append(k, item);
        } else {
            append(k, v);
        }
    }
    return out;
}

/* ---------- invoke ---------- */

int invoke(const char* request_json, char** out_response_json) {
    if (!request_json || !out_response_json) {
        box::set_error("devtools.json.convert: null argument");
        return BOX_ERR_ARGS;
    }
    std::string err;
    Value req = Value::parse(request_json, &err);
    if (!err.empty()) {
        box::set_error("devtools.json.convert: 请求不是合法 JSON: " + err);
        return BOX_ERR_ARGS;
    }
    const Value* text = req.find("text");
    if (!text || !text->is_string()) {
        box::set_error("devtools.json.convert: 缺少字符串参数 text");
        return BOX_ERR_ARGS;
    }
    const char* k_formats = "json / yaml / toml / xml / csv / querystring";
    std::string from = "json";
    std::string to = "yaml";
    if (const Value* v = req.find("from")) from = v->as_string();
    if (const Value* v = req.find("to")) to = v->as_string();

    Value resp = Value::object();
    resp.set("ok", true);
    resp.set("from", from);
    resp.set("to", to);

    auto fail = [&](const std::string& msg) {
        resp.set("ok", false);
        resp.set("valid", false);
        resp.set("error", msg);
        *out_response_json = box::dup_cstr(resp.dump());
        return *out_response_json ? BOX_OK : BOX_ERR_INTERNAL;
    };

    if (from == to) return fail("from 与 to 不能相同");
    if (from != "json" && to != "json")
        return fail(std::string("本期仅支持 JSON 与目标格式互转（") + k_formats +
                    "），格式间互转请经 JSON 中转");

    Ctx ctx;
    if (const Value* v = req.find("csv_delimiter")) ctx.csv_delimiter = v->as_string();
    if (const Value* v = req.find("csv_header")) ctx.csv_header = v->as_bool();
    if (const Value* v = req.find("xml_root")) ctx.xml_root = v->as_string();
    if (const Value* v = req.find("xml_attr_prefix")) ctx.xml_attr_prefix = v->as_string();
    if (ctx.csv_delimiter.empty()) return fail("csv_delimiter 不能为空");

    // 源 → ordered_json
    ordered_json doc;
    if (from == "json") {
        try {
            doc = ordered_json::parse(text->as_string());
        } catch (const ordered_json::parse_error& e) {
            return fail(e.what());
        }
    } else if (from == "yaml") {
        try {
            YAML::Node root = YAML::Load(text->as_string());
            doc = yaml_to_json(root);
        } catch (const YAML::Exception& e) {
            return fail(std::string("YAML 解析失败：") + e.what());
        }
    } else if (from == "toml") {
        try {
            toml::table tbl = toml::parse(text->as_string());
            doc = toml_to_json(tbl);
        } catch (const toml::parse_error& e) {
            return fail(std::string("TOML 解析失败：") + e.what());
        }
    } else if (from == "xml") {
        pugi::xml_document xd;
        pugi::xml_parse_result res = xd.load_string(text->as_string().c_str());
        if (!res) {
            return fail(std::string("XML 解析失败（偏移 ") + std::to_string(res.offset) + "）：" +
                        res.description());
        }
        const pugi::xml_node root = *xd.root().children().begin();
        if (root.type() != pugi::node_element)
            return fail("XML 解析失败：文档根节点不是元素");
        ordered_json obj = ordered_json::object();
        obj[std::string(root.name())] = xml_elem_to_json(root, ctx);
        doc = std::move(obj);
    } else if (from == "csv") {
        auto rows = csv_parse(text->as_string(), ctx.csv_delimiter);
        ordered_json arr = ordered_json::array();
        if (!rows.empty() && ctx.csv_header) {
            const auto& header = rows[0];
            for (size_t r = 1; r < rows.size(); r++) {
                ordered_json obj = ordered_json::object();
                for (size_t c = 0; c < header.size(); c++)
                    obj[header[c]] = c < rows[r].size() ? csv_cell_to_json(rows[r][c]) : nullptr;
                arr.push_back(std::move(obj));
            }
        } else {
            for (const auto& row : rows) {
                ordered_json rarr = ordered_json::array();
                for (const auto& cell : row) rarr.push_back(csv_cell_to_json(cell));
                arr.push_back(std::move(rarr));
            }
        }
        doc = std::move(arr);
    } else if (from == "querystring") {
        // 值做与 CSV 一致的轻推断（空/bool/数字），其余按字符串
        ordered_json raw = qs_parse(text->as_string());
        ordered_json inferred = ordered_json::object();
        for (const auto& [k, v] : raw.items()) {
            if (v.is_array()) {
                ordered_json arr = ordered_json::array();
                for (const auto& item : v) arr.push_back(csv_cell_to_json(item.get<std::string>()));
                inferred[k] = std::move(arr);
            } else {
                inferred[k] = csv_cell_to_json(v.get<std::string>());
            }
        }
        doc = std::move(inferred);
    } else {
        return fail("不支持的源格式 '" + from + "'（可选：" + k_formats + "）");
    }

    // ordered_json → 目标
    std::string out;
    if (to == "json") {
        out = doc.dump(2);
    } else if (to == "yaml") {
        out = yaml_emit_document(doc);
    } else if (to == "toml") {
        if (!doc.is_object())
            return fail("TOML 顶层必须是表（对象），当前文档顶层是" +
                        std::string(doc.is_array() ? "数组" : "标量"));
        toml::table tbl = json_to_toml_table(doc, "$", ctx);
        std::ostringstream ss;
        ss << tbl;
        out = ss.str();
    } else if (to == "xml") {
        pugi::xml_document xd;
        pugi::xml_node root = xd.append_child(ctx.xml_root.c_str());
        if (doc.is_array()) {
            for (const auto& item : doc) {
                pugi::xml_node child = root.append_child("item");
                json_to_xml_elem(item, child, "$", ctx);
            }
        } else if (doc.is_object()) {
            json_to_xml_elem(doc, root, "$", ctx);
        } else {
            json_scalar_into(root, doc);
        }
        std::ostringstream ss;
        xd.save(ss, "  ", pugi::format_default | pugi::format_no_declaration);
        out = ss.str();
    } else if (to == "csv") {
        if (!doc.is_array()) return fail("CSV 顶层必须是数组，当前文档顶层是" +
                                         std::string(doc.is_object() ? "对象" : "标量"));
        // 行形态：对象数组（表头口径）或数组套数组（csv_header=false 口径）
        bool object_rows = true, array_rows = true;
        for (const auto& item : doc) {
            if (!item.is_object()) object_rows = false;
            if (!item.is_array()) array_rows = false;
        }
        if (doc.empty()) {
            out = "";
        } else if (object_rows) {
            std::vector<std::string> header;
            std::set<std::string> seen;
            for (const auto& item : doc)
                for (const auto& [k, v] : item.items())
                    if (seen.insert(k).second) header.push_back(k);
            bool warned_nested = false;
            auto emit_row = [&](const ordered_json& row) {
                bool first = true;
                for (const auto& col : header) {
                    if (!first) out += ctx.csv_delimiter;
                    first = false;
                    auto it = row.find(col);
                    if (it == row.end()) continue;
                    if (it->is_object() || it->is_array()) {
                        if (!warned_nested) {
                            ctx.warnings.push_back("单元格含嵌套结构，已按 JSON 字符串写入");
                            warned_nested = true;
                        }
                        csv_emit_cell(out, it->dump(), ctx);
                    } else {
                        csv_emit_cell(out, scalar_to_text(*it), ctx);
                    }
                }
                out += '\n';
            };
            if (ctx.csv_header) {
                for (size_t i = 0; i < header.size(); i++) {
                    if (i) out += ctx.csv_delimiter;
                    out += header[i];
                }
                out += '\n';
            }
            for (const auto& item : doc) emit_row(item);
        } else if (array_rows) {
            for (const auto& row : doc) {
                bool first = true;
                for (const auto& cell : row) {
                    if (!first) out += ctx.csv_delimiter;
                    first = false;
                    if (cell.is_object() || cell.is_array())
                        csv_emit_cell(out, cell.dump(), ctx);
                    else
                        csv_emit_cell(out, scalar_to_text(cell), ctx);
                }
                out += '\n';
            }
        } else {
            return fail("CSV 要求顶层是对象数组或数组套数组");
        }
        while (!out.empty() && out.back() == '\n') out.pop_back();
    } else if (to == "querystring") {
        if (!doc.is_object()) return fail("QueryString 顶层必须是对象，当前文档顶层是" +
                                          std::string(doc.is_array() ? "数组" : "标量"));
        out = qs_emit(doc, ctx);
    } else {
        return fail("不支持的目标格式 '" + to + "'（可选：" + k_formats + "）");
    }

    resp.set("text", out);
    if (!ctx.warnings.empty()) {
        Value warr = Value::array();
        for (const auto& w : ctx.warnings) warr.push(Value(w));
        resp.set("warnings", std::move(warr));
    }
    *out_response_json = box::dup_cstr(resp.dump());
    return *out_response_json ? BOX_OK : BOX_ERR_INTERNAL;
}

static const box::Module box_module_json_convert = {
    "devtools.json.convert",
    "devtools",
    "JSON 格式互转",
    R"([{"name":"text","type":"string","multiline":true,"required":true},
        {"name":"from","type":"string","options":["json","yaml","toml","xml","csv","querystring"],"default":"json"},
        {"name":"to","type":"string","options":["json","yaml","toml","xml","csv","querystring"],"default":"yaml"},
        {"name":"csv_delimiter","type":"string","default":","},
        {"name":"csv_header","type":"bool","default":true},
        {"name":"xml_root","type":"string","default":"root"},
        {"name":"xml_attr_prefix","type":"string","default":"@"}])",
    R"({"type":"string","copyable":true})",
    &invoke,
    // 收敛进 JSON 工具箱（json-lab「互转」操作）
    R"({"hidden":true})",
};

BOX_REGISTER_MODULE(box_module_json_convert)

} // namespace

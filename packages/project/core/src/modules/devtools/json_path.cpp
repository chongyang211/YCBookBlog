// devtools.json.path —— JSONPath 查询（自写子集，约 250 行）
// 支持子集（DEV-7 spec §3.3）：
//   $ 根、.key / ['key'] 子级、* 通配、..key / ..* 递归下降、[n] / [n,m] 索引、[*] 全部、
//   [?(@.k>v)] 数值/字符串比较（> >= < <= == !=）、&& 组合、单独 @.k 存在性判断
// 不支持的语法明确报错（含偏移），不做脚本扩展；limit 截断保护（默认 200）
#include "abi/registry.hpp"
#include "box/box.h"
#include "support/json.hpp"
#include "third_party/nlohmann/json.hpp"

#include <cctype>
#include <cstdlib>
#include <memory>
#include <string>
#include <vector>

namespace {

using box::json::Value;
using nlohmann::ordered_json;

/* ---------- 过滤条件 ---------- */

enum class CmpOp { Exist, Eq, Ne, Gt, Ge, Lt, Le };

struct Cond {
    std::vector<std::string> keys; // @.a.b 拆成 [a, b]
    CmpOp op = CmpOp::Exist;
    bool   val_is_num = false;
    double val_num = 0;
    std::string val_str;
    bool val_bool = false;
    bool val_null = false;
};

struct Filter {
    std::vector<Cond> conds; // 全部以 && 连接；出现 || 直接报错
};

static std::string op_name(CmpOp op) {
    switch (op) {
    case CmpOp::Eq: return "==";
    case CmpOp::Ne: return "!=";
    case CmpOp::Gt: return ">";
    case CmpOp::Ge: return ">=";
    case CmpOp::Lt: return "<";
    case CmpOp::Le: return "<=";
    default: return "存在";
    }
}

/* ---------- 路径段 ---------- */

enum class SegKind { Child, Wildcard, Descendant, Index, FilterSeg };

struct Segment {
    SegKind kind;
    std::string name;            // Child / Descendant
    bool desc_wild = false;      // Descendant 的 ..* 形态
    std::vector<int> indexes;    // Index
    std::shared_ptr<Filter> filter;
};

/* ---------- 解析器 ---------- */

struct PathParser {
    const std::string& s;
    size_t pos = 0;
    std::vector<Segment> segs;

    explicit PathParser(const std::string& src) : s(src) {}

    [[noreturn]] void fail(const std::string& msg) const {
        throw std::string("JSONPath 语法错误（偏移 " + std::to_string(pos) + "）：" + msg);
    }

    static bool ident_char(char c) {
        return std::isalnum(static_cast<unsigned char>(c)) || c == '_' || c == '-' || c == '$';
    }

    // 读一个标识符；过滤语境（allow_dots=true）允许点分（用于 @.a.b）
    std::string read_ident(bool allow_dots = false) {
        std::string out;
        while (pos < s.size() &&
               (ident_char(s[pos]) || (allow_dots && s[pos] == '.'))) {
            if (s[pos] == '.' && out.empty()) fail("标识符不能以 . 开头");
            out.push_back(s[pos++]);
        }
        return out;
    }

    Cond parse_cond() {
        Cond c;
        expect('@');
        expect('.');
        std::string dotted = read_ident(true);
        if (dotted.empty()) fail("过滤条件 @ 后缺少属性名");
        // 按点拆分
        size_t start = 0;
        while (true) {
            size_t dot = dotted.find('.', start);
            c.keys.push_back(dotted.substr(start, dot == std::string::npos ? dot : dot - start));
            if (dot == std::string::npos) break;
            start = dot + 1;
            if (start >= dotted.size()) fail("过滤条件属性路径以 . 结尾");
        }
        // 操作符
        while (pos < s.size() && s[pos] == ' ') pos++;
        if (pos >= s.size() || s[pos] == '&' || s[pos] == ')') {
            c.op = CmpOp::Exist; // 单独存在性判断
            return c;
        }
        auto match2 = [&](const char* two) { return pos + 1 < s.size() && s[pos] == two[0] && s[pos + 1] == two[1]; };
        if (match2("==")) { c.op = CmpOp::Eq; pos += 2; }
        else if (match2("!=")) { c.op = CmpOp::Ne; pos += 2; }
        else if (match2(">=")) { c.op = CmpOp::Ge; pos += 2; }
        else if (match2("<=")) { c.op = CmpOp::Le; pos += 2; }
        else if (s[pos] == '>') { c.op = CmpOp::Gt; pos += 1; }
        else if (s[pos] == '<') { c.op = CmpOp::Lt; pos += 1; }
        else fail(std::string("不支持的操作符 '") + s[pos] + "'（支持 > >= < <= == !=）");
        while (pos < s.size() && s[pos] == ' ') pos++;
        // 右值
        if (pos < s.size() && (s[pos] == '\'' || s[pos] == '"')) {
            char q = s[pos++];
            while (pos < s.size() && s[pos] != q) c.val_str.push_back(s[pos++]);
            if (pos >= s.size()) fail("字符串字面量缺少闭合引号");
            pos++;
            c.val_is_num = false;
            return c;
        }
        std::string lit = read_ident();
        if (lit == "true") { c.val_bool = true; return c; }
        if (lit == "false") { return c; } // val_bool 保持 false
        if (lit == "null") { c.val_null = true; return c; }
        if (!lit.empty() && (std::isdigit(static_cast<unsigned char>(lit[0])) || lit[0] == '-' || lit[0] == '+')) {
            char* end = nullptr;
            c.val_num = std::strtod(lit.c_str(), &end);
            if (end && *end == '\0') { c.val_is_num = true; return c; }
        }
        fail("过滤条件右值支持：数字、'字符串'、true/false/null");
    }

    void expect(char c) {
        if (pos >= s.size() || s[pos] != c) fail(std::string("期望 '") + c + "'");
        pos++;
    }

    Filter parse_filter() {
        Filter f;
        f.conds.push_back(parse_cond());
        while (true) {
            size_t save = pos;
            while (pos < s.size() && s[pos] == ' ') pos++;
            if (pos + 1 < s.size() && s[pos] == '&' && s[pos + 1] == '&') {
                pos += 2;
                while (pos < s.size() && s[pos] == ' ') pos++;
                f.conds.push_back(parse_cond());
            } else if (pos + 1 < s.size() && (s[pos] == '|' && s[pos + 1] == '|')) {
                fail("过滤条件暂不支持 ||（仅 && 组合）");
            } else {
                pos = save;
                break;
            }
        }
        return f;
    }

    void parse() {
        expect('$');
        while (pos < s.size()) {
            char c = s[pos];
            if (c == '.') {
                pos++;
                if (pos < s.size() && s[pos] == '.') { // 递归下降
                    pos++;
                    if (pos < s.size() && s[pos] == '*') {
                        pos++;
                        Segment seg; seg.kind = SegKind::Descendant; seg.desc_wild = true;
                        segs.push_back(seg);
                    } else {
                        std::string name = read_ident();
                        if (name.empty()) fail(".. 后缺少属性名");
                        Segment seg; seg.kind = SegKind::Descendant; seg.name = name;
                        segs.push_back(seg);
                    }
                } else if (pos < s.size() && s[pos] == '*') {
                    pos++;
                    Segment seg; seg.kind = SegKind::Wildcard;
                    segs.push_back(seg);
                } else {
                    std::string name = read_ident();
                    if (name.empty()) fail(". 后缺少属性名");
                    Segment seg; seg.kind = SegKind::Child; seg.name = name;
                    segs.push_back(seg);
                }
            } else if (c == '[') {
                pos++;
                while (pos < s.size() && s[pos] == ' ') pos++;
                if (pos < s.size() && s[pos] == '\'') { // ['key']
                    pos++;
                    std::string name;
                    while (pos < s.size() && s[pos] != '\'') name.push_back(s[pos++]);
                    if (pos >= s.size()) fail("['key'] 缺少闭合引号");
                    pos++;
                    expect(']');
                    Segment seg; seg.kind = SegKind::Child; seg.name = name;
                    segs.push_back(seg);
                } else if (pos < s.size() && s[pos] == '*') {
                    pos++;
                    expect(']');
                    Segment seg; seg.kind = SegKind::Wildcard;
                    segs.push_back(seg);
                } else if (pos < s.size() && s[pos] == '?') {
                    pos++;
                    expect('(');
                    Filter f = parse_filter();
                    while (pos < s.size() && s[pos] == ' ') pos++;
                    expect(')');
                    expect(']');
                    Segment seg; seg.kind = SegKind::FilterSeg;
                    seg.filter = std::make_shared<Filter>(std::move(f));
                    segs.push_back(seg);
                } else { // 索引列表 [n,m,...]
                    Segment seg; seg.kind = SegKind::Index;
                    while (true) {
                        while (pos < s.size() && s[pos] == ' ') pos++;
                        bool neg = false;
                        if (pos < s.size() && s[pos] == '-') { neg = true; pos++; }
                        if (pos >= s.size() || !std::isdigit(static_cast<unsigned char>(s[pos])))
                            fail("[ ] 内支持 *、'key'、索引或 ?() 过滤");
                        int idx = 0;
                        while (pos < s.size() && std::isdigit(static_cast<unsigned char>(s[pos]))) {
                            idx = idx * 10 + (s[pos] - '0');
                            pos++;
                        }
                        seg.indexes.push_back(neg ? -idx : idx);
                        while (pos < s.size() && s[pos] == ' ') pos++;
                        if (pos < s.size() && s[pos] == ',') { pos++; continue; }
                        break;
                    }
                    expect(']');
                    segs.push_back(seg);
                }
            } else {
                fail(std::string("意外字符 '") + c + "'");
            }
        }
    }
};

/* ---------- 匹配 ---------- */

struct Match {
    std::string path;
    const ordered_json* value;
};

std::string path_join(const std::vector<std::string>& parts) {
    std::string out = "$";
    for (const auto& p : parts) {
        bool plain = !p.empty();
        bool digits = plain;
        for (char c : p) {
            if (!PathParser::ident_char(c)) plain = false;
            if (!std::isdigit(static_cast<unsigned char>(c))) digits = false;
            if (!plain && !digits) break;
        }
        if (digits)
            out += "[" + p + "]";
        else if (plain)
            out += "." + p;
        else
            out += "['" + p + "']";
    }
    return out;
}

const ordered_json* navigate(const ordered_json& j, const std::vector<std::string>& keys) {
    const ordered_json* cur = &j;
    for (const auto& k : keys) {
        if (!cur->is_object()) return nullptr;
        auto it = cur->find(k);
        if (it == cur->end()) return nullptr;
        cur = &it.value();
    }
    return cur;
}

bool eval_cond(const ordered_json& item, const Cond& c) {
    const ordered_json* v = navigate(item, c.keys);
    if (c.op == CmpOp::Exist) return v != nullptr && !v->is_null();
    if (!v) return false;
    if (c.val_is_num) {
        if (!v->is_number()) return false;
        double d = v->get<double>();
        switch (c.op) {
        case CmpOp::Eq: return d == c.val_num;
        case CmpOp::Ne: return d != c.val_num;
        case CmpOp::Gt: return d > c.val_num;
        case CmpOp::Ge: return d >= c.val_num;
        case CmpOp::Lt: return d < c.val_num;
        case CmpOp::Le: return d <= c.val_num;
        default: return false;
        }
    }
    if (c.val_null) {
        if (c.op == CmpOp::Eq) return v->is_null();
        if (c.op == CmpOp::Ne) return !v->is_null();
        return false;
    }
    if (v->is_string()) {
        const std::string& sv = v->get_ref<const std::string&>();
        switch (c.op) {
        case CmpOp::Eq: return sv == c.val_str;
        case CmpOp::Ne: return sv != c.val_str;
        default: return false; // 字符串不支持大小比较
        }
    }
    if (v->is_boolean()) {
        if (c.op == CmpOp::Eq) return v->get<bool>() == c.val_bool;
        if (c.op == CmpOp::Ne) return v->get<bool>() != c.val_bool;
    }
    return false;
}

bool eval_filter(const ordered_json& item, const Filter& f) {
    for (const auto& c : f.conds)
        if (!eval_cond(item, c)) return false;
    return true;
}

struct Matcher {
    std::vector<Segment> segs;
    std::vector<std::string> parts;
    std::vector<Match> matches;
    size_t limit = 200;
    bool truncated = false;

    void record(const ordered_json& v) {
        if (matches.size() >= limit) {
            truncated = true;
            return;
        }
        matches.push_back({path_join(parts), &v});
    }

    void run(const ordered_json& j, size_t si) {
        if (matches.size() >= limit) {
            truncated = true;
            return;
        }
        if (si == segs.size()) {
            record(j);
            return;
        }
        const Segment& seg = segs[si];
        switch (seg.kind) {
        case SegKind::Child: {
            if (j.is_object()) {
                auto it = j.find(seg.name);
                if (it != j.end()) {
                    parts.push_back(seg.name);
                    run(it.value(), si + 1);
                    parts.pop_back();
                }
            }
            break;
        }
        case SegKind::Wildcard: {
            if (j.is_object()) {
                for (const auto& [k, v] : j.items()) {
                    parts.push_back(k);
                    run(v, si + 1);
                    parts.pop_back();
                }
            } else if (j.is_array()) {
                for (size_t i = 0; i < j.size(); i++) {
                    parts.push_back(std::to_string(i));
                    run(j[i], si + 1);
                    parts.pop_back();
                }
            }
            break;
        }
        case SegKind::Index: {
            if (j.is_array()) {
                for (int idx : seg.indexes) {
                    size_t i = idx < 0 ? j.size() + static_cast<size_t>(idx) : static_cast<size_t>(idx);
                    if (i >= j.size()) continue;
                    parts.push_back(std::to_string(i));
                    run(j[i], si + 1);
                    parts.pop_back();
                }
            }
            break;
        }
        case SegKind::FilterSeg: {
            if (j.is_array()) {
                for (size_t i = 0; i < j.size(); i++) {
                    if (!eval_filter(j[i], *seg.filter)) continue;
                    parts.push_back(std::to_string(i));
                    run(j[i], si + 1);
                    parts.pop_back();
                }
            } else if (j.is_object()) {
                for (const auto& [k, v] : j.items()) {
                    if (!eval_filter(v, *seg.filter)) continue;
                    parts.push_back(k);
                    run(v, si + 1);
                    parts.pop_back();
                }
            }
            break;
        }
        case SegKind::Descendant: {
            descend(j, seg, si);
            break;
        }
        }
    }

    // ..name / ..*：自节点以下所有后代中，凡满足子级口径者，继续匹配剩余段，并继续下探
    // 途中每个成员的名字/下标入 parts，保证输出路径完整
    void descend(const ordered_json& j, const Segment& seg, size_t si) {
        if (j.is_object()) {
            for (const auto& [k, v] : j.items()) {
                parts.push_back(k);
                if (seg.desc_wild || k == seg.name) run(v, si + 1);
                descend(v, seg, si);
                parts.pop_back();
            }
        } else if (j.is_array()) {
            for (size_t i = 0; i < j.size(); i++) {
                parts.push_back(std::to_string(i));
                descend(j[i], seg, si);
                parts.pop_back();
            }
        }
    }
};

int invoke(const char* request_json, char** out_response_json) {
    if (!request_json || !out_response_json) {
        box::set_error("devtools.json.path: null argument");
        return BOX_ERR_ARGS;
    }
    std::string err;
    Value req = Value::parse(request_json, &err);
    if (!err.empty()) {
        box::set_error("devtools.json.path: 请求不是合法 JSON: " + err);
        return BOX_ERR_ARGS;
    }
    const Value* text = req.find("text");
    const Value* path = req.find("path");
    if (!text || !text->is_string() || !path || !path->is_string()) {
        box::set_error("devtools.json.path: 缺少字符串参数 text / path");
        return BOX_ERR_ARGS;
    }
    long limit = 200;
    if (const Value* v = req.find("limit")) limit = static_cast<long>(v->as_number(200));
    if (limit < 1) limit = 1;
    if (limit > 1000) limit = 1000;

    Value resp = Value::object();
    resp.set("ok", true);

    // 文档解析
    std::string perr;
    ordered_json doc;
    try {
        doc = ordered_json::parse(text->as_string());
    } catch (const ordered_json::parse_error& e) {
        resp.set("ok", false);
        resp.set("valid", false);
        resp.set("error", e.what());
        *out_response_json = box::dup_cstr(resp.dump());
        return *out_response_json ? BOX_OK : BOX_ERR_INTERNAL;
    }
    resp.set("valid", true);

    // 路径解析
    std::vector<Segment> segs;
    try {
        PathParser pp(path->as_string());
        pp.parse();
        segs = std::move(pp.segs);
    } catch (const std::string& msg) {
        resp.set("ok", false);
        resp.set("error", msg);
        *out_response_json = box::dup_cstr(resp.dump());
        return *out_response_json ? BOX_OK : BOX_ERR_INTERNAL;
    }

    Matcher m;
    m.segs = std::move(segs);
    m.limit = static_cast<size_t>(limit);
    m.run(doc, 0);

    Value arr = Value::array();
    for (const auto& match : m.matches) {
        Value item = Value::object();
        item.set("path", match.path);
        item.set("value", match.value->dump());
        arr.push(std::move(item));
    }
    resp.set("matches", std::move(arr));
    resp.set("count", int64_t(m.matches.size()));
    resp.set("truncated", m.truncated);

    *out_response_json = box::dup_cstr(resp.dump());
    return *out_response_json ? BOX_OK : BOX_ERR_INTERNAL;
}

static const box::Module box_module_json_path = {
    "devtools.json.path",
    "devtools",
    "JSONPath 查询",
    R"([{"name":"text","type":"string","multiline":true,"required":true},
        {"name":"path","type":"string","required":true,"placeholder":"$.items[?(@.qty>1)].name"},
        {"name":"limit","type":"int","min":1,"max":1000,"default":200}])",
    R"({"type":"json-tree"})",
    &invoke,
    // 分类页不铺卡片：能力已收敛进 JSON 工具箱（json-lab「JSONPath」操作），直链可访问
    R"({"hidden":true})",
};

BOX_REGISTER_MODULE(box_module_json_path)

} // namespace

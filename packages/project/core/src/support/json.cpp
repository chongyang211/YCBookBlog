#include "support/json.hpp"

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace box::json {

namespace {

bool is_digit(char c) { return c >= '0' && c <= '9'; }

void append_utf8(std::string& out, uint32_t cp) {
    if (cp < 0x80) {
        out += char(cp);
    } else if (cp < 0x800) {
        out += char(0xC0 | (cp >> 6));
        out += char(0x80 | (cp & 0x3F));
    } else if (cp < 0x10000) {
        out += char(0xE0 | (cp >> 12));
        out += char(0x80 | ((cp >> 6) & 0x3F));
        out += char(0x80 | (cp & 0x3F));
    } else {
        out += char(0xF0 | (cp >> 18));
        out += char(0x80 | ((cp >> 12) & 0x3F));
        out += char(0x80 | ((cp >> 6) & 0x3F));
        out += char(0x80 | (cp & 0x3F));
    }
}

struct Parser {
    const std::string& s;
    size_t i     = 0;
    std::string err;

    explicit Parser(const std::string& text) : s(text) {}

    bool   at_end() const { return i >= s.size(); }
    char   peek() const   { return s[i]; }
    void   fail(const std::string& msg) {
        if (err.empty()) err = "offset " + std::to_string(i) + ": " + msg;
    }
    void skip_ws() {
        while (i < s.size() &&
               (s[i] == ' ' || s[i] == '\t' || s[i] == '\n' || s[i] == '\r'))
            ++i;
    }

    bool parse_string_raw(std::string& out) {
        out.clear();
        ++i; // 跳过开头的 '"'
        for (;;) {
            if (at_end()) { fail("unterminated string"); return false; }
            unsigned char c = static_cast<unsigned char>(s[i]);
            if (c == '"') { ++i; return true; }
            if (c == '\\') {
                ++i;
                if (at_end()) { fail("unterminated escape"); return false; }
                char e = s[i];
                switch (e) {
                case '"':  out += '"';  ++i; break;
                case '\\': out += '\\'; ++i; break;
                case '/':  out += '/';  ++i; break;
                case 'b':  out += '\b'; ++i; break;
                case 'f':  out += '\f'; ++i; break;
                case 'n':  out += '\n'; ++i; break;
                case 'r':  out += '\r'; ++i; break;
                case 't':  out += '\t'; ++i; break;
                case 'u': {
                    ++i;
                    uint32_t cp = 0;
                    if (!read_hex4(cp)) return false;
                    if (cp >= 0xD800 && cp <= 0xDBFF) { // 高代理，必须跟低代理
                        if (i + 1 < s.size() && s[i] == '\\' && s[i + 1] == 'u') {
                            i += 2;
                            uint32_t lo = 0;
                            if (!read_hex4(lo)) return false;
                            if (lo < 0xDC00 || lo > 0xDFFF) {
                                fail("invalid low surrogate");
                                return false;
                            }
                            cp = 0x10000 + ((cp - 0xD800) << 10) + (lo - 0xDC00);
                        } else {
                            fail("unpaired surrogate");
                            return false;
                        }
                    } else if (cp >= 0xDC00 && cp <= 0xDFFF) {
                        fail("unpaired low surrogate");
                        return false;
                    }
                    append_utf8(out, cp);
                    break;
                }
                default:
                    fail(std::string("invalid escape '\\") + e + "'");
                    return false;
                }
            } else if (c < 0x20) {
                fail("unescaped control character in string");
                return false;
            } else {
                out += static_cast<char>(c);
                ++i;
            }
        }
    }

    bool read_hex4(uint32_t& out) {
        if (i + 4 > s.size()) { fail("truncated \\u escape"); return false; }
        uint32_t v = 0;
        for (int k = 0; k < 4; ++k) {
            char h = s[i + k];
            v <<= 4;
            if (h >= '0' && h <= '9')      v |= uint32_t(h - '0');
            else if (h >= 'a' && h <= 'f') v |= uint32_t(h - 'a' + 10);
            else if (h >= 'A' && h <= 'F') v |= uint32_t(h - 'A' + 10);
            else { fail("invalid \\u escape"); return false; }
        }
        i += 4;
        out = v;
        return true;
    }

    Value parse_number() {
        size_t start = i;
        if (peek() == '-') ++i;
        size_t digits = 0;
        while (i < s.size() && is_digit(s[i])) { ++i; ++digits; }
        if (digits == 0) { fail("invalid number"); return Value(); }
        if (i < s.size() && s[i] == '.') {
            ++i;
            size_t frac = 0;
            while (i < s.size() && is_digit(s[i])) { ++i; ++frac; }
            if (frac == 0) { fail("invalid number: missing digits after '.'"); return Value(); }
        }
        if (i < s.size() && (s[i] == 'e' || s[i] == 'E')) {
            ++i;
            if (i < s.size() && (s[i] == '+' || s[i] == '-')) ++i;
            size_t ed = 0;
            while (i < s.size() && is_digit(s[i])) { ++i; ++ed; }
            if (ed == 0) { fail("invalid number: missing exponent digits"); return Value(); }
        }
        double d = std::strtod(s.c_str() + start, nullptr);
        return Value(d);
    }

    Value parse_literal(const char* lit, Value v) {
        size_t n = std::strlen(lit);
        if (s.compare(i, n, lit) != 0) {
            fail(std::string("invalid literal, expected '") + lit + "'");
            return Value();
        }
        i += n;
        return v;
    }

    Value parse_object(int depth) {
        Value out = Value::object();
        ++i; // '{'
        skip_ws();
        if (!at_end() && peek() == '}') { ++i; return out; }
        for (;;) {
            skip_ws();
            if (at_end() || peek() != '"') { fail("expected object key string"); return Value(); }
            std::string key;
            if (!parse_string_raw(key)) return Value();
            skip_ws();
            if (at_end() || peek() != ':') { fail("expected ':' after object key"); return Value(); }
            ++i;
            Value v = parse_value(depth + 1);
            if (!err.empty()) return Value();
            out.set(std::move(key), std::move(v));
            skip_ws();
            if (at_end()) { fail("unterminated object"); return Value(); }
            if (peek() == ',') { ++i; continue; }
            if (peek() == '}') { ++i; return out; }
            fail("expected ',' or '}' in object");
            return Value();
        }
    }

    Value parse_array(int depth) {
        Value out = Value::array();
        ++i; // '['
        skip_ws();
        if (!at_end() && peek() == ']') { ++i; return out; }
        for (;;) {
            Value v = parse_value(depth + 1);
            if (!err.empty()) return Value();
            out.push(std::move(v));
            skip_ws();
            if (at_end()) { fail("unterminated array"); return Value(); }
            if (peek() == ',') { ++i; continue; }
            if (peek() == ']') { ++i; return out; }
            fail("expected ',' or ']' in array");
            return Value();
        }
    }

    Value parse_value(int depth) {
        if (depth > 100) { fail("nesting too deep"); return Value(); }
        skip_ws();
        if (at_end()) { fail("unexpected end of input"); return Value(); }
        char c = peek();
        switch (c) {
        case '{': return parse_object(depth);
        case '[': return parse_array(depth);
        case '"': {
            std::string text;
            if (!parse_string_raw(text)) return Value();
            return Value(std::move(text));
        }
        case 't': return parse_literal("true", Value(true));
        case 'f': return parse_literal("false", Value(false));
        case 'n': return parse_literal("null", Value(nullptr));
        default:
            if (c == '-' || is_digit(c)) return parse_number();
            fail(std::string("unexpected character '") + c + "'");
            return Value();
        }
    }
};

void dump_string(const std::string& s, std::string& out) {
    out += '"';
    for (unsigned char c : s) {
        switch (c) {
        case '"':  out += "\\\""; break;
        case '\\': out += "\\\\"; break;
        case '\b': out += "\\b";  break;
        case '\f': out += "\\f";  break;
        case '\n': out += "\\n";  break;
        case '\r': out += "\\r";  break;
        case '\t': out += "\\t";  break;
        default:
            if (c < 0x20) {
                char buf[8];
                std::snprintf(buf, sizeof buf, "\\u%04x", c);
                out += buf;
            } else {
                out += static_cast<char>(c);
            }
        }
    }
    out += '"';
}

void dump_number(double d, std::string& out) {
    // NaN / ±inf 不是合法 JSON 数值（%.17g 会输出 "nan" / "inf" 产生非法响应），
    // 按 JS JSON.stringify 口径输出 null；先判有限再转整型，避免越界转换的未定义行为
    if (!std::isfinite(d)) {
        out += "null";
        return;
    }
    // 整数值不带小数点；非整数用 %.17g（M1 换 yyjson 后为最短表示）
    if (d == static_cast<double>(static_cast<int64_t>(d)) &&
        d > -9.0e15 && d < 9.0e15) {
        char buf[32];
        std::snprintf(buf, sizeof buf, "%lld", static_cast<long long>(d));
        out += buf;
    } else {
        char buf[32];
        std::snprintf(buf, sizeof buf, "%.17g", d);
        out += buf;
    }
}

void dump_indent(std::string& out, int indent, int depth) {
    if (indent <= 0) return;
    out += '\n';
    out.append(size_t(indent * depth), ' ');
}

void dump_value(const Value& v, int indent, int depth, std::string& out) {
    switch (v.type()) {
    case Value::Type::Null:   out += "null"; break;
    case Value::Type::Bool:   out += v.as_bool() ? "true" : "false"; break;
    case Value::Type::Number: dump_number(v.as_number(), out); break;
    case Value::Type::String: dump_string(v.as_string(), out); break;
    case Value::Type::Array: {
        if (v.items().empty()) { out += "[]"; break; }
        out += '[';
        bool first = true;
        for (const Value& e : v.items()) {
            if (!first) out += ',';
            first = false;
            dump_indent(out, indent, depth + 1);
            dump_value(e, indent, depth + 1, out);
        }
        dump_indent(out, indent, depth);
        out += ']';
        break;
    }
    case Value::Type::Object: {
        if (v.members().empty()) { out += "{}"; break; }
        out += '{';
        bool first = true;
        for (const auto& m : v.members()) {
            if (!first) out += ',';
            first = false;
            dump_indent(out, indent, depth + 1);
            dump_string(m.first, out);
            out += ':';
            if (indent > 0) out += ' ';
            dump_value(m.second, indent, depth + 1, out);
        }
        dump_indent(out, indent, depth);
        out += '}';
        break;
    }
    }
}

} // namespace

const Value* Value::find(const std::string& key) const {
    if (type_ != Type::Object) return nullptr;
    for (const auto& m : obj_)
        if (m.first == key) return &m.second;
    return nullptr;
}

Value& Value::set(std::string key, Value v) {
    if (type_ != Type::Object) *this = Value::object();
    for (auto& m : obj_) {
        if (m.first == key) {
            m.second = std::move(v);
            return *this;
        }
    }
    obj_.emplace_back(std::move(key), std::move(v));
    return *this;
}

std::string Value::dump(int indent) const {
    std::string out;
    dump_value(*this, indent, 0, out);
    return out;
}

Value Value::parse(const std::string& text, std::string* error) {
    if (error) error->clear();
    Parser p(text);
    Value v = p.parse_value(0);
    if (!p.err.empty()) {
        if (error) *error = p.err;
        return Value();
    }
    p.skip_ws();
    if (p.i != p.s.size()) {
        if (error) *error = "offset " + std::to_string(p.i) + ": trailing characters";
        return Value();
    }
    return v;
}

} // namespace box::json

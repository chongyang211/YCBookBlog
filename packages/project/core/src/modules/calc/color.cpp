// calc.color —— 颜色工具：HEX / RGB / HSL 互转 + WCAG 对比度
// 输入支持 #RGB / #RGBA / #RRGGBB / #RRGGBBAA、rgb()/rgba()、hsl()；不合法输入返回中文报错
#include "abi/registry.hpp"
#include "box/box.h"
#include "support/json.hpp"
#include "support/numparse.hpp"

#include <cmath>
#include <cstdio>
#include <string>

namespace {

using box::json::Value;

struct Rgb {
    double r, g, b; // 0-255
    double a = 255; // 0-255
};

std::string trim_copy(const std::string& s) {
    size_t b = 0, e = s.size();
    while (b < e && (s[b] == ' ' || s[b] == '\t' || s[b] == '\n' || s[b] == '\r')) b++;
    while (e > b && (s[e - 1] == ' ' || s[e - 1] == '\t' || s[e - 1] == '\n' ||
                     s[e - 1] == '\r'))
        e--;
    return s.substr(b, e - b);
}

std::string lower_copy(const std::string& s) {
    std::string r = s;
    for (char& c : r)
        if (c >= 'A' && c <= 'Z') c = char(c - 'A' + 'a');
    return r;
}

int hex_digit(char c) {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return -1;
}

/* 解析 #RGB/#RGBA/#RRGGBB/#RRGGBBAA */
bool parse_hex(const std::string& s, Rgb* out) {
    const size_t len = s.size() - 1;
    auto pair = [&](size_t i) -> int {
        const int hi = hex_digit(s[i]), lo = hex_digit(s[i + 1]);
        if (hi < 0 || lo < 0) return -1;
        return hi * 16 + lo;
    };
    if (len == 3 || len == 4) {
        int r = hex_digit(s[1]), g = hex_digit(s[2]), b = hex_digit(s[3]);
        if (r < 0 || g < 0 || b < 0) return false;
        out->r = r * 17;
        out->g = g * 17;
        out->b = b * 17;
        if (len == 4) {
            const int a = hex_digit(s[4]);
            if (a < 0) return false;
            out->a = a * 17;
        }
        return true;
    }
    if (len == 6 || len == 8) {
        const int r = pair(1), g = pair(3), b = pair(5);
        if (r < 0 || g < 0 || b < 0) return false;
        out->r = r;
        out->g = g;
        out->b = b;
        if (len == 8) {
            const int a = pair(7);
            if (a < 0) return false;
            out->a = a;
        }
        return true;
    }
    return false;
}

/* 解析逗号分隔的数字分量；%后缀按百分比对 255/100 换算 */
bool parse_component(const std::string& s, double* out, bool* percent) {
    std::string t = trim_copy(s);
    if (t.empty()) return false;
    *percent = false;
    if (t.back() == '%') {
        *percent = true;
        t.pop_back();
    }
    // 数字（允许小数与负号，负数直接判非法）
    for (size_t i = 0; i < t.size(); i++) {
        const char c = t[i];
        if (c >= '0' && c <= '9') continue;
        if (c == '.' && t.find('.') == i) continue;
        return false;
    }
    if (t.empty() || t == ".") return false;
    // 超长数字串（如 400 位）会让 std::stod 抛 out_of_range 穿出 ABI 边界；按不可表示处理
    return box::numparse::parse_double(t, out);
}

bool parse_rgb(const std::string& s, Rgb* out) {
    // rgb(...) / rgba(...)：括号内 r, g, b[, a]
    const size_t open = s.find('(');
    if (open == std::string::npos || s.back() != ')') return false;
    const std::string body = s.substr(open + 1, s.size() - open - 2);
    double v[4] = {0, 0, 0, 255};
    bool pct[4] = {false, false, false, false};
    size_t idx = 0;
    size_t start = 0;
    while (start <= body.size()) {
        size_t end = body.find(',', start);
        if (end == std::string::npos) end = body.size();
        if (idx >= 4) return false;
        if (!parse_component(body.substr(start, end - start), &v[idx], &pct[idx]))
            return false;
        idx++;
        if (end == body.size()) break;
        start = end + 1;
    }
    if (idx < 3) return false;
    out->r = pct[0] ? v[0] * 2.55 : v[0];
    out->g = pct[1] ? v[1] * 2.55 : v[1];
    out->b = pct[2] ? v[2] * 2.55 : v[2];
    out->a = pct[3] ? v[3] * 2.55 : v[3];
    return true;
}

bool parse_hsl(const std::string& s, Rgb* out) {
    const size_t open = s.find('(');
    if (open == std::string::npos || s.back() != ')') return false;
    const std::string body = s.substr(open + 1, s.size() - open - 2);
    double v[3] = {0, 0, 0};
    bool pct[3] = {false, false, false};
    size_t idx = 0;
    size_t start = 0;
    while (start <= body.size()) {
        size_t end = body.find(',', start);
        if (end == std::string::npos) end = body.size();
        if (idx >= 3) return false;
        if (!parse_component(body.substr(start, end - start), &v[idx], &pct[idx]))
            return false;
        idx++;
        if (end == body.size()) break;
        start = end + 1;
    }
    if (idx != 3) return false;

    const double h = std::fmod(std::fmod(v[0], 360.0) + 360.0, 360.0);
    const double sat = v[1] / 100.0; // s/l 按 0-100 口径（带不带 % 皆可）
    const double lig = v[2] / 100.0;
    if (sat < 0 || sat > 1 || lig < 0 || lig > 1) return false;

    // HSL → RGB 标准公式
    const double c = (1 - std::fabs(2 * lig - 1)) * sat;
    const double x = c * (1 - std::fabs(std::fmod(h / 60.0, 2.0) - 1));
    const double m = lig - c / 2;
    double r = 0, g = 0, b = 0;
    if (h < 60) { r = c; g = x; }
    else if (h < 120) { r = x; g = c; }
    else if (h < 180) { g = c; b = x; }
    else if (h < 240) { g = x; b = c; }
    else if (h < 300) { r = x; b = c; }
    else { r = c; b = x; }
    out->r = (r + m) * 255;
    out->g = (g + m) * 255;
    out->b = (b + m) * 255;
    return true;
}

/* WCAG 相对亮度（0-1） */
double relative_luminance(const Rgb& c) {
    auto lin = [](double v) {
        v /= 255.0;
        return v <= 0.03928 ? v / 12.92 : std::pow((v + 0.055) / 1.055, 2.4);
    };
    return 0.2126 * lin(c.r) + 0.7152 * lin(c.g) + 0.0722 * lin(c.b);
}

double contrast_ratio(double l1, double l2) {
    const double hi = l1 > l2 ? l1 : l2;
    const double lo = l1 < l2 ? l1 : l2;
    return (hi + 0.05) / (lo + 0.05);
}

int invoke(const char* request_json, char** out_response_json) {
    if (!request_json || !out_response_json) {
        box::set_error("calc.color: null argument");
        return BOX_ERR_ARGS;
    }
    std::string err;
    Value req = Value::parse(request_json, &err);
    if (!err.empty()) {
        box::set_error("calc.color: 请求不是合法 JSON: " + err);
        return BOX_ERR_ARGS;
    }
    const Value* input = req.find("input");
    if (!input || !input->is_string()) {
        box::set_error("calc.color: 缺少字符串参数 input");
        return BOX_ERR_ARGS;
    }
    std::string text = trim_copy(input->as_string());

    const Value fail = [&]() {
        Value r = Value::object();
        r.set("ok", false);
        r.set("error", "无法解析颜色：" + text + "（支持 #RRGGBB、rgb(r,g,b)、hsl(h,s%,l%)）");
        return r;
    }();

    Rgb c;
    bool parsed = false;
    if (!text.empty() && text[0] == '#') {
        parsed = parse_hex(text, &c);
    } else {
        const std::string lo = lower_copy(text);
        if (lo.rfind("rgb", 0) == 0 && lo.find("hsl") == std::string::npos)
            parsed = parse_rgb(text, &c);
        else if (lo.rfind("hsl", 0) == 0) parsed = parse_hsl(text, &c);
    }
    if (!parsed || c.r < 0 || c.r > 255 || c.g < 0 || c.g > 255 || c.b < 0 ||
        c.b > 255 || c.a < 0 || c.a > 255) {
        *out_response_json = box::dup_cstr(fail.dump());
        return *out_response_json ? BOX_OK : BOX_ERR_INTERNAL;
    }

    // 输出 HEX（alpha < 255 时附 8 位）
    const auto byte = [](double v) { return int(v + 0.5); };
    char hex[16];
    if (c.a < 255)
        std::snprintf(hex, sizeof hex, "#%02X%02X%02X%02X", byte(c.r), byte(c.g),
                      byte(c.b), byte(c.a));
    else
        std::snprintf(hex, sizeof hex, "#%02X%02X%02X", byte(c.r), byte(c.g), byte(c.b));

    // HSL（整数口径）
    const double rr = c.r / 255, gg = c.g / 255, bb = c.b / 255;
    const double mx = rr > gg ? (rr > bb ? rr : bb) : (gg > bb ? gg : bb);
    const double mn = rr < gg ? (rr < bb ? rr : bb) : (gg < bb ? gg : bb);
    const double l = (mx + mn) / 2;
    double h = 0, s = 0;
    if (mx != mn) {
        const double d = mx - mn;
        s = l > 0.5 ? d / (2 - mx - mn) : d / (mx + mn);
        if (mx == rr) h = 60 * std::fmod((gg - bb) / d, 6.0);
        else if (mx == gg) h = 60 * ((bb - rr) / d + 2);
        else h = 60 * ((rr - gg) / d + 4);
        if (h < 0) h += 360;
    }
    char hsl[32];
    std::snprintf(hsl, sizeof hsl, "hsl(%.0f, %.0f%%, %.0f%%)", h, s * 100, l * 100);
    char rgb[32];
    std::snprintf(rgb, sizeof rgb, "rgb(%d, %d, %d)", byte(c.r), byte(c.g), byte(c.b));

    // WCAG 对比度：与纯白 / 纯黑
    const double lum = relative_luminance(c);
    const double cw = contrast_ratio(lum, 1.0);
    const double cb = contrast_ratio(lum, 0.0);
    const std::string suggest = cw >= 4.5 ? "白底用此色（对白底对比度达标 AA）"
                                         : cb >= cw ? "黑底用此色"
                                                    : "白底用此色";
    char cws[16], cbs[16];
    std::snprintf(cws, sizeof cws, "%.2f:1", cw);
    std::snprintf(cbs, sizeof cbs, "%.2f:1", cb);

    Value resp = Value::object();
    resp.set("ok", true);
    resp.set("input", text);
    resp.set("hex", std::string(hex));
    resp.set("rgb", std::string(rgb));
    resp.set("hsl", std::string(hsl));
    resp.set("alpha", c.a >= 255 ? Value(int64_t(100)) : Value(int64_t(c.a / 255 * 100)));
    resp.set("luminance", double(int(lum * 10000)) / 10000);
    resp.set("contrast_white", std::string(cws));
    resp.set("contrast_black", std::string(cbs));
    resp.set("suggest", suggest);
    resp.set("text", std::string(hex));
    *out_response_json = box::dup_cstr(resp.dump());
    return *out_response_json ? BOX_OK : BOX_ERR_INTERNAL;
}

static const box::Module box_module_color = {
    "calc.color",
    "calc",
    "颜色工具",
    R"([{"name":"input","type":"string","required":true}])",
    R"({"type":"keyvalue"})",
    &invoke,
};

BOX_REGISTER_MODULE(box_module_color)

} // namespace

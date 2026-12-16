// calc.unit —— 单位换算：长度 / 重量 / 温度 / 存储
#include "abi/registry.hpp"
#include "box/box.h"
#include "support/json.hpp"

#include <cmath>
#include <cstdio>
#include <string>
#include <vector>

namespace {

using box::json::Value;

struct Ratio { const char* id; double to_base; };

// 长度（基准：米）、重量（基准：千克）、存储（基准：字节，1024 进制）
const Ratio k_length[] = {
    {"mm", 0.001}, {"cm", 0.01}, {"m", 1.0}, {"km", 1000.0},
    {"in", 0.0254}, {"ft", 0.3048}, {"mi", 1609.344},
};
const Ratio k_weight[] = {
    {"g", 0.001}, {"kg", 1.0}, {"t", 1000.0}, {"lb", 0.45359237}, {"oz", 0.028349523125},
};
const Ratio k_storage[] = {
    {"b", 1.0}, {"kb", 1024.0}, {"mb", 1024.0 * 1024},
    {"gb", 1024.0 * 1024 * 1024}, {"tb", 1024.0 * 1024 * 1024 * 1024},
};

// 温度是仿射变换，单独走 c ↔ f / k
double temp_to_celsius(double v, const std::string& unit) {
    if (unit == "f") return (v - 32.0) * 5.0 / 9.0;
    if (unit == "k") return v - 273.15;
    return v; // c
}
double celsius_to(double c, const std::string& unit) {
    if (unit == "f") return c * 9.0 / 5.0 + 32.0;
    if (unit == "k") return c + 273.15;
    return c; // c
}

std::string join_ids(const Ratio* table, size_t n) {
    std::string s;
    for (size_t i = 0; i < n; i++) {
        if (i) s += " / ";
        s += table[i].id;
    }
    return s;
}

/* 数值展示：整数去掉小数点，小数最多 10 位有效（吸收二进制浮点尾差） */
std::string fmt_num(double v) {
    char buf[32];
    if (std::fabs(v) < 1e15 && v == std::floor(v)) {
        std::snprintf(buf, sizeof buf, "%.0f", v);
    } else {
        std::snprintf(buf, sizeof buf, "%.10g", v);
    }
    return buf;
}

bool convert(const std::string& category, double value, const std::string& from,
             const std::string& to, double* out, std::string* err) {
    if (category == "length" || category == "weight" || category == "storage") {
        const Ratio* table = category == "length" ? k_length
                            : category == "weight" ? k_weight
                                                   : k_storage;
        const size_t n = category == "length" ? sizeof k_length / sizeof k_length[0]
                        : category == "weight" ? sizeof k_weight / sizeof k_weight[0]
                                               : sizeof k_storage / sizeof k_storage[0];
        const Ratio* f = nullptr;
        const Ratio* t = nullptr;
        for (size_t i = 0; i < n; i++) {
            if (from == table[i].id) f = &table[i];
            if (to == table[i].id) t = &table[i];
        }
        if (!f || !t) {
            *err = "不支持的单位（" + category + " 可用单位：" + join_ids(table, n) + "）";
            return false;
        }
        *out = value * f->to_base / t->to_base;
        return true;
    }
    if (category == "temperature") {
        if ((from != "c" && from != "f" && from != "k") ||
            (to != "c" && to != "f" && to != "k")) {
            *err = "不支持的单位（temperature 可用单位：c / f / k）";
            return false;
        }
        *out = celsius_to(temp_to_celsius(value, from), to);
        return true;
    }
    *err = "不支持的分类（可选：length / weight / temperature / storage）";
    return false;
}

int invoke(const char* request_json, char** out_response_json) {
    if (!request_json || !out_response_json) {
        box::set_error("calc.unit: null argument");
        return BOX_ERR_ARGS;
    }
    std::string err;
    Value req = Value::parse(request_json, &err);
    if (!err.empty()) {
        box::set_error("calc.unit: 请求不是合法 JSON: " + err);
        return BOX_ERR_ARGS;
    }

    const Value* val = req.find("value");
    if (!val || !val->is_number()) {
        box::set_error("calc.unit: 缺少数值参数 value");
        return BOX_ERR_ARGS;
    }
    std::string category = "length";
    if (const Value* c = req.find("category")) category = c->as_string();
    std::string from = "m", to = "km";
    if (const Value* f = req.find("from")) from = f->as_string();
    if (const Value* t = req.find("to")) to = t->as_string();

    double result = 0;
    std::string cerr;
    if (!convert(category, val->as_number(), from, to, &result, &cerr)) {
        Value resp = Value::object();
        resp.set("ok", false);
        resp.set("error", cerr);
        *out_response_json = box::dup_cstr(resp.dump());
        return *out_response_json ? BOX_OK : BOX_ERR_INTERNAL;
    }

    const std::string text =
        fmt_num(val->as_number()) + " " + from + " = " + fmt_num(result) + " " + to;
    Value resp = Value::object();
    resp.set("ok", true);
    resp.set("category", category);
    resp.set("input", val->as_number());
    resp.set("from", from);
    resp.set("to", to);
    resp.set("result", result);
    resp.set("text", text);
    *out_response_json = box::dup_cstr(resp.dump());
    return *out_response_json ? BOX_OK : BOX_ERR_INTERNAL;
}

static const box::Module box_module_unit = {
    "calc.unit",
    "calc",
    "单位换算",
    R"([{"name":"value","type":"number","required":true},
        {"name":"category","type":"string","options":["length","weight","temperature","storage"],"default":"length"},
        {"name":"from","type":"string","default":"m"},
        {"name":"to","type":"string","default":"km"}])",
    R"({"type":"string","copyable":true})",
    &invoke,
};

BOX_REGISTER_MODULE(box_module_unit)

} // namespace

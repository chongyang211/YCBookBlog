// calc.radix —— 进制转换（2-36，uint64 范围）
#include "abi/registry.hpp"
#include "box/box.h"
#include "support/json.hpp"

#include <cstdint>
#include <cstdlib>
#include <string>

namespace {

using box::json::Value;

int clamp_int(double v, int lo, int hi) {
    const int i = int(v);
    return i < lo ? lo : (i > hi ? hi : i);
}

int invoke(const char* request_json, char** out_response_json) {
    if (!request_json || !out_response_json) {
        box::set_error("calc.radix: null argument");
        return BOX_ERR_ARGS;
    }
    std::string err;
    Value req = Value::parse(request_json, &err);
    if (!err.empty()) {
        box::set_error("calc.radix: 请求不是合法 JSON: " + err);
        return BOX_ERR_ARGS;
    }

    const Value* val = req.find("value");
    if (!val || !val->is_string()) {
        box::set_error("calc.radix: 缺少字符串参数 value");
        return BOX_ERR_ARGS;
    }
    const int from = clamp_int(req.find("from") ? req.find("from")->as_number(10) : 10, 2, 36);
    const int to   = clamp_int(req.find("to") ? req.find("to")->as_number(16) : 16, 2, 36);

    std::string input = val->as_string();
    // 去首尾空白
    while (!input.empty() && (input.front() == ' ' || input.front() == '\n' ||
                              input.front() == '\t'))
        input.erase(input.begin());
    while (!input.empty() && (input.back() == ' ' || input.back() == '\n' ||
                             input.back() == '\t'))
        input.pop_back();

    const Value resp_bad = [&]() {
        Value r = Value::object();
        r.set("ok", false);
        r.set("valid", false);
        r.set("error", "输入非法：" + input);
        r.set("from", from);
        r.set("to", to);
        return r;
    }();

    if (input.empty() || input == "-") {
        *out_response_json = box::dup_cstr(resp_bad.dump());
        return *out_response_json ? BOX_OK : BOX_ERR_INTERNAL;
    }

    bool negative = false;
    std::string digits = input;
    if (digits[0] == '-') {
        negative = true;
        digits.erase(digits.begin());
    }

    // 逐位累乘，溢出即拒
    unsigned long long acc = 0;
    for (char c : digits) {
        int d;
        if (c >= '0' && c <= '9') d = c - '0';
        else if (c >= 'a' && c <= 'z') d = c - 'a' + 10;
        else if (c >= 'A' && c <= 'Z') d = c - 'A' + 10;
        else d = 99;
        if (d >= from) {
            Value r = resp_bad;
            *out_response_json = box::dup_cstr(r.dump());
            return *out_response_json ? BOX_OK : BOX_ERR_INTERNAL;
        }
        const unsigned long long next = acc * unsigned(from) + unsigned(d);
        if (next < acc || acc > (~0ULL - unsigned(d)) / unsigned(from)) {
            Value r = Value::object();
            r.set("ok", false);
            r.set("valid", false);
            r.set("error", "数值超出 64 位无符号范围（约 1.8e19）");
            r.set("from", from);
            r.set("to", to);
            *out_response_json = box::dup_cstr(r.dump());
            return *out_response_json ? BOX_OK : BOX_ERR_INTERNAL;
        }
        acc = next;
    }

    // 输出为 to 进制字符串
    std::string out_digits;
    unsigned long long v = acc;
    do {
        const int d = int(v % unsigned(to));
        out_digits.push_back(d < 10 ? char('0' + d) : char('a' + d - 10));
        v /= unsigned(to);
    } while (v != 0);
    if (negative) out_digits.push_back('-');
    std::string result(out_digits.rbegin(), out_digits.rend());

    Value resp = Value::object();
    resp.set("ok", true);
    resp.set("valid", true);
    resp.set("from", from);
    resp.set("to", to);
    resp.set("input", input);
    resp.set("result", result);
    resp.set("text", result);
    *out_response_json = box::dup_cstr(resp.dump());
    return *out_response_json ? BOX_OK : BOX_ERR_INTERNAL;
}

static const box::Module box_module_radix = {
    "calc.radix",
    "calc",
    "进制转换",
    R"([{"name":"value","type":"string","required":true},
        {"name":"from","type":"int","min":2,"max":36,"default":10},
        {"name":"to","type":"int","min":2,"max":36,"default":16}])",
    R"({"type":"string","copyable":true})",
    &invoke,
};

BOX_REGISTER_MODULE(box_module_radix)

} // namespace

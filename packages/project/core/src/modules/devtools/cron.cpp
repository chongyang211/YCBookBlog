// devtools.cron —— 5 字段 cron 解析 + 下一次（N 次）执行时间
// 支持 * , - / 与周日 0/7 双写；dom 与 dow 同时受限时按 Vixie 语义取并集；
// 时区口径固定为 UTC（wasm 核心无本地时区）
#include "abi/registry.hpp"
#include "box/box.h"
#include "support/json.hpp"
#include "support/numparse.hpp"

#include <bitset>
#include <cstdio>
#include <ctime>
#include <set>
#include <string>
#include <vector>

namespace {

using box::json::Value;

struct Field {
    std::bitset<60> mins;   // 分钟 0-59
    std::bitset<24> hours;  // 小时 0-23
    std::bitset<32> days;   // 日 1-31（[0] 不用）
    std::bitset<13> months; // 月 1-12（[0] 不用；13 容纳 tm_mon+1=12 的测试下标）
    std::bitset<7> weekdays;// 周 0-6（0=周日，7 归一到 0）
    std::string raw[5];
    bool dom_restricted = false, dow_restricted = false;
};

/* 解析单个数值字段：支持 * , - / ；返回是否合法 */
bool parse_field(const std::string& raw, int lo, int hi, std::bitset<64>* out,
                 std::string* err) {
    if (raw.empty()) {
        *err = "存在空字段";
        return false;
    }
    out->reset();
    size_t pos = 0;
    while (pos < raw.size()) {
        const size_t comma = raw.find(',', pos);
        const std::string part = raw.substr(pos, comma == std::string::npos ? std::string::npos
                                                                            : comma - pos);
        pos = comma == std::string::npos ? raw.size() : comma + 1;
        // step（long long：`v += step` 在 64 位下不会回绕，配合下方循环条件避免超大步长死循环）
        long long step = 1;
        std::string range = part;
        const size_t slash = part.find('/');
        if (slash != std::string::npos) {
            range = part.substr(0, slash);
            const std::string step_str = part.substr(slash + 1);
            if (step_str.empty() || step_str.find_first_not_of("0123456789") !=
                                        std::string::npos ||
                !box::numparse::parse_int(step_str, &step)) {
                *err = "步长必须是正整数：" + part;
                return false;
            }
            if (step < 1) {
                *err = "步长必须 ≥ 1：" + part;
                return false;
            }
        }
        long long a = lo, b = hi;
        if (range != "*") {
            const size_t dash = range.find('-');
            if (dash != std::string::npos) {
                const std::string lhs = range.substr(0, dash);
                const std::string rhs = range.substr(dash + 1);
                if (lhs.empty() || rhs.empty() ||
                    lhs.find_first_not_of("0123456789") != std::string::npos ||
                    rhs.find_first_not_of("0123456789") != std::string::npos ||
                    !box::numparse::parse_int(lhs, &a) || !box::numparse::parse_int(rhs, &b)) {
                    *err = "区间写法非法：" + range;
                    return false;
                }
            } else {
                if (range.find_first_not_of("0123456789") != std::string::npos ||
                    !box::numparse::parse_int(range, &a)) {
                    *err = "字段含非法字符：" + part;
                    return false;
                }
                b = a;
            }
            if (a < lo || b > hi || a > b) {
                *err = "取值超出范围 [" + std::to_string(lo) + "," + std::to_string(hi) +
                       "]：" + range;
                return false;
            }
        } else if (slash != std::string::npos) {
            a = lo; // */n 从下界起跳
        }
        for (long long v = a; v <= b; v += step) out->set(size_t(v));
    }
    return true;
}

bool parse_cron(const std::string& expr, Field* f, std::string* err) {
    std::vector<std::string> parts;
    size_t start = 0;
    for (size_t i = 0; i <= expr.size(); i++) {
        if (i == expr.size() || expr[i] == ' ' || expr[i] == '\t') {
            if (i > start) parts.push_back(expr.substr(start, i - start));
            start = i + 1;
        }
    }
    if (parts.size() != 5) {
        *err = "需要 5 个字段（分 时 日 月 周），实际 " + std::to_string(parts.size()) +
               " 个";
        return false;
    }
    // 周：7 视为 0（周日）
    std::bitset<64> mins, hours, days, months, dows;
    if (!parse_field(parts[0], 0, 59, &mins, err)) return false;
    if (!parse_field(parts[1], 0, 23, &hours, err)) return false;
    if (!parse_field(parts[2], 1, 31, &days, err)) return false;
    if (!parse_field(parts[3], 1, 12, &months, err)) return false;
    if (!parse_field(parts[4], 0, 7, &dows, err)) return false;
    f->mins = std::bitset<60>(mins.to_ullong());
    f->hours = std::bitset<24>(hours.to_ullong());
    f->days = std::bitset<32>(days.to_ullong());
    f->months = std::bitset<13>(months.to_ullong());
    for (int d = 0; d <= 7; d++)
        if (dows.test(size_t(d))) f->weekdays.set(size_t(d == 7 ? 0 : d));
    for (int i = 0; i < 5; i++) f->raw[i] = parts[i];
    f->dom_restricted = parts[2] != "*";
    f->dow_restricted = parts[4] != "*";
    return true;
}

/* 候选日是否命中（dom/dow 并集语义） */
bool day_matches(const Field& f, int dom, int dow) {
    const bool dom_ok = f.days.test(size_t(dom));
    const bool dow_ok = f.weekdays.test(size_t(dow));
    if (f.dom_restricted && f.dow_restricted) return dom_ok || dow_ok;
    return dom_ok && dow_ok;
}

std::string iso_utc(int64_t sec) {
    const time_t t = time_t(sec);
    std::tm tmv{};
#ifdef _WIN32
    gmtime_s(&tmv, &t);
#else
    gmtime_r(&t, &tmv);
#endif
    char buf[32];
    std::snprintf(buf, sizeof buf, "%04d-%02d-%02dT%02d:%02d:00Z", tmv.tm_year + 1900,
                  tmv.tm_mon + 1, tmv.tm_mday, tmv.tm_hour, tmv.tm_min);
    return buf;
}

int invoke(const char* request_json, char** out_response_json) {
    if (!request_json || !out_response_json) {
        box::set_error("devtools.cron: null argument");
        return BOX_ERR_ARGS;
    }
    std::string err;
    Value req = Value::parse(request_json, &err);
    if (!err.empty()) {
        box::set_error("devtools.cron: 请求不是合法 JSON: " + err);
        return BOX_ERR_ARGS;
    }
    const Value* expr = req.find("expr");
    if (!expr || !expr->is_string() || expr->as_string().empty()) {
        box::set_error("devtools.cron: 缺少非空字符串参数 expr");
        return BOX_ERR_ARGS;
    }
    Field f;
    if (!parse_cron(expr->as_string(), &f, &err)) {
        Value resp = Value::object();
        resp.set("ok", false);
        resp.set("error", err);
        *out_response_json = box::dup_cstr(resp.dump());
        return *out_response_json ? BOX_OK : BOX_ERR_INTERNAL;
    }
    int count = 5;
    if (const Value* v = req.find("count")) {
        count = int(v->as_number(5));
        if (count < 1) count = 1;
        if (count > 20) count = 20;
    }
    // 起点：显式 ts（秒）或当前时间，向后取整到下一分钟
    int64_t start_sec;
    if (const Value* v = req.find("ts"); v && v->is_number()) {
        const double ts = v->as_number(0);
        start_sec = ts < 1e11 ? int64_t(ts) : int64_t(ts / 1000.0);
    } else {
        start_sec = int64_t(std::time(nullptr));
    }
    start_sec = start_sec / 60 * 60 + 60; // 下一整分钟开始

    Value next = Value::array();
    // 逐分钟扫描，上限约 3 年（防「2 月 30 日」这类永不命中的表达式卡死）
    constexpr int64_t k_max_minutes = 366 * 24 * 60 * 3;
    for (int64_t i = 0; i < k_max_minutes && int(next.items().size()) < count; i++) {
        const int64_t sec = start_sec + i * 60;
        const time_t t = time_t(sec);
        std::tm tmv{};
#ifdef _WIN32
        gmtime_s(&tmv, &t);
#else
        gmtime_r(&t, &tmv);
#endif
        if (!f.mins.test(size_t(tmv.tm_min))) continue;
        if (!f.hours.test(size_t(tmv.tm_hour))) continue;
        if (!f.months.test(size_t(tmv.tm_mon + 1))) continue;
        if (!day_matches(f, tmv.tm_mday, tmv.tm_wday)) continue;
        Value item = Value::object();
        item.set("iso", iso_utc(sec));
        item.set("epoch_s", sec);
        next.push(std::move(item));
    }

    Value resp = Value::object();
    resp.set("ok", true);
    Value desc = Value::object();
    desc.set("minute", f.raw[0]);
    desc.set("hour", f.raw[1]);
    desc.set("day_of_month", f.raw[2]);
    desc.set("month", f.raw[3]);
    desc.set("day_of_week", f.raw[4]);
    resp.set("fields", std::move(desc));
    resp.set("next", std::move(next));
    if (resp.find("next") && int(resp.find("next")->items().size()) < count)
        resp.set("note", "在约 3 年窗口内只找到 " +
                             std::to_string(resp.find("next")->items().size()) +
                             " 次命中（表达式可能近乎永不执行）");
    *out_response_json = box::dup_cstr(resp.dump());
    return *out_response_json ? BOX_OK : BOX_ERR_INTERNAL;
}

static const box::Module box_module_cron = {
    "devtools.cron",
    "devtools",
    "Cron 解析",
    R"([{"name":"expr","type":"string","required":true},
        {"name":"count","type":"int","min":1,"max":20,"default":5},
        {"name":"ts","type":"number"}])",
    R"({"type":"cron"})",
    &invoke,
};

BOX_REGISTER_MODULE(box_module_cron)

} // namespace

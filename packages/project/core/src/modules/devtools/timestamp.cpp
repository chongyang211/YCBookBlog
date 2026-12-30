// devtools.timestamp —— Unix 时间戳与 ISO 8601 UTC 互转
// 入参优先级：text（日期文本反向解析）> ts（数字）> 当前时刻
// ts 秒/毫秒自动识别（|ts| < 1e11 视为秒）；text 支持 ISO 8601 及常见日期文本（无时区按 UTC）
#include "abi/registry.hpp"
#include "box/box.h"
#include "support/datetime.hpp"
#include "support/json.hpp"
#include "support/numparse.hpp"

#include <chrono>
#include <cmath>
#include <ctime>
#include <string>

namespace {

using box::json::Value;
using box::datetime::days_from_civil;

bool is_leap(int64_t y) { return (y % 4 == 0 && y % 100 != 0) || y % 400 == 0; }

std::string trim_copy(const std::string& s) {
    size_t b = 0, e = s.size();
    while (b < e && (s[b] == ' ' || s[b] == '\t' || s[b] == '\n' || s[b] == '\r')) b++;
    while (e > b && (s[e - 1] == ' ' || s[e - 1] == '\t' || s[e - 1] == '\n' ||
                     s[e - 1] == '\r'))
        e--;
    return s.substr(b, e - b);
}

/* 解析日期文本 → epoch 毫秒；失败返回 false */
bool parse_date_text(const std::string& raw, int64_t* out_ms, std::string* why) {
    const std::string s = trim_copy(raw);
    // 数字整体（纯数字文本按时间戳口径处理，秒/毫秒与 ts 入参同规则）
    if (!s.empty() && s.find_first_not_of("0123456789") == std::string::npos) {
        // 不用 std::stod：超长数字串会抛 out_of_range 穿出 ABI 边界
        long long iv = 0;
        double v = 0.0;
        if (box::numparse::parse_int(s, &iv)) v = double(iv);
        else if (!box::numparse::parse_double(s, &v) || !(std::fabs(v) < 9.0e18)) {
            // 1e71 这类数字是合法 double，但转 int64_t 会越界（未定义行为），必须在这里拦住
            *why = "数字过大，无法表示";
            return false;
        }
        *out_ms = std::fabs(v) < 1e11 ? int64_t(v * 1000.0) : int64_t(v);
        return true;
    }

    const auto digits = [&](size_t pos, size_t count) -> int {
        int v = 0;
        for (size_t k = 0; k < count; k++) {
            if (pos + k >= s.size() || s[pos + k] < '0' || s[pos + k] > '9') return -1;
            v = v * 10 + (s[pos + k] - '0');
        }
        return v;
    };

    // 日期部分：YYYY-MM-DD
    const int y = digits(0, 4);
    if (y < 0 || s.size() < 10 || s[4] != '-' || s[7] != '-') {
        *why = "日期应为 YYYY-MM-DD 开头";
        return false;
    }
    const int mo = digits(5, 2), d = digits(8, 2);
    if (mo < 1 || mo > 12) {
        *why = "月份应在 1-12";
        return false;
    }
    const int dim[] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
    const int max_d = mo == 2 && is_leap(y) ? 29 : dim[mo - 1];
    if (d < 1 || d > max_d) {
        *why = mo == 2 && d == 29 ? "该年不是闰年，2 月没有 29 日" : "日超出该月天数";
        return false;
    }

    int64_t ms = days_from_civil(y, unsigned(mo), unsigned(d)) * 86400000;

    // 时间部分（可选）：[ T]HH:MM[:SS[.fff]]
    size_t i = 10;
    if (i < s.size() && (s[i] == 'T' || s[i] == ' ')) {
        i++;
        const int hh = digits(i, 2);
        if (hh < 0 || i + 2 >= s.size() || s[i + 2] != ':') {
            *why = "时间应为 HH:MM";
            return false;
        }
        const int mi = digits(i + 3, 2);
        if (mi < 0 || mi > 59) {
            *why = "分钟应在 00-59";
            return false;
        }
        if (hh > 24) {
            *why = "小时应在 00-24";
            return false;
        }
        if (hh == 24 && mi != 0) {
            *why = "24 点只接受 24:00 整";
            return false;
        }
        i += 5;
        int ss = 0;
        double frac = 0;
        if (i < s.size() && s[i] == ':') {
            ss = digits(i + 1, 2);
            if (ss < 0 || ss > 59) {
                *why = "秒应在 00-59";
                return false;
            }
            i += 3;
            if (i < s.size() && s[i] == '.') {
                i++;
                double scale = 0.1;
                while (i < s.size() && s[i] >= '0' && s[i] <= '9') {
                    frac += (s[i] - '0') * scale;
                    scale /= 10;
                    i++;
                }
            }
        }
        ms += int64_t(hh) * 3600000 + int64_t(mi) * 60000 + int64_t(ss) * 1000 +
              int64_t(frac * 1000);

        // 时区部分（可选）：Z / ±HH[:MM] / ±HHMM
        if (i < s.size()) {
            if (s[i] == 'Z' || s[i] == 'z') {
                i++;
            } else if (s[i] == '+' || s[i] == '-') {
                const int sign = s[i] == '+' ? 1 : -1;
                i++;
                const int oh = digits(i, 2);
                if (oh < 0 || oh > 23) {
                    *why = "时区偏移小时应在 00-23";
                    return false;
                }
                i += 2;
                int om = 0;
                if (i < s.size() && s[i] == ':') {
                    om = digits(i + 1, 2);
                    if (om < 0 || om > 59) {
                        *why = "时区偏移分钟应在 00-59";
                        return false;
                    }
                    i += 3;
                } else if (i + 1 < s.size() && s[i] >= '0' && s[i] <= '9') {
                    om = digits(i, 2);
                    if (om < 0 || om > 59) {
                        *why = "时区偏移分钟应在 00-59";
                        return false;
                    }
                    i += 2;
                }
                ms -= sign * (int64_t(oh) * 3600000 + int64_t(om) * 60000);
            } else {
                *why = std::string("无法识别的时区写法：") + s[i];
                return false;
            }
        }
        if (i != s.size()) {
            *why = "末尾存在无法识别的内容";
            return false;
        }
    } else if (i < s.size()) {
        *why = "日期之后应为时间（空格或 T 分隔）";
        return false;
    }
    *out_ms = ms;
    return true;
}

int invoke(const char* request_json, char** out_response_json) {
    if (!request_json || !out_response_json) {
        box::set_error("devtools.timestamp: null argument");
        return BOX_ERR_ARGS;
    }
    std::string err;
    Value req = Value::parse(request_json, &err);
    if (!err.empty()) {
        box::set_error("devtools.timestamp: 请求不是合法 JSON: " + err);
        return BOX_ERR_ARGS;
    }

    // 目标时间：text 反向解析优先；其次显式 ts；否则当前时刻
    int64_t ms = 0;
    bool now = false;
    if (const Value* v = req.find("text"); v && v->is_string() && !v->as_string().empty()) {
        std::string why;
        if (!parse_date_text(v->as_string(), &ms, &why)) {
            Value r = Value::object();
            r.set("ok", false);
            r.set("error", "无法解析时间文本「" + v->as_string() + "」：" + why);
            *out_response_json = box::dup_cstr(r.dump());
            return *out_response_json ? BOX_OK : BOX_ERR_INTERNAL;
        }
    } else if (const Value* v = req.find("ts"); v && v->is_number()) {
        const double ts = v->as_number(0);
        // |ts| < 1e11 → 秒（覆盖到 5138 年的秒级值）；否则按毫秒
        // 同 text 路径：超出 int64 的 ts 不能直接强转
        if (!(std::fabs(ts) < 9.0e18)) {
            Value r = Value::object();
            r.set("ok", false);
            r.set("error", "ts 超出可表示范围");
            *out_response_json = box::dup_cstr(r.dump());
            return *out_response_json ? BOX_OK : BOX_ERR_INTERNAL;
        }
        ms = ts < 1e11 && ts > -1e11 ? int64_t(ts * 1000.0) : int64_t(ts);
    } else {
        now = true;
        ms = int64_t(std::chrono::duration_cast<std::chrono::milliseconds>(
                         std::chrono::system_clock::now().time_since_epoch())
                         .count());
    }

    // 平台 time_t 秒级换算（wasm 与桌面端均为 UTC 语义）
    const time_t secs = time_t(ms / 1000);
    std::tm tmv{};
#ifdef _WIN32
    gmtime_s(&tmv, &secs);
#else
    gmtime_r(&secs, &tmv);
#endif

    char iso[64], readable[64];
    std::snprintf(iso, sizeof iso, "%04d-%02d-%02dT%02d:%02d:%02dZ", tmv.tm_year + 1900,
                  tmv.tm_mon + 1, tmv.tm_mday, tmv.tm_hour, tmv.tm_min, tmv.tm_sec);
    std::snprintf(readable, sizeof readable, "%04d-%02d-%02d %02d:%02d:%02d UTC",
                  tmv.tm_year + 1900, tmv.tm_mon + 1, tmv.tm_mday, tmv.tm_hour, tmv.tm_min,
                  tmv.tm_sec);
    static const char* k_wday[] = {"日", "一", "二", "三", "四", "五", "六"};

    Value resp = Value::object();
    resp.set("ok", true);
    resp.set("now", now);
    resp.set("epoch_s", ms / 1000);
    resp.set("epoch_ms", ms);
    resp.set("iso", iso);
    resp.set("readable", readable);
    resp.set("weekday", std::string("周") + k_wday[tmv.tm_wday]);
    resp.set("text", std::string(iso));
    *out_response_json = box::dup_cstr(resp.dump());
    return *out_response_json ? BOX_OK : BOX_ERR_INTERNAL;
}

static const box::Module box_module_timestamp = {
    "devtools.timestamp",
    "devtools",
    "时间戳转换",
    R"([{"name":"ts","type":"number"},
        {"name":"text","type":"string"}])",
    R"({"type":"string","copyable":true})",
    &invoke,
};

BOX_REGISTER_MODULE(box_module_timestamp)

} // namespace

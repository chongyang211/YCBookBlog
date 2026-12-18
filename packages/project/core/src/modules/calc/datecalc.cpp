// calc.datecalc —— 日期计算：两日期差 / 加减天数 / 工作日统计
// UTC 口径（days_from_civil/civil_from_days，Hinnant 算法）；星期自 1970-01-01（周四）推算
// 工作日口径：周一至周五，不含法定节假日与调休（如需节假日表另议）
#include "abi/registry.hpp"
#include "box/box.h"
#include "support/json.hpp"

#include <cstdio>
#include <string>
#include <utility>

namespace {

using box::json::Value;

int64_t days_from_civil(int64_t y, unsigned m, unsigned d) {
    y -= m <= 2;
    const int64_t era = (y >= 0 ? y : y - 399) / 400;
    const unsigned yoe = unsigned(y - era * 400);
    const unsigned doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1;
    const unsigned doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
    return era * 146097 + int64_t(doe) - 719468;
}

void civil_from_days(int64_t z, int64_t* y, unsigned* m, unsigned* d) {
    z += 719468;
    const int64_t era = (z >= 0 ? z : z - 146096) / 146097;
    const unsigned doe = unsigned(z - era * 146097);
    const unsigned yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
    const int64_t yy = int64_t(yoe) + era * 400;
    const unsigned doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
    const unsigned mp = (5 * doy + 2) / 153;
    *d = doy - (153 * mp + 2) / 5 + 1;
    *m = mp < 10 ? mp + 3 : mp - 9;
    *y = yy + (*m <= 2);
}

bool is_leap(int64_t y) { return (y % 4 == 0 && y % 100 != 0) || y % 400 == 0; }

/* 严格 YYYY-MM-DD → epoch 天数；失败返回 false 并给中文原因 */
bool parse_ymd(const std::string& s, int64_t* out_days, std::string* why) {
    const auto digits = [&](size_t pos, size_t count) -> int {
        int v = 0;
        for (size_t k = 0; k < count; k++) {
            if (pos + k >= s.size() || s[pos + k] < '0' || s[pos + k] > '9') return -1;
            v = v * 10 + (s[pos + k] - '0');
        }
        return v;
    };
    if (s.size() != 10 || s[4] != '-' || s[7] != '-') {
        *why = "日期格式应为 YYYY-MM-DD";
        return false;
    }
    const int y = digits(0, 4), mo = digits(5, 2), d = digits(8, 2);
    if (y < 0 || mo < 0 || d < 0) {
        *why = "日期含非数字字符";
        return false;
    }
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
    *out_days = days_from_civil(y, unsigned(mo), unsigned(d));
    return true;
}

/* epoch 天数 → YYYY-MM-DD */
std::string fmt_days(int64_t z) {
    int64_t y;
    unsigned m, d;
    civil_from_days(z, &y, &m, &d);
    char buf[32];
    std::snprintf(buf, sizeof(buf), "%04lld-%02u-%02u", static_cast<long long>(y), m, d);
    return buf;
}

/* 星期（0=周一 … 6=周日）；1970-01-01 是周四 */
unsigned weekday_of(int64_t days) {
    int64_t w = (days + 3) % 7;
    if (w < 0) w += 7;
    return unsigned(w);
}

const char* weekday_name(unsigned w) {
    static const char* names[] = {"周一", "周二", "周三", "周四", "周五", "周六", "周日"};
    return names[w];
}

std::string fmt_date_with_weekday(int64_t days) {
    return fmt_days(days) + "（" + weekday_name(weekday_of(days)) + "）";
}

/* [a, b] 闭区间工作日数与周末数；a > b 时自动交换并标注方向 */
void count_workdays(int64_t a, int64_t b, int64_t* work, int64_t* weekend, bool* reversed) {
    *reversed = a > b;
    if (a > b) std::swap(a, b);
    *work = 0;
    *weekend = 0;
    for (int64_t z = a; z <= b; z++) {
        const unsigned w = weekday_of(z);
        if (w >= 5) (*weekend)++;
        else (*work)++;
    }
}

Value date_object(int64_t days, const char* key_prefix) {
    Value v = Value::object();
    v.set(std::string(key_prefix) + "date", fmt_days(days));
    v.set(std::string(key_prefix) + "weekday", weekday_name(weekday_of(days)));
    return v;
}

int invoke(const char* request_json, char** out_response_json) {
    if (!request_json || !out_response_json) {
        box::set_error("calc.datecalc: null argument");
        return BOX_ERR_ARGS;
    }
    std::string err;
    Value req = Value::parse(request_json, &err);
    if (!err.empty()) {
        box::set_error("calc.datecalc: 请求不是合法 JSON: " + err);
        return BOX_ERR_ARGS;
    }

    std::string mode = "diff";
    if (const Value* v = req.find("mode"); v && v->is_string()) mode = v->as_string();
    if (mode != "diff" && mode != "add" && mode != "workdays") {
        Value r = Value::object();
        r.set("ok", false);
        r.set("error", "无效模式（可选 diff/add/workdays）");
        *out_response_json = box::dup_cstr(r.dump());
        return *out_response_json ? BOX_OK : BOX_ERR_INTERNAL;
    }

    const Value* d1v = req.find("date1");
    if (!d1v || !d1v->is_string()) {
        box::set_error("calc.datecalc: 缺少字符串参数 date1");
        return BOX_ERR_ARGS;
    }
    int64_t d1 = 0;
    std::string why;
    if (!parse_ymd(d1v->as_string(), &d1, &why)) {
        Value r = Value::object();
        r.set("ok", false);
        r.set("error", "date1 无效：" + why);
        *out_response_json = box::dup_cstr(r.dump());
        return *out_response_json ? BOX_OK : BOX_ERR_INTERNAL;
    }

    Value resp = Value::object();
    resp.set("ok", true);
    resp.set("mode", mode);

    if (mode == "diff" || mode == "workdays") {
        const Value* d2v = req.find("date2");
        if (!d2v || !d2v->is_string()) {
            Value r = Value::object();
            r.set("ok", false);
            r.set("error", "模式 " + mode + " 需要参数 date2（YYYY-MM-DD）");
            *out_response_json = box::dup_cstr(r.dump());
            return *out_response_json ? BOX_OK : BOX_ERR_INTERNAL;
        }
        int64_t d2 = 0;
        if (!parse_ymd(d2v->as_string(), &d2, &why)) {
            Value r = Value::object();
            r.set("ok", false);
            r.set("error", "date2 无效：" + why);
            *out_response_json = box::dup_cstr(r.dump());
            return *out_response_json ? BOX_OK : BOX_ERR_INTERNAL;
        }
        resp.set("date1", std::move(date_object(d1, "")));
        resp.set("date2", std::move(date_object(d2, "")));
        if (mode == "diff") {
            const int64_t delta = d2 - d1;
            // 周数向下取整，余数恒 0-6（-10 天 = -2 周 + 4 天）
            const int64_t weeks = delta >= 0 ? delta / 7 : -((-delta + 6) / 7);
            const int64_t rem = delta - weeks * 7;
            resp.set("days", delta);
            resp.set("weeks_days", std::to_string(weeks) + " 周 + " + std::to_string(rem) + " 天");
            resp.set("hours", delta * 24);
        } else {
            bool reversed = false;
            int64_t work = 0, weekend = 0;
            count_workdays(d1, d2, &work, &weekend, &reversed);
            resp.set("workdays", work);
            resp.set("weekend_days", weekend);
            resp.set("total_days", work + weekend);
            resp.set("reversed", reversed);
            resp.set("note", "工作日口径：周一至周五，不含法定节假日与调休");
        }
    } else {
        const Value* dv = req.find("days");
        if (!dv || !dv->is_number()) {
            Value r = Value::object();
            r.set("ok", false);
            r.set("error", "模式 add 需要数字参数 days（可负）");
            *out_response_json = box::dup_cstr(r.dump());
            return *out_response_json ? BOX_OK : BOX_ERR_INTERNAL;
        }
        const int64_t days = int64_t(dv->as_number());
        const int64_t target = d1 + days;
        resp.set("base", std::move(date_object(d1, "")));
        resp.set("delta_days", days);
        Value out = Value::object();
        out.set("date", fmt_days(target));
        out.set("weekday", weekday_name(weekday_of(target)));
        resp.set("result", std::move(out));
    }

    *out_response_json = box::dup_cstr(resp.dump());
    return *out_response_json ? BOX_OK : BOX_ERR_INTERNAL;
}

static const box::Module box_module_datecalc = {
    "calc.datecalc",
    "calc",
    "日期计算",
    R"([{"name":"mode","type":"string","options":["diff","add","workdays"],"default":"diff"},
        {"name":"date1","type":"string","required":true,"placeholder":"YYYY-MM-DD"},
        {"name":"date2","type":"string","required":false,"placeholder":"YYYY-MM-DD（diff/workdays 模式必填）"},
        {"name":"days","type":"int","required":false,"placeholder":"加减天数（add 模式必填，可负）"}])",
    R"({"type":"json-tree"})",
    &invoke,
};

BOX_REGISTER_MODULE(box_module_datecalc)

} // namespace

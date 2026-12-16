// devtools.timestamp —— Unix 时间戳与 ISO 8601 UTC 互转
// 秒/毫秒自动识别（|ts| < 1e11 视为秒）；不传 ts 时取当前时间
#include "abi/registry.hpp"
#include "box/box.h"
#include "support/json.hpp"

#include <chrono>
#include <ctime>
#include <string>

namespace {

using box::json::Value;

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

    // 目标时间：显式 ts 优先；否则当前时刻
    int64_t ms;
    bool now = false;
    if (const Value* v = req.find("ts"); v && v->is_number()) {
        const double ts = v->as_number(0);
        // |ts| < 1e11 → 秒（覆盖到 5138 年的秒级值）；否则按毫秒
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
    R"([{"name":"ts","type":"number"}])",
    R"({"type":"string","copyable":true})",
    &invoke,
};

BOX_REGISTER_MODULE(box_module_timestamp)

} // namespace

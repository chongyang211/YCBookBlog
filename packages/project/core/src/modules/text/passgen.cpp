// text.passgen —— 密码生成器（字符类别可选，可排除易混淆字符）
#include "abi/registry.hpp"
#include "box/box.h"
#include "support/json.hpp"

#include <cstdint>
#include <ctime>
#include <string>

namespace {

using box::json::Value;

/* splitmix64：小而健壮的确定性随机源（传 seed 时结果可复现，便于测试） */
uint64_t splitmix64(uint64_t* state) {
    uint64_t z = (*state += 0x9E3779B97F4A7C15ULL);
    z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ULL;
    z = (z ^ (z >> 27)) * 0x94D049BB133111EBULL;
    return z ^ (z >> 31);
}

int invoke(const char* request_json, char** out_response_json) {
    if (!request_json || !out_response_json) {
        box::set_error("text.passgen: null argument");
        return BOX_ERR_ARGS;
    }
    std::string err;
    Value req = Value::parse(request_json, &err);
    if (!err.empty()) {
        box::set_error("text.passgen: 请求不是合法 JSON: " + err);
        return BOX_ERR_ARGS;
    }

    const int length = [&] {
        const Value* v = req.find("length");
        if (!v) return 16;
        int n = int(v->as_number(16));
        if (n < 4) n = 4;
        if (n > 64) n = 64;
        return n;
    }();
    const bool upper = req.find("upper") ? req.find("upper")->as_bool(true) : true;
    const bool lower = req.find("lower") ? req.find("lower")->as_bool(true) : true;
    const bool digits = req.find("digits") ? req.find("digits")->as_bool(true) : true;
    const bool symbols = req.find("symbols") ? req.find("symbols")->as_bool(true) : true;
    const bool exclude_ambiguous =
        req.find("exclude_ambiguous") ? req.find("exclude_ambiguous")->as_bool(false) : false;

    std::string pool;
    if (upper) pool += "ABCDEFGHIJKLMNOPQRSTUVWXYZ";
    if (lower) pool += "abcdefghijklmnopqrstuvwxyz";
    if (digits) pool += "0123456789";
    if (symbols) pool += "!@#$%^&*()-_=+[]{};:,.<>?/~";
    if (exclude_ambiguous) {
        const std::string ambiguous = "0O1lI|`'\"";
        std::string kept;
        for (char c : pool)
            if (ambiguous.find(c) == std::string::npos) kept.push_back(c);
        pool = std::move(kept);
    }
    if (pool.empty()) {
        Value resp = Value::object();
        resp.set("ok", false);
        resp.set("error", "请至少勾选一个字符类别");
        *out_response_json = box::dup_cstr(resp.dump());
        return *out_response_json ? BOX_OK : BOX_ERR_INTERNAL;
    }

    // 种子：显式传 seed 时完全可复现；否则优先用桥接注入的 _box_entropy（真随机）；
    // 都没有时退回时间×地址混合
    uint64_t state = [&] {
        const Value* s = req.find("seed");
        if (s) return uint64_t(int64_t(s->as_number(0)));
        if (const Value* e = req.find("_box_entropy"); e && e->is_string()) {
            const std::string& hex = e->as_string();
            const auto hv = [](char c) {
                if (c >= '0' && c <= '9') return c - '0';
                if (c >= 'a' && c <= 'f') return c - 'a' + 10;
                if (c >= 'A' && c <= 'F') return c - 'A' + 10;
                return -1;
            };
            if (hex.size() >= 32) {
                uint64_t a = 0, b = 0;
                bool ok = true;
                for (int i = 0; i < 16 && ok; i++) {
                    const int v = hv(hex[i]);
                    if (v < 0) ok = false;
                    else a = (a << 4) | uint64_t(v);
                }
                for (int i = 16; i < 32 && ok; i++) {
                    const int v = hv(hex[i]);
                    if (v < 0) ok = false;
                    else b = (b << 4) | uint64_t(v);
                }
                if (ok) return a ^ b;
            }
        }
        return uint64_t(std::time(nullptr)) ^
               reinterpret_cast<uintptr_t>(&pool); // NOLINT(performance-no-int-to-ptr)
    }();

    std::string password;
    password.reserve(size_t(length));
    for (int i = 0; i < length; i++)
        password.push_back(pool[splitmix64(&state) % pool.size()]);

    // 熵估算：每位 log2(字符集大小)
    double entropy_bits = 0.0;
    {
        double e = 0.0;
        double sz = double(pool.size());
        while (sz >= 2.0) {
            sz /= 2.0;
            e += 1.0;
        }
        entropy_bits = e * length;
    }

    Value resp = Value::object();
    resp.set("ok", true);
    resp.set("password", password);
    resp.set("text", password);
    resp.set("length", length);
    resp.set("charset_size", int64_t(pool.size()));
    resp.set("entropy_bits", entropy_bits);
    *out_response_json = box::dup_cstr(resp.dump());
    return *out_response_json ? BOX_OK : BOX_ERR_INTERNAL;
}

static const box::Module box_module_passgen = {
    "text.passgen",
    "text",
    "密码生成器",
    R"([{"name":"length","type":"int","min":4,"max":64,"default":16},
        {"name":"upper","type":"bool","default":true},
        {"name":"lower","type":"bool","default":true},
        {"name":"digits","type":"bool","default":true},
        {"name":"symbols","type":"bool","default":true},
        {"name":"exclude_ambiguous","type":"bool","default":false}])",
    R"({"type":"string","copyable":true})",
    &invoke,
};

BOX_REGISTER_MODULE(box_module_passgen)

} // namespace

// devtools.lorem —— mock 数据生成：按 JSON 示例推断结构，键名启发式 + LCG 种子可复现
// 值生成：string/number 按键名启发式（name/email/phone/city/date/age/price…），默认按类型随机
#include "abi/registry.hpp"
#include "box/box.h"
#include "support/json.hpp"

#include <cctype>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <string>
#include <vector>

namespace {

using box::json::Value;

/* ---- 可复现伪随机（LCG，Numerical Recipes 参数） ---- */
uint64_t g_state = 0;
uint32_t rnd() {
    g_state = g_state * 6364136223846793005ULL + 1442695040888963407ULL;
    return uint32_t(g_state >> 33);
}
/* [0, n) */
uint32_t rnd_below(uint32_t n) { return n ? rnd() % n : 0; }
double rnd_frac() { return double(rnd()) / 4294967296.0; }

/* ---- 词表 ---- */
const char* kWords[] = {"lorem", "ipsum", "dolor", "sit", "amet", "consectetur", "adipiscing",
                        "elit", "sed", "do", "eiusmod", "tempor", "incididunt", "ut", "labore",
                        "et", "dolore", "magna", "aliqua", "enim", "minim", "veniam", "quis",
                        "nostrud", "exercitation", "ullamco", "laboris", "nisi", "aliquip",
                        "commodo", "consequat", "duis", "aute", "irure", "in", "reprehenderit",
                        "voluptate", "velit", "esse", "cillum", "fugiat", "nulla", "pariatur"};

const char* kFamily[] = {"王", "李", "张", "刘", "陈", "杨", "赵", "周", "吴", "徐"};
const char* kGiven[] = {"伟", "芳", "娜", "敏", "静", "磊", "军", "洋", "勇", "艳", "杰", "涛"};
const char* kCity[] = {"北京", "上海", "广州", "深圳", "杭州", "成都", "武汉", "西安", "南京", "重庆"};
const char* kStreet[] = {"人民路", "中山路", "解放大道", "和平街", "建设路", "文化路"};

std::string pick(const char** arr, size_t n) { return arr[rnd_below(uint32_t(n))]; }

std::string fmt_year(int y) {
    char buf[16];
    std::snprintf(buf, sizeof(buf), "%04d", y);
    return buf;
}

/* 键名启发式生成字符串值 */
std::string gen_string_for_key(const std::string& key_lower) {
    auto has = [&](const char* kw) { return key_lower.find(kw) != std::string::npos; };
    if (has("email") || has("mail")) {
        const std::string u = pick(kWords, sizeof(kWords) / sizeof(kWords[0]));
        const char* domains[] = {"example.com", "test.org", "demo.net"};
        return u + std::to_string(rnd_below(99) + 1) + "@" + domains[rnd_below(3)];
    }
    if (has("phone") || has("tel") || has("mobile")) {
        std::string s = "13";
        for (int i = 0; i < 9; i++) s += char('0' + rnd_below(10));
        return s;
    }
    if (has("name") && (has("user") || key_lower == "name" || has("author") || has("customer"))) {
        return pick(kFamily, 10) + pick(kGiven, 12);
    }
    if (has("city") || has("province")) return pick(kCity, 10);
    if (has("address") || has("addr")) {
        return pick(kCity, 10) + pick(kStreet, 6) + std::to_string(rnd_below(200) + 1) + "号";
    }
    if (has("company") || has("org")) {
        return pick(kCity, 10) + pick(kWords, sizeof(kWords) / sizeof(kWords[0])) + "科技有限公司";
    }
    if (has("url") || has("website") || has("link") || has("href")) {
        return "https://" + pick(kWords, sizeof(kWords) / sizeof(kWords[0])) + ".example.com/" +
               pick(kWords, sizeof(kWords) / sizeof(kWords[0]));
    }
    if (has("date") || has("day")) {
        return fmt_year(2020 + int(rnd_below(7))) + "-" +
               (rnd_below(12) + 1 < 10 ? "0" : "") + std::to_string(rnd_below(12) + 1) + "-" +
               (rnd_below(28) + 1 < 10 ? "0" : "") + std::to_string(rnd_below(28) + 1);
    }
    if (has("time") || has("created") || has("updated") || has("timestamp")) {
        return fmt_year(2024 + int(rnd_below(3))) + "-0" + std::to_string(rnd_below(9) + 1) + "-1" +
               std::to_string(rnd_below(9)) + "T" + (rnd_below(24) < 10 ? "0" : "") +
               std::to_string(rnd_below(24)) + ":00:00Z";
    }
    if (has("id") || has("no") || has("code") || has("sn")) {
        return "ID" + std::to_string(100000 + rnd_below(900000));
    }
    if (has("title") || has("subject") || has("label")) {
        return pick(kWords, sizeof(kWords) / sizeof(kWords[0])) + " " +
               pick(kWords, sizeof(kWords) / sizeof(kWords[0])) + " 标题";
    }
    if (has("desc") || has("comment") || has("remark") || has("content") || has("text") || has("message")) {
        std::string s;
        const int n = 5 + int(rnd_below(6));
        for (int i = 0; i < n; i++) {
            if (i) s += " ";
            s += pick(kWords, sizeof(kWords) / sizeof(kWords[0]));
        }
        return s;
    }
    if (has("path") || has("file") || has("dir")) {
        return "/data/" + pick(kWords, sizeof(kWords) / sizeof(kWords[0])) + "/" +
               std::to_string(rnd_below(99)) + ".dat";
    }
    // 默认：2-5 个 lorem 词
    std::string s;
    const int n = 2 + int(rnd_below(4));
    for (int i = 0; i < n; i++) {
        if (i) s += " ";
        s += pick(kWords, sizeof(kWords) / sizeof(kWords[0]));
    }
    return s;
}

/* 键名启发式生成数值 */
double gen_number_for_key(const std::string& key_lower) {
    auto has = [&](const char* kw) { return key_lower.find(kw) != std::string::npos; };
    if (has("age")) return double(18 + rnd_below(48));
    if (has("year")) return double(1990 + rnd_below(37));
    if (has("price") || has("amount") || has("cost") || has("salary") || has("fee")) {
        return std::round((10.0 + rnd_frac() * 9890.0) * 100.0) / 100.0;
    }
    if (has("count") || has("qty") || has("quantity") || has("stock")) return double(1 + rnd_below(50));
    if (has("port")) return double(1024 + rnd_below(64512));
    if (has("score") || has("rating") || has("rate")) return std::round(rnd_frac() * 100.0 * 10.0) / 10.0;
    if (has("percent")) return std::round(rnd_frac() * 10000.0) / 100.0;
    return double(1 + rnd_below(100));
}

std::string key_lower_of(const std::string& k) {
    std::string r = k;
    for (char& c : r) c = char(std::tolower(static_cast<unsigned char>(c)));
    return r;
}

/* 递归生成：template 是示例值，key 是其键名（顶层为空） */
Value generate_for(const Value& tpl, const std::string& key) {
    const std::string kl = key_lower_of(key);
    switch (tpl.type()) {
        case Value::Type::Object: {
            Value out = Value::object();
            for (const auto& [k, v] : tpl.members()) {
                out.set(k, generate_for(v, k));
            }
            return out;
        }
        case Value::Type::Array: {
            Value out = Value::array();
            // 以首个元素为模板生成 2-3 个元素；空数组生成空数组
            const Value::Array& arr = tpl.items();
            if (!arr.empty()) {
                const uint32_t n = 2 + rnd_below(2);
                for (uint32_t i = 0; i < n; i++) out.push(generate_for(arr.front(), key));
            }
            return out;
        }
        case Value::Type::String:
            return Value(gen_string_for_key(kl));
        case Value::Type::Number:
            return Value(gen_number_for_key(kl));
        case Value::Type::Bool:
            return Value(rnd_below(2) == 1);
        default:
            return Value(); // null
    }
}

int invoke(const char* request_json, char** out_response_json) {
    if (!request_json || !out_response_json) {
        box::set_error("devtools.lorem: null argument");
        return BOX_ERR_ARGS;
    }
    std::string err;
    Value req = Value::parse(request_json, &err);
    if (!err.empty()) {
        box::set_error("devtools.lorem: 请求不是合法 JSON: " + err);
        return BOX_ERR_ARGS;
    }
    const Value* sample = req.find("sample");
    if (!sample || !sample->is_string()) {
        box::set_error("devtools.lorem: 缺少字符串参数 sample");
        return BOX_ERR_ARGS;
    }
    int64_t count = 3;
    if (const Value* v = req.find("count"); v && v->is_number()) count = int64_t(v->as_number());
    if (count < 1 || count > 100) {
        Value r = Value::object();
        r.set("ok", false);
        r.set("error", "count 应在 1-100");
        *out_response_json = box::dup_cstr(r.dump());
        return *out_response_json ? BOX_OK : BOX_ERR_INTERNAL;
    }
    int64_t seed = 42;
    if (const Value* v = req.find("seed"); v && v->is_number()) seed = int64_t(v->as_number());
    g_state = uint64_t(seed) * 2654435761ULL + 12345ULL;

    Value tpl_root = Value::parse(sample->as_string(), &err);
    if (!err.empty()) {
        Value r = Value::object();
        r.set("ok", false);
        r.set("error", "sample 不是合法 JSON：" + err);
        *out_response_json = box::dup_cstr(r.dump());
        return *out_response_json ? BOX_OK : BOX_ERR_INTERNAL;
    }
    if (!tpl_root.is_object() && !tpl_root.is_array()) {
        Value r = Value::object();
        r.set("ok", false);
        r.set("error", "sample 顶层应为对象或数组（数组以首个元素为元素模板）");
        *out_response_json = box::dup_cstr(r.dump());
        return *out_response_json ? BOX_OK : BOX_ERR_INTERNAL;
    }
    if (tpl_root.is_array() && tpl_root.items().empty()) {
        Value r = Value::object();
        r.set("ok", false);
        r.set("error", "sample 数组为空，请提供至少一个元素作为模板");
        *out_response_json = box::dup_cstr(r.dump());
        return *out_response_json ? BOX_OK : BOX_ERR_INTERNAL;
    }

    Value items = Value::array();
    for (int64_t i = 0; i < count; i++) {
        if (tpl_root.is_array()) {
            items.push(generate_for(tpl_root.items().front(), ""));
        } else {
            items.push(generate_for(tpl_root, ""));
        }
    }

    Value resp = Value::object();
    resp.set("ok", true);
    resp.set("count", count);
    resp.set("seed", seed);
    resp.set("items", std::move(items));
    *out_response_json = box::dup_cstr(resp.dump());
    return *out_response_json ? BOX_OK : BOX_ERR_INTERNAL;
}

static const box::Module box_module_lorem = {
    "devtools.lorem",
    "devtools",
    "Mock 数据生成",
    R"([{"name":"sample","type":"string","multiline":true,"language":"json","required":true,"placeholder":"JSON 示例：对象或含模板元素的数组"},
        {"name":"count","type":"int","min":1,"max":100,"default":3},
        {"name":"seed","type":"int","required":false,"placeholder":"随机种子（同种子同结果，留空默认 42）"}])",
    R"({"type":"json-tree"})",
    &invoke,
};

BOX_REGISTER_MODULE(box_module_lorem)

} // namespace

// devtools.uuid —— UUID 生成器：v4（随机）/ v7（时间有序）
// 随机源来自请求里的 _box_entropy（桥接注入的 32 字节十六进制熵，见 box-bridge）
#include "abi/registry.hpp"
#include "box/box.h"
#include "support/hash.hpp"
#include "support/json.hpp"

#include <chrono>
#include <ctime>
#include <string>

namespace {

using box::json::Value;

/* splitmix64：与 text.passgen 同款的确定性随机源（熵缺失时的兜底） */
uint64_t splitmix64(uint64_t* state) {
    uint64_t z = (*state += 0x9E3779B97F4A7C15ULL);
    z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ULL;
    z = (z ^ (z >> 27)) * 0x94D049BB133111EBULL;
    return z ^ (z >> 31);
}

/* 取 16 字节随机：优先 _box_entropy（十六进制），缺失或非法时用时间×地址兜底 */
std::string take_random16(const Value& req, uint64_t* cursor) {
    std::string bytes;
    if (const Value* e = req.find("_box_entropy"); e && e->is_string()) {
        const std::string& hex = e->as_string();
        const auto hv = [](char c) {
            if (c >= '0' && c <= '9') return c - '0';
            if (c >= 'a' && c <= 'f') return c - 'a' + 10;
            if (c >= 'A' && c <= 'F') return c - 'A' + 10;
            return -1;
        };
        // 从 cursor 字节偏移起取 16 字节（同一次调用只需一段）
        const size_t off = size_t(*cursor) * 2;
        if (hex.size() >= off + 32) {
            for (size_t i = 0; i < 32; i += 2) {
                const int hi = hv(hex[off + i]), lo = hv(hex[off + i + 1]);
                if (hi < 0 || lo < 0) return bytes; // 非法字符按兜底处理
                bytes.push_back(char(hi * 16 + lo));
            }
            (*cursor)++;
            return bytes;
        }
    }
    uint64_t state = uint64_t(std::time(nullptr)) ^ reinterpret_cast<uintptr_t>(&bytes);
    for (int i = 0; i < 2; i++) {
        const uint64_t r = splitmix64(&state);
        for (int b = 0; b < 8; b++) bytes.push_back(char(r >> (8 * b)));
    }
    return bytes;
}

void format_uuid(const uint8_t b[16], std::string* out) {
    static const char* k_hex = "0123456789abcdef";
    for (int i = 0; i < 16; i++) {
        if (i == 4 || i == 6 || i == 8 || i == 10) out->push_back('-');
        out->push_back(k_hex[b[i] >> 4]);
        out->push_back(k_hex[b[i] & 0xF]);
    }
}

int invoke(const char* request_json, char** out_response_json) {
    if (!request_json || !out_response_json) {
        box::set_error("devtools.uuid: null argument");
        return BOX_ERR_ARGS;
    }
    std::string err;
    Value req = Value::parse(request_json, &err);
    if (!err.empty()) {
        box::set_error("devtools.uuid: 请求不是合法 JSON: " + err);
        return BOX_ERR_ARGS;
    }
    std::string version = "v4";
    if (const Value* v = req.find("version")) version = v->as_string();
    if (version != "v4" && version != "v7") {
        Value resp = Value::object();
        resp.set("ok", false);
        resp.set("error", "不支持的版本 '" + version + "'（可选：v4 / v7）");
        *out_response_json = box::dup_cstr(resp.dump());
        return *out_response_json ? BOX_OK : BOX_ERR_INTERNAL;
    }
    int count = 1;
    if (const Value* v = req.find("count")) {
        count = int(v->as_number(1));
        if (count < 1) count = 1;
        if (count > 32) count = 32;
    }

    uint64_t cursor = 0;
    Value list = Value::array();
    for (int n = 0; n < count; n++) {
        uint8_t b[16];
        if (version == "v4") {
            const std::string r = take_random16(req, &cursor);
            for (int i = 0; i < 16; i++) b[i] = uint8_t(r[i]);
            b[6] = uint8_t((b[6] & 0x0F) | 0x40); // version 4
            b[8] = uint8_t((b[8] & 0x3F) | 0x80); // variant RFC 4122
        } else {
            // v7：48 位毫秒时间戳 + 74 位随机（RFC 9562）
            const std::string r = take_random16(req, &cursor);
            const int64_t ms = int64_t(
                std::chrono::duration_cast<std::chrono::milliseconds>(
                    std::chrono::system_clock::now().time_since_epoch())
                    .count());
            for (int i = 0; i < 16; i++) b[i] = uint8_t(r[i]);
            b[0] = uint8_t(ms >> 40);
            b[1] = uint8_t(ms >> 32);
            b[2] = uint8_t(ms >> 24);
            b[3] = uint8_t(ms >> 16);
            b[4] = uint8_t(ms >> 8);
            b[5] = uint8_t(ms);
            b[6] = uint8_t((b[6] & 0x0F) | 0x70); // version 7
            b[8] = uint8_t((b[8] & 0x3F) | 0x80);
        }
        std::string uuid;
        uuid.reserve(36);
        format_uuid(b, &uuid);
        list.push(Value(uuid));
    }

    const std::string first = list.items().front().as_string();
    Value resp = Value::object();
    resp.set("ok", true);
    resp.set("version", version);
    resp.set("uuid", first);
    resp.set("text", first);
    resp.set("list", std::move(list));
    resp.set("count", count);
    *out_response_json = box::dup_cstr(resp.dump());
    return *out_response_json ? BOX_OK : BOX_ERR_INTERNAL;
}

static const box::Module box_module_uuid = {
    "devtools.uuid",
    "devtools",
    "UUID 生成器",
    R"([{"name":"version","type":"string","options":["v4","v7"],"default":"v4"},
        {"name":"count","type":"int","min":1,"max":32,"default":1}])",
    R"({"type":"string","copyable":true})",
    &invoke,
};

BOX_REGISTER_MODULE(box_module_uuid)

} // namespace

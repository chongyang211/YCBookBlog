// devtools.hash —— 文本哈希：MD5 / SHA-1 / SHA-256（小写十六进制输出）
#include "abi/registry.hpp"
#include "box/box.h"
#include "support/hash.hpp"
#include "support/json.hpp"

namespace {

using box::json::Value;

int invoke(const char* request_json, char** out_response_json) {
    if (!request_json || !out_response_json) {
        box::set_error("devtools.hash: null argument");
        return BOX_ERR_ARGS;
    }
    std::string err;
    Value req = Value::parse(request_json, &err);
    if (!err.empty()) {
        box::set_error("devtools.hash: 请求不是合法 JSON: " + err);
        return BOX_ERR_ARGS;
    }

    const Value* text = req.find("text");
    if (!text || !text->is_string()) {
        box::set_error("devtools.hash: 缺少字符串参数 text");
        return BOX_ERR_ARGS;
    }
    std::string algo = "sha256";
    if (const Value* a = req.find("algo")) {
        if (!a->is_string()) {
            box::set_error("devtools.hash: 参数 algo 必须是字符串");
            return BOX_ERR_ARGS;
        }
        algo = a->as_string();
    }

    std::string hex;
    if (algo == "md5") {
        hex = box::hash::md5_hex(text->as_string());
    } else if (algo == "sha1") {
        hex = box::hash::sha1_hex(text->as_string());
    } else if (algo == "sha256") {
        hex = box::hash::sha256_hex(text->as_string());
    } else if (algo == "sha512") {
        hex = box::hash::sha512_hex(text->as_string());
    } else {
        // 业务级失败：作为可展示结果返回，而不是只报错
        Value resp = Value::object();
        resp.set("ok", false);
        resp.set("error",
                 "不支持的哈希算法 '" + algo + "'（可选：md5 / sha1 / sha256 / sha512）");
        *out_response_json = box::dup_cstr(resp.dump());
        return *out_response_json ? BOX_OK : BOX_ERR_INTERNAL;
    }

    Value resp = Value::object();
    resp.set("ok", true);
    resp.set("algo", algo);
    resp.set("text", hex); // ToolView 通用结果渲染优先展示 text（可复制）
    resp.set("hex", hex);
    *out_response_json = box::dup_cstr(resp.dump());
    return *out_response_json ? BOX_OK : BOX_ERR_INTERNAL;
}

static const box::Module box_module_hash = {
    "devtools.hash",
    "devtools",
    "文本哈希",
    R"([{"name":"text","type":"string","multiline":true,"required":true},
        {"name":"algo","type":"string","options":["md5","sha1","sha256","sha512"],"default":"sha256"}])",
    R"({"type":"string","copyable":true})",
    &invoke,
};

BOX_REGISTER_MODULE(box_module_hash)

} // namespace

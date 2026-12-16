// devtools.json.pretty —— M1 首个垂直切片：JSON 美化/压缩/校验
#include "abi/registry.hpp"
#include "box/box.h"
#include "support/json.hpp"

namespace {

using box::json::Value;

int clamp_int(double v, int lo, int hi) {
    int i = int(v);
    return i < lo ? lo : (i > hi ? hi : i);
}

int invoke(const char* request_json, char** out_response_json) {
    if (!request_json || !out_response_json) {
        box::set_error("devtools.json.pretty: null argument");
        return BOX_ERR_ARGS;
    }
    std::string err;
    Value req = Value::parse(request_json, &err);
    if (!err.empty()) {
        box::set_error("devtools.json.pretty: 请求不是合法 JSON: " + err);
        return BOX_ERR_ARGS;
    }

    const Value* text = req.find("text");
    if (!text || !text->is_string()) {
        box::set_error("devtools.json.pretty: 缺少字符串参数 text");
        return BOX_ERR_ARGS;
    }
    int indent = 2;
    if (const Value* v = req.find("indent")) {
        if (!v->is_number()) {
            box::set_error("devtools.json.pretty: 参数 indent 必须是数字");
            return BOX_ERR_ARGS;
        }
        indent = clamp_int(v->as_number(), 0, 8);
    }
    bool verbose = false;
    if (const Value* v = req.find("verbose")) verbose = v->as_bool();

    // 解析用户文本：语法错误要作为"可展示的结果"返回，而不是只报错
    std::string doc_err;
    Value doc = Value::parse(text->as_string(), &doc_err);
    Value resp = Value::object();
    if (!doc_err.empty()) {
        resp.set("ok", false);
        resp.set("valid", false);
        resp.set("error", doc_err);
        if (verbose) resp.set("input", text->as_string());
    } else {
        resp.set("ok", true);
        resp.set("valid", true);
        resp.set("text", doc.dump(indent));
    }
    *out_response_json = box::dup_cstr(resp.dump());
    return *out_response_json ? BOX_OK : BOX_ERR_INTERNAL;
}

static const box::Module box_module_json_pretty = {
    "devtools.json.pretty",
    "devtools",
    "JSON 格式化",
    R"([{"name":"text","type":"string","multiline":true,"required":true},
        {"name":"indent","type":"int","min":0,"max":8,"default":2},
        {"name":"verbose","type":"bool","default":false}])",
    R"({"type":"string","copyable":true})",
    &invoke,
};

BOX_REGISTER_MODULE(box_module_json_pretty)

} // namespace

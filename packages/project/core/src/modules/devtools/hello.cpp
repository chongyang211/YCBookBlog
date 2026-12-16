// devtools.hello —— M0 冒烟模块：验证 注册表 → manifest → invoke 全链路
#include "abi/registry.hpp"
#include "box/box.h"
#include "support/json.hpp"

namespace {

using box::json::Value;

int invoke(const char* request_json, char** out_response_json) {
    if (!request_json || !out_response_json) {
        box::set_error("devtools.hello: null argument");
        return BOX_ERR_ARGS;
    }
    std::string err;
    Value req = Value::parse(request_json, &err);
    if (!err.empty()) {
        box::set_error("devtools.hello: 请求不是合法 JSON: " + err);
        return BOX_ERR_ARGS;
    }
    std::string name = "world";
    if (const Value* n = req.find("name")) {
        if (!n->is_string()) {
            box::set_error("devtools.hello: 参数 name 必须是字符串");
            return BOX_ERR_ARGS;
        }
        name = n->as_string();
    }
    Value resp = Value::object();
    resp.set("message", "Hello, " + name + "!");
    resp.set("abi", int(BOX_ABI_VERSION));
    *out_response_json = box::dup_cstr(resp.dump());
    return *out_response_json ? BOX_OK : BOX_ERR_INTERNAL;
}

static const box::Module box_module_hello = {
    "devtools.hello",
    "devtools",
    "Hello 冒烟",
    R"([{"name":"name","type":"string","default":"world"}])",
    R"({"type":"string"})",
    &invoke,
};

BOX_REGISTER_MODULE(box_module_hello)

} // namespace

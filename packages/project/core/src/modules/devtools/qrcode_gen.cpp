// devtools.qrcode —— 二维码生成（Nayuki QR-Code-generator，自动选版本与掩码）
#include "abi/registry.hpp"
#include "box/box.h"
#include "support/json.hpp"
#include "third_party/qrcodegen/qrcodegen.hpp"

#include <string>

namespace {

using box::json::Value;
using qrcodegen::QrCode;

int invoke(const char* request_json, char** out_response_json) {
    if (!request_json || !out_response_json) {
        box::set_error("devtools.qrcode: null argument");
        return BOX_ERR_ARGS;
    }
    std::string err;
    Value req = Value::parse(request_json, &err);
    if (!err.empty()) {
        box::set_error("devtools.qrcode: 请求不是合法 JSON: " + err);
        return BOX_ERR_ARGS;
    }
    const Value* text = req.find("text");
    if (!text || !text->is_string() || text->as_string().empty()) {
        box::set_error("devtools.qrcode: 缺少非空字符串参数 text");
        return BOX_ERR_ARGS;
    }
    std::string ecc = "M";
    if (const Value* v = req.find("ecc")) ecc = v->as_string();
    QrCode::Ecc level = QrCode::Ecc::MEDIUM;
    if (ecc == "L") level = QrCode::Ecc::LOW;
    else if (ecc == "M") level = QrCode::Ecc::MEDIUM;
    else if (ecc == "Q") level = QrCode::Ecc::QUARTILE;
    else if (ecc == "H") level = QrCode::Ecc::HIGH;
    else {
        Value resp = Value::object();
        resp.set("ok", false);
        resp.set("error", "不支持的纠错级别 '" + ecc + "'（可选：L / M / Q / H）");
        *out_response_json = box::dup_cstr(resp.dump());
        return *out_response_json ? BOX_OK : BOX_ERR_INTERNAL;
    }

    // 文本过长（超出 v40 容量）时 encodeText 抛异常，转为业务级错误
    if (text->as_string().size() > 2953) {
        Value resp = Value::object();
        resp.set("ok", false);
        resp.set("error", "文本过长（v40 版本最大容量 2953 字节）");
        *out_response_json = box::dup_cstr(resp.dump());
        return *out_response_json ? BOX_OK : BOX_ERR_INTERNAL;
    }

    int size = 0, version = 0;
    std::string modules;
    bool ok = true;
    try {
        const QrCode qr = QrCode::encodeText(text->as_string().c_str(), level);
        size = qr.getSize();
        version = qr.getVersion();
        modules.reserve(size_t(size) * size);
        for (int y = 0; y < size; y++)
            for (int x = 0; x < size; x++) modules.push_back(qr.getModule(x, y) ? '1' : '0');
    } catch (const std::exception&) {
        ok = false;
    }
    if (!ok) {
        Value resp = Value::object();
        resp.set("ok", false);
        resp.set("error", "文本在当前纠错级别下放不进任何二维码版本，请缩短或降低纠错级别");
        *out_response_json = box::dup_cstr(resp.dump());
        return *out_response_json ? BOX_OK : BOX_ERR_INTERNAL;
    }

    Value resp = Value::object();
    resp.set("ok", true);
    resp.set("size", size);
    resp.set("version", version);
    resp.set("ecc", ecc);
    resp.set("modules", modules);
    *out_response_json = box::dup_cstr(resp.dump());
    return *out_response_json ? BOX_OK : BOX_ERR_INTERNAL;
}

static const box::Module box_module_qrcode = {
    "devtools.qrcode",
    "devtools",
    "二维码生成",
    R"([{"name":"text","type":"string","required":true},
        {"name":"ecc","type":"string","options":["L","M","Q","H"],"default":"M"}])",
    R"({"type":"qrcode"})",
    &invoke,
};

BOX_REGISTER_MODULE(box_module_qrcode)

} // namespace

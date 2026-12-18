// network.status —— HTTP 状态码速查：静态表 + 单码查询 + 关键词搜索 + 类别过滤
// 数据口径：RFC 9110/9111 标准码 + 常见扩展；description 为中文速览（非规范译文）
#include "abi/registry.hpp"
#include "box/box.h"
#include "support/json.hpp"

#include <cctype>
#include <string>
#include <vector>

namespace {

using box::json::Value;

struct StatusRow {
    int code;
    const char* phrase;
    const char* category; // informational / success / redirection / client_error / server_error
    const char* desc;
};

const StatusRow kRows[] = {
    {100, "Continue", "informational", "继续：客户端应继续发送请求体"},
    {101, "Switching Protocols", "informational", "切换协议：如升级为 WebSocket"},
    {102, "Processing", "informational", "处理中（WebDAV）：服务器已收到请求仍在处理"},
    {103, "Early Hints", "informational", "早期提示：允许在最终响应前预加载资源"},
    {200, "OK", "success", "成功：请求已处理，正文即结果"},
    {201, "Created", "success", "已创建：新资源建立成功（常配 Location 头）"},
    {202, "Accepted", "success", "已接受：请求已受理但尚未完成（异步任务）"},
    {203, "Non-Authoritative Information", "success", "非权威信息：正文来自本地或第三方副本"},
    {204, "No Content", "success", "无内容：成功但无返回正文（如删除成功）"},
    {205, "Reset Content", "success", "重置内容：让客户端重置表单"},
    {206, "Partial Content", "success", "部分内容：Range 断点续传成功"},
    {207, "Multi-Status", "success", "多状态（WebDAV）：多个子响应"},
    {300, "Multiple Choices", "redirection", "多选：资源有多个表示，由客户端选择"},
    {301, "Moved Permanently", "redirection", "永久重定向：更新书签与搜索引擎记录"},
    {302, "Found", "redirection", "临时重定向：浏览器会改用 GET 访问新地址"},
    {303, "See Other", "redirection", "查看其他：POST 后重定向，改用 GET 取结果"},
    {304, "Not Modified", "redirection", "未修改：缓存命中，正文用本地缓存（省流量）"},
    {307, "Temporary Redirect", "redirection", "临时重定向：保持原方法重试新地址"},
    {308, "Permanent Redirect", "redirection", "永久重定向：保持原方法且永久生效"},
    {400, "Bad Request", "client_error", "请求格式错误：参数缺失或语法不合法"},
    {401, "Unauthorized", "client_error", "未认证：缺凭证或凭证无效（常配 WWW-Authenticate）"},
    {402, "Payment Required", "client_error", "需要付费：保留码，个别平台用于计费提示"},
    {403, "Forbidden", "client_error", "禁止：已认证但无权限访问该资源"},
    {404, "Not Found", "client_error", "未找到：资源不存在或 URL 拼写错误"},
    {405, "Method Not Allowed", "client_error", "方法不允许：如对只读接口发 POST（配 Allow 头）"},
    {406, "Not Acceptable", "client_error", "不可接受：无可满足 Accept 头的内容"},
    {407, "Proxy Authentication Required", "client_error", "需代理认证：先向代理提供凭证"},
    {408, "Request Timeout", "client_error", "请求超时：客户端发送太慢，服务器放弃等待"},
    {409, "Conflict", "client_error", "冲突：与资源当前状态矛盾（如版本冲突）"},
    {410, "Gone", "client_error", "已消失：资源永久移除且无转发地址"},
    {411, "Length Required", "client_error", "需要 Content-Length：拒绝无长度的请求体"},
    {412, "Precondition Failed", "client_error", "前置条件失败：If-Match 等条件头不满足"},
    {413, "Content Too Large", "client_error", "请求体过大：超过服务器上限（曾名 Payload Too Large）"},
    {414, "URI Too Long", "client_error", "URI 过长：常见于 GET 参数堆砌"},
    {415, "Unsupported Media Type", "client_error", "不支持的媒体类型：Content-Type 不被接受"},
    {416, "Range Not Satisfiable", "client_error", "范围不可满足：请求区间超出资源大小"},
    {417, "Expectation Failed", "client_error", "期望失败：Expect 头要求无法满足"},
    {418, "I'm a teapot", "client_error", "我是一个茶壶（彩蛋 RFC 2324）：非正式状态码"},
    {422, "Unprocessable Content", "client_error", "无法处理的内容：语法正确但语义错误（如表单校验失败）"},
    {423, "Locked", "client_error", "已锁定（WebDAV）：资源被锁"},
    {425, "Too Early", "client_error", "过早：服务器拒绝处理可能重放的请求"},
    {426, "Upgrade Required", "client_error", "需升级：要求切换协议（如 TLS）"},
    {428, "Precondition Required", "client_error", "要求前置条件：防止丢失更新，需带条件头"},
    {429, "Too Many Requests", "client_error", "请求过多：触发限流（常配 Retry-After）"},
    {431, "Request Header Fields Too Large", "client_error", "请求头过大：Cookie 累积过多常见"},
    {451, "Unavailable For Legal Reasons", "client_error", "因法律原因不可用：合规屏蔽"},
    {500, "Internal Server Error", "server_error", "服务器内部错误：未捕获异常或代码缺陷"},
    {501, "Not Implemented", "server_error", "未实现：服务器不支持该请求方法"},
    {502, "Bad Gateway", "server_error", "网关错误：上游服务返回无效响应"},
    {503, "Service Unavailable", "server_error", "服务不可用：过载或维护（常配 Retry-After）"},
    {504, "Gateway Timeout", "server_error", "网关超时：上游服务响应超时"},
    {505, "HTTP Version Not Supported", "server_error", "HTTP 版本不支持"},
    {507, "Insufficient Storage", "server_error", "存储不足（WebDAV）"},
    {508, "Loop Detected", "server_error", "检测到循环（WebDAV）：无限递归引用"},
    {511, "Network Authentication Required", "server_error", "需网络认证：如公共场所 Wi-Fi 登录页"},
};

const char* category_of(int code) {
    if (code >= 100 && code < 200) return "informational";
    if (code >= 200 && code < 300) return "success";
    if (code >= 300 && code < 400) return "redirection";
    if (code >= 400 && code < 500) return "client_error";
    if (code >= 500 && code < 600) return "server_error";
    return "";
}

bool valid_category(const std::string& s) {
    return s == "all" || s == "informational" || s == "success" || s == "redirection" ||
           s == "client_error" || s == "server_error";
}

std::string to_lower_copy(const std::string& s) {
    std::string r = s;
    for (char& c : r) c = char(std::tolower(static_cast<unsigned char>(c)));
    return r;
}

int invoke(const char* request_json, char** out_response_json) {
    if (!request_json || !out_response_json) {
        box::set_error("network.status: null argument");
        return BOX_ERR_ARGS;
    }
    std::string err;
    Value req = Value::parse(request_json, &err);
    if (!err.empty()) {
        box::set_error("network.status: 请求不是合法 JSON: " + err);
        return BOX_ERR_ARGS;
    }

    int64_t code = -1;
    if (const Value* v = req.find("code"); v && v->is_number()) {
        code = int64_t(v->as_number());
        if (code < 100 || code > 599) {
            Value r = Value::object();
            r.set("ok", false);
            r.set("error", "状态码应在 100–599");
            *out_response_json = box::dup_cstr(r.dump());
            return *out_response_json ? BOX_OK : BOX_ERR_INTERNAL;
        }
    }
    std::string query;
    if (const Value* v = req.find("query"); v && v->is_string()) query = to_lower_copy(v->as_string());
    std::string category = "all";
    if (const Value* v = req.find("category"); v && v->is_string()) category = v->as_string();
    if (!valid_category(category)) {
        Value r = Value::object();
        r.set("ok", false);
        r.set("error", "无效类别（可选 all/informational/success/redirection/client_error/server_error）");
        *out_response_json = box::dup_cstr(r.dump());
        return *out_response_json ? BOX_OK : BOX_ERR_INTERNAL;
    }

    const bool table_only = code >= 0 || !query.empty() || category != "all";
    Value items = Value::array();
    int64_t count = 0;
    for (const StatusRow& row : kRows) {
        if (code >= 0 && row.code != int(code)) continue;
        if (category != "all" && category != row.category) continue;
        if (!query.empty()) {
            const std::string phrase = to_lower_copy(row.phrase);
            const std::string desc = to_lower_copy(row.desc);
            const std::string code_str = std::to_string(row.code);
            if (code_str.find(query) == std::string::npos &&
                phrase.find(query) == std::string::npos &&
                desc.find(query) == std::string::npos)
                continue;
        }
        Value item = Value::object();
        item.set("code", int64_t(row.code));
        item.set("phrase", row.phrase);
        item.set("category", row.category);
        item.set("description", row.desc);
        items.push(std::move(item));
        count++;
    }

    // 精确单码查询但表中无该码（如自定义 599）：补一条原始分类说明
    if (code >= 0 && count == 0) {
        Value item = Value::object();
        item.set("code", code);
        item.set("phrase", "");
        item.set("category", category_of(int(code)));
        item.set("description", "非标准/自定义状态码，按类别区间归类");
        items.push(std::move(item));
        count++;
    }

    Value resp = Value::object();
    resp.set("ok", true);
    resp.set("count", count);
    // 未给任何条件时输出摘要计数（避免一次铺全表）
    if (!table_only) {
        Value summary = Value::object();
        summary.set("total", int64_t(sizeof(kRows) / sizeof(kRows[0])));
        resp.set("summary", std::move(summary));
        resp.set("hint", "提供 code（单码查询）、query（关键词搜索）或 category（类别过滤）以获取明细");
    }
    resp.set("items", std::move(items));
    *out_response_json = box::dup_cstr(resp.dump());
    return *out_response_json ? BOX_OK : BOX_ERR_INTERNAL;
}

static const box::Module box_module_status = {
    "network.status",
    "network",
    "HTTP 状态码速查",
    R"([{"name":"code","type":"int","required":false,"min":100,"max":599,"placeholder":"精确查询单个状态码"},
        {"name":"query","type":"string","required":false,"placeholder":"关键词搜索（编号/短语/描述）"},
        {"name":"category","type":"string","options":["all","informational","success","redirection","client_error","server_error"],"default":"all"}])",
    R"({"type":"json-tree"})",
    &invoke,
};

BOX_REGISTER_MODULE(box_module_status)

} // namespace

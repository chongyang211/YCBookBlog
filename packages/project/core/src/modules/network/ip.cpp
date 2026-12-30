// network.ip —— IP/CIDR 纯函数工具（离线）：info（类型判断）/ cidr（网段计算）/ convert（IP↔整数/hex）
#include "abi/registry.hpp"
#include "box/box.h"
#include "support/json.hpp"
#include "support/numparse.hpp"

#include <cstdint>
#include <cstring>
#include <string>

namespace {

using box::json::Value;

int fail(Value* resp, const std::string& msg, char** out_response_json) {
    resp->set("ok", false);
    resp->set("error", msg);
    *out_response_json = box::dup_cstr(resp->dump());
    return *out_response_json ? BOX_OK : BOX_ERR_INTERNAL;
}

/* ---- IPv4 解析：严格四段 0-255，拒绝前导零 ---- */

bool parse_ipv4(const std::string& s, uint32_t* out) {
    uint32_t parts[4];
    int idx = 0;
    std::string cur;
    for (size_t i = 0; i <= s.size(); i++) {
        if (i == s.size() || s[i] == '.') {
            if (cur.empty() || idx == 4) return false;
            if (cur.size() > 1 && cur[0] == '0') return false; // 前导零
            long v = 0;
            for (char c : cur) {
                if (c < '0' || c > '9') return false;
                v = v * 10 + (c - '0');
                if (v > 255) return false;
            }
            parts[idx++] = uint32_t(v);
            cur.clear();
            continue;
        }
        cur.push_back(s[i]);
    }
    if (idx != 4) return false;
    *out = (parts[0] << 24) | (parts[1] << 16) | (parts[2] << 8) | parts[3];
    return true;
}

std::string format_ipv4(uint32_t ip) {
    char buf[16];
    std::snprintf(buf, sizeof buf, "%u.%u.%u.%u", (ip >> 24) & 255, (ip >> 16) & 255,
                  (ip >> 8) & 255, ip & 255);
    return buf;
}

/* ---- IPv6 解析：:: 压缩至多一次；支持尾部嵌入 IPv4 ---- */

int hex_val(char c) {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return -1;
}

bool parse_ipv6(const std::string& s, uint8_t out[16]) {
    uint16_t groups[8] = {0};
    int ngroups = 0;              // 已填充组数（压缩前语义）
    int double_colon = -1;        // :: 出现位置（组下标），-1 = 未出现
    size_t i = 0;
    if (s.size() >= 2 && s[0] == ':' && s[1] == ':') {
        double_colon = 0;
        i = 2;
    } else if (!s.empty() && s[0] == ':') {
        return false; // 单个前导冒号非法
    }
    while (i < s.size()) {
        // 尾部嵌入 IPv4（x:x:...:a.b.c.d，必须出现在末尾；前方还有冒号时先继续读 hex 组）
        if (s.find('.', i) != std::string::npos && s.find(':', i) == std::string::npos) {
            uint32_t v4 = 0;
            if (!parse_ipv4(s.substr(i), &v4)) return false;
            if (ngroups > 6) return false;
            groups[ngroups++] = uint16_t((v4 >> 16) & 0xFFFF);
            groups[ngroups++] = uint16_t(v4 & 0xFFFF);
            i = s.size();
            break;
        }
        // 读一组 hex（1-4 位）
        int val = 0, digits = 0;
        while (i < s.size() && digits < 4) {
            int h = hex_val(s[i]);
            if (h < 0) break;
            val = val * 16 + h;
            digits++;
            i++;
        }
        if (digits == 0) return false;
        if (ngroups >= 8) return false;
        groups[ngroups++] = uint16_t(val);
        if (i == s.size()) break;
        if (s[i] != ':') return false;
        i++;
        if (i < s.size() && s[i] == ':') {
            if (double_colon >= 0) return false; // :: 至多一次
            double_colon = ngroups;
            i++;
            if (i == s.size()) break; // 以 :: 结尾
        } else if (i == s.size()) {
            return false; // 以单个冒号结尾
        }
    }
    if (ngroups > 8) return false;
    if (double_colon < 0) {
        if (ngroups != 8) return false;
    } else {
        if (ngroups >= 8) return false; // :: 存在时组数必 <8（否则歧义）
    }
    // 展开压缩
    uint16_t final8[8] = {0};
    const int total = 8;
    int head = double_colon >= 0 ? double_colon : ngroups;
    int tail = ngroups - head;
    for (int k = 0; k < head; k++) final8[k] = groups[k];
    for (int k = 0; k < tail; k++) final8[total - tail + k] = groups[head + k];
    for (int k = 0; k < 8; k++) {
        out[k * 2] = uint8_t(final8[k] >> 8);
        out[k * 2 + 1] = uint8_t(final8[k] & 0xFF);
    }
    return true;
}

std::string format_ipv6(const uint8_t b[16]) {
    uint16_t g[8];
    for (int k = 0; k < 8; k++) g[k] = uint16_t((b[k * 2] << 8) | b[k * 2 + 1]);
    // RFC 5952：找最长全零段（≥2 组）压缩为 ::
    int best_start = -1, best_len = 0, cur_start = -1, cur_len = 0;
    for (int k = 0; k < 8; k++) {
        if (g[k] == 0) {
            if (cur_start < 0) cur_start = k;
            cur_len++;
            if (cur_len > best_len) {
                best_len = cur_len;
                best_start = cur_start;
            }
        } else {
            cur_start = -1;
            cur_len = 0;
        }
    }
    char buf[64];
    int pos = 0;
    if (best_len >= 2) {
        for (int k = 0; k < best_start; k++) pos += std::snprintf(buf + pos, sizeof buf - pos, k ? ":%x" : "%x", g[k]);
        pos += std::snprintf(buf + pos, sizeof buf - pos, "::");
        const int end = best_start + best_len;
        bool first = true;
        for (int k = end; k < 8; k++) {
            pos += std::snprintf(buf + pos, sizeof buf - pos, first ? "%x" : ":%x", g[k]);
            first = false;
        }
        return buf;
    }
    for (int k = 0; k < 8; k++) pos += std::snprintf(buf + pos, sizeof buf - pos, k ? ":%x" : "%x", g[k]);
    return buf;
}

/* ---- 类型判断 ---- */

std::string classify_ipv4(uint32_t ip) {
    const uint32_t a = (ip >> 24) & 255, b2 = (ip >> 16) & 255;
    if (a == 0) return "reserved";
    if (a == 10) return "private";
    if (a == 127) return "loopback";
    if (a == 169 && b2 == 254) return "linklocal";
    if (a == 100 && b2 >= 64 && b2 <= 127) return "reserved"; // CGNAT
    if (a >= 224 && a <= 239) return "multicast";
    if (a == 192 && b2 == 168) return "private";
    if (a == 172 && b2 >= 16 && b2 <= 31) return "private";
    if ((a == 192 && b2 == 0 && ((ip >> 8) & 255) == 2) || (a == 198 && b2 == 51 && ((ip >> 8) & 255) == 100) ||
        (a == 203 && b2 == 0 && ((ip >> 8) & 255) == 113))
        return "reserved"; // 文档示例段
    if (a >= 240) return "reserved";
    return "public";
}

std::string classify_ipv6(const uint8_t b[16]) {
    auto zero16 = [&](int n) { // 前 n 字节全零
        for (int k = 0; k < n; k++)
            if (b[k] != 0) return false;
        return true;
    };
    if (zero16(15) && b[15] == 1) return "loopback";
    if (zero16(16)) return "unspecified";
    if (zero16(10) && b[10] == 0xff && b[11] == 0xff) return "v4mapped"; // ::ffff:0:0/96
    if (b[0] == 0x00) return "reserved"; // 0000::/8 保留段（除上述 ::1/::/v4mapped 特判）
    if (b[0] == 0xff) return "multicast";
    if (b[0] == 0xfe && (b[1] & 0xC0) == 0x80) return "linklocal";
    if ((b[0] & 0xFE) == 0xfc) return "private"; // fc00::/7 unique local
    if (b[0] == 0x20 && b[1] == 0x01 && b[2] == 0x0d && b[3] == 0xb8) return "reserved"; // 2001:db8::/32 文档段
    return "public";
}

/* ---- 模块 invoke ---- */

int invoke(const char* request_json, char** out_response_json) {
    if (!request_json || !out_response_json) {
        box::set_error("network.ip: null argument");
        return BOX_ERR_ARGS;
    }
    std::string err;
    Value req = Value::parse(request_json, &err);
    if (!err.empty()) {
        box::set_error("network.ip: 请求不是合法 JSON: " + err);
        return BOX_ERR_ARGS;
    }
    std::string op = "info";
    if (const Value* v = req.find("op"); v && v->is_string()) op = v->as_string();

    Value resp = Value::object();
    resp.set("ok", true);
    resp.set("op", op);

    if (op == "info") {
        const Value* ip = req.find("ip");
        if (!ip || !ip->is_string() || ip->as_string().empty())
            return fail(&resp, "需要非空字符串参数 ip", out_response_json);
        uint32_t v4 = 0;
        uint8_t v6[16];
        if (parse_ipv4(ip->as_string(), &v4)) {
            resp.set("version", 4);
            resp.set("canonical", format_ipv4(v4));
            resp.set("type", classify_ipv4(v4));
        } else if (parse_ipv6(ip->as_string(), v6)) {
            resp.set("version", 6);
            resp.set("canonical", format_ipv6(v6));
            resp.set("type", classify_ipv6(v6));
        } else {
            return fail(&resp, "不是合法的 IPv4/IPv6 地址：" + ip->as_string(), out_response_json);
        }
        *out_response_json = box::dup_cstr(resp.dump());
        return *out_response_json ? BOX_OK : BOX_ERR_INTERNAL;
    }

    if (op == "cidr") {
        const Value* cidr = req.find("cidr");
        if (!cidr || !cidr->is_string() || cidr->as_string().empty())
            return fail(&resp, "需要非空字符串参数 cidr（如 192.168.1.0/24）", out_response_json);
        const std::string s = cidr->as_string();
        const size_t slash = s.rfind('/');
        if (slash == std::string::npos)
            return fail(&resp, "缺少 /prefix（如 192.168.1.0/24）", out_response_json);
        const std::string ip_part = s.substr(0, slash);
        const std::string pfx_part = s.substr(slash + 1);
        long prefix = -1;
        if (!pfx_part.empty() && pfx_part.find_first_not_of("0123456789") == std::string::npos) {
            long long v = 0;
            // 超长前缀串（如 20 位数字）不能走 std::stol（out_of_range 穿出边界），解析失败按非法处理
            if (box::numparse::parse_int(pfx_part, &v) && v <= 128) prefix = long(v);
        }
        uint32_t v4 = 0;
        uint8_t v6[16];
        if (parse_ipv4(ip_part, &v4)) {
            if (prefix < 0 || prefix > 32)
                return fail(&resp, "IPv4 prefix 必须在 0-32", out_response_json);
            const uint32_t mask =
                prefix == 0 ? 0u : prefix == 32 ? 0xFFFFFFFFu : (0xFFFFFFFFu << (32 - prefix));
            const uint32_t network = v4 & mask;
            const uint32_t broadcast = network | (~mask);
            resp.set("version", 4);
            resp.set("network", format_ipv4(network));
            resp.set("broadcast", format_ipv4(broadcast));
            resp.set("mask", format_ipv4(mask));
            // /0 全空间、/31 /32 点对点口径：first/last 不扣网络与广播
            resp.set("first", format_ipv4(prefix == 0 || prefix >= 31 ? network : network + 1));
            resp.set("last", format_ipv4(prefix == 0 || prefix >= 31 ? broadcast : broadcast - 1));
            // 主机数：/0 → 2^32；/31 → 2；/32 → 1；其余 −2
            long long count;
            if (prefix == 0) count = 4294967296LL;
            else if (prefix == 31) count = 2;
            else if (prefix == 32) count = 1;
            else count = (1LL << (32 - prefix)) - 2;
            resp.set("count", double(count));
            *out_response_json = box::dup_cstr(resp.dump());
            return *out_response_json ? BOX_OK : BOX_ERR_INTERNAL;
        }
        if (parse_ipv6(ip_part, v6)) {
            if (prefix < 0 || prefix > 128)
                return fail(&resp, "IPv6 prefix 必须在 0-128", out_response_json);
            resp.set("version", 6);
            resp.set("network", format_ipv6(v6));
            resp.set("mask", "/" + std::to_string(prefix));
            if (prefix <= 64) {
                const long long count = 1LL << (128 - prefix > 62 ? 62 : 128 - prefix);
                resp.set("count_str", prefix == 0 ? "2^128" : prefix >= 64 ? "2^" + std::to_string(128 - prefix)
                                                                 : std::to_string(count) + "+");
            } else {
                resp.set("count_str", "2^" + std::to_string(128 - prefix));
            }
            *out_response_json = box::dup_cstr(resp.dump());
            return *out_response_json ? BOX_OK : BOX_ERR_INTERNAL;
        }
        return fail(&resp, "不是合法的 IPv4/IPv6 网段：" + s, out_response_json);
    }

    if (op == "convert") {
        const Value* ip = req.find("ip");
        if (!ip || !(ip->is_string() || ip->is_number()))
            return fail(&resp, "需要参数 ip（字符串地址或整数）", out_response_json);
        std::string to = "int";
        if (const Value* v = req.find("to"); v && v->is_string()) to = v->as_string();
        if (to != "int" && to != "hex")
            return fail(&resp, "to 必须是 int 或 hex", out_response_json);
        uint32_t v4 = 0;
        uint8_t v6[16];
        static const char* k_hex = "0123456789abcdef";
        if (ip->is_number()) {
            // 整数 → IPv4（IP↔整数反向；超 2^32 报错）
            const double d = ip->as_number();
            if (d < 0 || d > 4294967295.0 || d != double(int64_t(d)))
                return fail(&resp, "整数必须是 0-4294967295（IPv4 范围）", out_response_json);
            v4 = uint32_t(d);
            resp.set("ip", format_ipv4(v4));
            resp.set("version", 4);
            if (to == "int") resp.set("int", double(v4));
            else {
                char h[11];
                std::snprintf(h, sizeof h, "0x%08x", v4);
                resp.set("hex", h);
            }
        } else if (parse_ipv4(ip->as_string(), &v4)) {
            if (to == "int") {
                resp.set("int", double(v4));
            } else {
                char h[11];
                std::snprintf(h, sizeof h, "0x%08x", v4);
                resp.set("hex", h);
            }
            resp.set("version", 4);
        } else if (parse_ipv6(ip->as_string(), v6)) {
            std::string hex = "0x";
            for (int k = 0; k < 16; k++) {
                hex.push_back(k_hex[v6[k] >> 4]);
                hex.push_back(k_hex[v6[k] & 15]);
            }
            if (to == "int")
                return fail(&resp, "IPv6 数值超 2^53（JSON number 精度限制），请用 to=hex", out_response_json);
            resp.set("hex", hex);
            resp.set("version", 6);
        } else {
            return fail(&resp, "不是合法的 IPv4/IPv6 地址：" + ip->as_string(), out_response_json);
        }
        *out_response_json = box::dup_cstr(resp.dump());
        return *out_response_json ? BOX_OK : BOX_ERR_INTERNAL;
    }

    return fail(&resp, "不支持的操作 '" + op + "'（可选：info / cidr / convert）", out_response_json);
}

static const box::Module box_module_network_ip = {
    "network.ip",
    "network",
    "IP / CIDR 工具",
    R"([{"name":"op","type":"string","options":["info","cidr","convert"],"default":"info"},
        {"name":"ip","type":"string","required":true,"placeholder":"info/convert：IP 地址；cidr：网段"},
        {"name":"cidr","type":"string","required":false,"placeholder":"仅 cidr：192.168.1.0/24"},
        {"name":"to","type":"string","options":["int","hex"],"default":"int","placeholder":"仅 convert：int 仅 IPv4"}])",
    R"({"type":"json-tree"})",
    &invoke,
};

BOX_REGISTER_MODULE(box_module_network_ip)

} // namespace

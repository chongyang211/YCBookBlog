// text.diff —— 行级文本对比（LCS 最长公共子序列）
// 输出与 devtools.json.diff 同构：{same, counts{added,removed,changed}, changes[{path,kind,from,to}]}
// 前端复用 DiffViewer 渲染器
#include "abi/registry.hpp"
#include "box/box.h"
#include "support/json.hpp"

#include <string>
#include <vector>

namespace {

using box::json::Value;

constexpr size_t k_snippet_max = 160;
constexpr size_t k_cells_max = 4'000'000; // LCS 动态规划格子上限（约 16MB）

/* 按 '\n' 切行；去掉每行末尾 '\r'；以换行结尾的文本不产生末尾空行 */
std::vector<std::string> split_lines(const std::string& s) {
    std::vector<std::string> lines;
    size_t start = 0;
    while (start <= s.size()) {
        size_t end = s.find('\n', start);
        if (end == std::string::npos) {
            if (start < s.size()) lines.push_back(s.substr(start));
            break;
        }
        std::string line = s.substr(start, end - start);
        if (!line.empty() && line.back() == '\r') line.pop_back();
        lines.push_back(std::move(line));
        start = end + 1;
    }
    return lines;
}

std::string snippet(const std::string& s) {
    if (s.size() <= k_snippet_max) return s;
    return s.substr(0, k_snippet_max) + "…";
}

struct Change {
    std::string path;
    std::string kind; // added | removed | changed
    std::string from;
    std::string to;
};

int invoke(const char* request_json, char** out_response_json) {
    if (!request_json || !out_response_json) {
        box::set_error("text.diff: null argument");
        return BOX_ERR_ARGS;
    }
    std::string err;
    Value req = Value::parse(request_json, &err);
    if (!err.empty()) {
        box::set_error("text.diff: 请求不是合法 JSON: " + err);
        return BOX_ERR_ARGS;
    }
    const Value* a_text = req.find("a");
    const Value* b_text = req.find("b");
    if (!a_text || !a_text->is_string() || !b_text || !b_text->is_string()) {
        box::set_error("text.diff: 缺少字符串参数 a / b");
        return BOX_ERR_ARGS;
    }

    const std::vector<std::string> A = split_lines(a_text->as_string());
    const std::vector<std::string> B = split_lines(b_text->as_string());

    const size_t n = A.size(), m = B.size();
    if (n * m > k_cells_max) {
        box::set_error("text.diff: 文本过长（" + std::to_string(n) + " 行 × " +
                       std::to_string(m) + " 行超出对比上限），请缩小对比范围");
        return BOX_ERR_ARGS;
    }

    // LCS 长度表（滚动两行）
    std::vector<uint32_t> dp((n + 1) * (m + 1), 0);
    for (size_t i = n; i-- > 0;)
        for (size_t j = m; j-- > 0;)
            dp[i * (m + 1) + j] =
                A[i] == B[j] ? dp[(i + 1) * (m + 1) + j + 1] + 1
                             : (dp[(i + 1) * (m + 1) + j] >= dp[i * (m + 1) + j + 1]
                                    ? dp[(i + 1) * (m + 1) + j]
                                    : dp[i * (m + 1) + j + 1]);

    // 回溯得到操作序列：0=同 1=删 2=增
    struct Op {
        int kind;
        size_t a; // 行下标（0 起）
        size_t b;
    };
    std::vector<Op> ops;
    size_t i = 0, j = 0;
    while (i < n && j < m) {
        if (A[i] == B[j]) {
            ops.push_back({0, i, j});
            i++;
            j++;
        } else if (dp[(i + 1) * (m + 1) + j] >= dp[i * (m + 1) + j + 1]) {
            ops.push_back({1, i, j});
            i++;
        } else {
            ops.push_back({2, i, j});
            j++;
        }
    }
    while (i < n) ops.push_back({1, i++, j});
    while (j < m) ops.push_back({2, i, j++});

    // 相邻的删+增合并为「变更」
    std::vector<Change> changes;
    size_t added = 0, removed = 0, changed = 0;
    for (size_t k = 0; k < ops.size();) {
        if (ops[k].kind == 0) {
            k++;
            continue;
        }
        if (ops[k].kind == 1 && k + 1 < ops.size() && ops[k + 1].kind == 2) {
            changes.push_back({"第 " + std::to_string(ops[k].a + 1) + " 行", "changed",
                               snippet(A[ops[k].a]), snippet(B[ops[k + 1].b])});
            changed++;
            k += 2;
            continue;
        }
        if (ops[k].kind == 1) {
            changes.push_back({"第 " + std::to_string(ops[k].a + 1) + " 行", "removed",
                               snippet(A[ops[k].a]), "(无)"});
            removed++;
        } else {
            changes.push_back({"第 " + std::to_string(ops[k].b + 1) + " 行", "added",
                               "(无)", snippet(B[ops[k].b])});
            added++;
        }
        k++;
    }

    Value resp = Value::object();
    resp.set("ok", true);
    resp.set("same", changes.empty());
    Value counts = Value::object();
    counts.set("added", int64_t(added));
    counts.set("removed", int64_t(removed));
    counts.set("changed", int64_t(changed));
    Value arr = Value::array();
    for (auto& c : changes) {
        Value item = Value::object();
        item.set("path", c.path);
        item.set("kind", c.kind);
        item.set("from", c.from);
        item.set("to", c.to);
        arr.push(std::move(item));
    }
    resp.set("counts", std::move(counts));
    resp.set("changes", std::move(arr));
    *out_response_json = box::dup_cstr(resp.dump());
    return *out_response_json ? BOX_OK : BOX_ERR_INTERNAL;
}

static const box::Module box_module_text_diff = {
    "text.diff",
    "text",
    "文本对比",
    R"([{"name":"a","type":"string","multiline":true,"required":true},
        {"name":"b","type":"string","multiline":true,"required":true}])",
    R"({"type":"json_diff"})",
    &invoke,
};

BOX_REGISTER_MODULE(box_module_text_diff)

} // namespace

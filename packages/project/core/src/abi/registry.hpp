#pragma once
// box::Registry —— 模块注册表；各模块经 BOX_REGISTER_MODULE 自注册。
// 注意：核心以 OBJECT 库形式链入最终产物，保证注册器一定被链接（绕开静态库裁剪问题）。

#include <string>
#include <vector>

namespace box {

// 模块实现：解析 request_json，成功时把 malloc 的响应串写入 *out_response_json。
using box_invoke_fn = int (*)(const char* request_json, char** out_response_json);

struct Module {
    const char*   id;         // 如 "devtools.json.pretty"
    const char*   category;  // 如 "devtools"
    const char*   title;     // 如 "JSON 格式化"
    const char*   params_json; // 参数 schema（JSON 数组字面量）
    const char*   result_json; // 结果描述（JSON 对象字面量）
    box_invoke_fn invoke;
    const char*   ui_json = nullptr; // 可选 UI 提示（manifest v2 增量字段，如 {"workspace":"json-lab"}；null 不输出）
};

class Registry {
public:
    static Registry& instance();

    void add(const Module& m);
    const Module* find(const std::string& id) const;
    const std::vector<Module>& all() const;

private:
    Registry() = default;
    std::vector<Module> modules_;
};

// 错误上报：写入线程局部详情，box_last_error() 可读；每次 box_invoke 前自动清空
void set_error(const std::string& msg);
void clear_error();

// malloc 一份字符串副本（调用方用 box_free 释放）
char* dup_cstr(const std::string& s);

} // namespace box

#define BOX_CONCAT2_(a, b) a##b
#define BOX_CONCAT_(a, b) BOX_CONCAT2_(a, b)

// 用法：先定义 `static const box::Module box_module_xxx = {...};` 再
//       `BOX_REGISTER_MODULE(box_module_xxx)`
#define BOX_REGISTER_MODULE(modvar)                                             \
    namespace {                                                                  \
    struct BOX_CONCAT_(box_registrar_, __LINE__) {                               \
        BOX_CONCAT_(box_registrar_, __LINE__)()                                  \
        {                                                                         \
            ::box::Registry::instance().add(modvar);                              \
        }                                                                          \
    };                                                                             \
    static BOX_CONCAT_(box_registrar_, __LINE__)                                  \
        BOX_CONCAT_(box_registrar_instance_, __LINE__);                            \
    } /* namespace */

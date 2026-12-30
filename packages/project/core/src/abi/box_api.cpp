#include "abi/registry.hpp"
#include "box/box.h"
#include "support/json.hpp"

#include <cstdlib>
#include <cstring>
#include <new>
#include <string>

// ---- box::Registry / 错误详情 / 内存工具 ----

namespace box {

Registry& Registry::instance() {
    static Registry r;
    return r;
}

void Registry::add(const Module& m) { modules_.push_back(m); }

const Module* Registry::find(const std::string& id) const {
    for (const auto& m : modules_)
        if (id == m.id) return &m;
    return nullptr;
}

const std::vector<Module>& Registry::all() const { return modules_; }

namespace {
thread_local std::string g_error;
}

void set_error(const std::string& msg) { g_error = msg; }
void clear_error()                     { g_error.clear(); }

const char* last_error_cstr() { return g_error.empty() ? nullptr : g_error.c_str(); }

char* dup_cstr(const std::string& s) {
    void* p = std::malloc(s.size() + 1);
    if (!p) return nullptr;
    std::memcpy(p, s.data(), s.size());
    static_cast<char*>(p)[s.size()] = '\0';
    return static_cast<char*>(p);
}

// manifest 组装（分类表来自 docs/00.百宝箱技术设计方案.md §5.2）
namespace {
struct CatDef {
    const char* id;
    const char* title;
    const char* icon;
    const char* subtitle;
    const char* status; // live | coming | hidden
    std::vector<const char*> plan; // coming 状态的预告模块
};

const CatDef k_categories[] = {
    {"games",    "游戏盒",     "🎮", "街机/棋牌小游戏合集",       "live",    {}},
    {"devtools", "开发工具",   "🛠️", "开发者日常趁手小工具",       "live",    {}},
    {"files",    "文件助手",   "📁", "文档与批量文件处理",         "live",    {}},
    {"media",    "多媒体",     "🎬", "图片与音视频轻处理",         "live",    {}},
    {"text",     "文本与效率", "🔤", "文字加工与日常效率",         "live",    {}},
    {"calc",     "换算与计算", "🧮", "进制/单位/日期/颜色",       "live",    {}},
    {"security", "安全与隐私", "🔐", "加解密与完整性校验",         "live",    {}},
    {"network",  "网络工具",   "🌐", "连通性与报文分析",           "live",
     {"端口扫描（桌面）", "ping（桌面）"}},
    {"api",      "接口调试",   "📡", "HTTP 请求调试与代码生成",     "live",
     {"multipart 上传（桌面）", "OAuth2（桌面）"}},
    {"system",   "系统工具",   "🖥️", "与本机交互的实用工具",       "coming",
     {"剪贴板历史", "进程查看", "清理扫描", "启动项管理"}},
    {"edu",      "学习教育",  "📚", "练习器与可视化",             "coming",
     {"打字练习", "排序算法可视化", "背单词"}},
    {"lab",      "实验室",     "🧪", "新模块孵化场",               "hidden",  {}},
};
} // namespace

char* build_manifest() {
    using box::json::Value;

    Value root = Value::object();
    root.set("abi", int(BOX_ABI_VERSION));

    Value categories = Value::array();
    for (const auto& c : k_categories) {
        Value cat = Value::object();
        cat.set("id", c.id);
        cat.set("title", c.title);
        cat.set("icon", c.icon);
        cat.set("subtitle", c.subtitle);
        cat.set("status", c.status);
        if (!c.plan.empty()) {
            Value plan = Value::array();
            for (const char* p : c.plan) plan.push(Value(p));
            cat.set("plan", std::move(plan));
        }
        categories.push(std::move(cat));
    }
    root.set("categories", std::move(categories));

    Value modules = Value::array();
    for (const auto& m : Registry::instance().all()) {
        Value mod = Value::object();
        mod.set("id", m.id);
        mod.set("category", m.category);
        mod.set("title", m.title);

        std::string perr;
        Value params = Value::parse(m.params_json ? m.params_json : "[]", &perr);
        mod.set("params", perr.empty() ? std::move(params) : Value::array());

        std::string rerr;
        Value result = Value::parse(m.result_json ? m.result_json : "{}", &rerr);
        mod.set("result", rerr.empty() ? std::move(result) : Value::object());

        if (m.ui_json) {
            std::string uerr;
            Value ui = Value::parse(m.ui_json, &uerr);
            if (uerr.empty()) mod.set("ui", std::move(ui));
        }

        modules.push(std::move(mod));
    }
    root.set("modules", std::move(modules));

    return dup_cstr(root.dump());
}

} // namespace box

// ---- C ABI 实现 ----

struct box_runtime {
    int reserved = 0; // 预留：后续放运行期配置（日志开关、模块白名单等）
};

extern "C" {

int box_abi_version(void) { return BOX_ABI_VERSION; }

box_runtime* box_runtime_create(void) {
    return new (std::nothrow) box_runtime();
}

void box_runtime_destroy(box_runtime* rt) { delete rt; }

const char* box_last_error(box_runtime* /*rt*/) {
    // 线程局部详情，rt 仅用于契约对齐
    return box::last_error_cstr();
}

void box_free(void* p) { std::free(p); }

char* box_list_modules(box_runtime* rt) {
    box::clear_error();
    if (!rt) {
        box::set_error("box_list_modules: runtime is null");
        return nullptr;
    }
    char* m = box::build_manifest();
    if (!m) box::set_error("manifest allocation failed");
    return m;
}

char* box_invoke(box_runtime* rt, const char* module_id, const char* request_json) {
    box::clear_error();
    if (!rt || !module_id || !request_json) {
        box::set_error("box_invoke: null argument");
        return nullptr;
    }
    const box::Module* m = box::Registry::instance().find(module_id);
    if (!m) {
        box::set_error(std::string("module not found: ") + module_id);
        return nullptr;
    }
    char* resp = nullptr;
    // C ABI 边界兜底：模块实现里任何漏网的 C++ 异常（nlohmann 解析、std::stoi 越界、bad_alloc…）
    // 都不能穿出 extern "C"，否则宿主（wasm / FFI）会直接终止进程。统一转成 INTERNAL_ERROR + 错误详情。
    int st;
    try {
        st = m->invoke(request_json, &resp);
    } catch (const std::exception& e) {
        resp = nullptr;
        box::set_error(std::string("uncaught exception in module ") + module_id + ": " + e.what());
        st = BOX_ERR_INTERNAL;
    } catch (...) {
        resp = nullptr;
        box::set_error(std::string("uncaught non-standard exception in module ") + module_id);
        st = BOX_ERR_INTERNAL;
    }
    if (st != BOX_OK) return nullptr; // 模块内部已 set_error
    if (!resp) {
        box::set_error(std::string("module returned null response: ") + module_id);
        return nullptr;
    }
    return resp;
}

/* ③ 游戏接口：M3 之前没有注册任何游戏，先返回 NOT_FOUND */

box_status box_game_create(box_runtime* rt, const char* game_id, uint32_t /*seed*/,
                           void** out_game) {
    box::clear_error();
    if (!rt || !game_id || !out_game) {
        box::set_error("box_game_create: null argument");
        return BOX_ERR_ARGS;
    }
    box::set_error(std::string("game not registered: ") + game_id +
                   " (games arrive in M3)");
    return BOX_ERR_NOT_FOUND;
}

box_status box_game_step(void* game, const box_input* in, box_frame* out) {
    box::clear_error();
    if (!game || !in || !out) {
        box::set_error("box_game_step: null argument");
        return BOX_ERR_ARGS;
    }
    box::set_error("box_game_step: invalid game handle");
    return BOX_ERR_ARGS;
}

box_status box_game_snapshot(void* game, char** out_json) {
    box::clear_error();
    if (!game || !out_json) {
        box::set_error("box_game_snapshot: null argument");
        return BOX_ERR_ARGS;
    }
    box::set_error("box_game_snapshot: invalid game handle");
    return BOX_ERR_ARGS;
}

box_status box_game_restore(void* game, const char* json) {
    box::clear_error();
    if (!game || !json) {
        box::set_error("box_game_restore: null argument");
        return BOX_ERR_ARGS;
    }
    box::set_error("box_game_restore: invalid game handle");
    return BOX_ERR_ARGS;
}

void box_game_destroy(void* game) { (void)game; /* M3 起接管 */ }

/* ④ 长任务接口：M4 之前没有任务型模块 */

box_task* box_task_start(box_runtime* rt, const char* module_id,
                         const char* /*request_json*/) {
    box::clear_error();
    if (!rt || !module_id) {
        box::set_error("box_task_start: null argument");
        return nullptr;
    }
    box::set_error(std::string("task module not available: ") + module_id +
                   " (tasks arrive in M4)");
    return nullptr;
}

box_status box_task_poll(box_task* task, int* percent, int* done) {
    box::clear_error();
    if (!task || !percent || !done) {
        box::set_error("box_task_poll: null argument");
        return BOX_ERR_ARGS;
    }
    box::set_error("box_task_poll: invalid task handle");
    return BOX_ERR_ARGS;
}

char* box_task_result(box_task* task) {
    box::clear_error();
    if (!task) {
        box::set_error("box_task_result: null argument");
        return nullptr;
    }
    box::set_error("box_task_result: invalid task handle");
    return nullptr;
}

void box_task_destroy(box_task* task) { (void)task; /* M4 起接管 */ }

} // extern "C"

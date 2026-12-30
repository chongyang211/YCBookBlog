// abi_test —— C ABI 契约与模块链路单测
#include "box/box.h"
#include "abi/registry.hpp"
#include "support/json.hpp"

#include <gtest/gtest.h>
#include <stdexcept>
#include <string>

namespace j = box::json;

namespace {

class AbiTest : public ::testing::Test {
protected:
    void SetUp() override {
        rt_ = box_runtime_create();
        ASSERT_NE(rt_, nullptr);
    }
    void TearDown() override { box_runtime_destroy(rt_); }

    static j::Value parse_or_fail(const char* s) {
        std::string err;
        j::Value v = j::Value::parse(s ? s : "", &err);
        EXPECT_TRUE(err.empty()) << "bad json: " << err;
        return v;
    }

    box_runtime* rt_ = nullptr;
};

} // namespace

TEST_F(AbiTest, VersionMatchesContract) { EXPECT_EQ(box_abi_version(), BOX_ABI_VERSION); }

TEST_F(AbiTest, ManifestListsCategoriesAndModules) {
    char* raw = box_list_modules(rt_);
    ASSERT_NE(raw, nullptr);
    j::Value m = parse_or_fail(raw);
    box_free(raw);

    EXPECT_EQ(m.find("abi")->as_number(), double(BOX_ABI_VERSION));

    const j::Value* cats = m.find("categories");
    ASSERT_NE(cats, nullptr);
    ASSERT_TRUE(cats->is_array());
    EXPECT_EQ(cats->items().size(), 12u); // 8 上线 + 3 预留 + 1 隐藏（DEV-11-A 新增 api）
    const j::Value* media = nullptr;
    const j::Value* network = nullptr;
    const j::Value* security = nullptr;
    const j::Value* api = nullptr;
    for (const auto& c : cats->items()) {
        if (c.find("id")->as_string() == "media") media = &c;
        if (c.find("id")->as_string() == "network") network = &c;
        if (c.find("id")->as_string() == "security") security = &c;
        if (c.find("id")->as_string() == "api") api = &c;
    }
    ASSERT_NE(media, nullptr);
    EXPECT_EQ(media->find("status")->as_string(), "live");
    ASSERT_NE(network, nullptr);
    EXPECT_EQ(network->find("status")->as_string(), "live"); // DEV-10-A 转正
    EXPECT_EQ(network->find("plan")->items().size(), 2u);    // 端口扫描（桌面）/ping（桌面）留 B 批
    ASSERT_NE(security, nullptr);
    EXPECT_EQ(security->find("status")->as_string(), "live"); // P0：AES 上线后转正
    ASSERT_NE(api, nullptr);
    EXPECT_EQ(api->find("status")->as_string(), "live");      // DEV-11-A 新增
    EXPECT_EQ(api->find("plan")->items().size(), 2u);         // multipart/OAuth2（桌面）留 B 批

    const j::Value* mods = m.find("modules");
    ASSERT_NE(mods, nullptr);
    bool has_hello = false, has_json = false;
    for (const auto& mod : mods->items()) {
        const std::string& id = mod.find("id")->as_string();
        if (id == "devtools.hello") has_hello = true;
        if (id == "devtools.json") has_json = true;
    }
    EXPECT_TRUE(has_hello);
    EXPECT_TRUE(has_json);
}

TEST_F(AbiTest, InvokeHello) {
    char* r = box_invoke(rt_, "devtools.hello", R"({"name":"百宝箱"})");
    ASSERT_NE(r, nullptr);
    j::Value v = parse_or_fail(r);
    box_free(r);
    EXPECT_EQ(v.find("message")->as_string(), "Hello, 百宝箱!");
    EXPECT_EQ(v.find("abi")->as_number(), double(BOX_ABI_VERSION));
}

TEST_F(AbiTest, InvokeHelloDefaultName) {
    char* r = box_invoke(rt_, "devtools.hello", "{}");
    ASSERT_NE(r, nullptr);
    j::Value v = parse_or_fail(r);
    box_free(r);
    EXPECT_EQ(v.find("message")->as_string(), "Hello, world!");
}

TEST_F(AbiTest, InvokeJsonPrettyFormats) {
    char* r = box_invoke(rt_, "devtools.json",
                         R"({"text":"{\"a\":1,\"b\":[true,null,\"x\"]}","indent":2})");
    ASSERT_NE(r, nullptr);
    j::Value v = parse_or_fail(r);
    box_free(r);
    ASSERT_TRUE(v.find("ok")->as_bool());
    const std::string& text = v.find("text")->as_string();
    EXPECT_NE(text.find("\n  \"a\": 1"), std::string::npos);
    EXPECT_NE(text.find("\n    true"), std::string::npos);
}

TEST_F(AbiTest, InvokeJsonPrettyReportsInvalidText) {
    char* r = box_invoke(rt_, "devtools.json", R"({"text":"{bad json"})");
    ASSERT_NE(r, nullptr);
    j::Value v = parse_or_fail(r);
    box_free(r);
    EXPECT_FALSE(v.find("ok")->as_bool());
    // nlohmann 的 parse_error 详情（含行列位置）
    EXPECT_NE(v.find("error")->as_string().find("parse error"), std::string::npos);
}

TEST_F(AbiTest, UnknownModuleFailsWithError) {
    EXPECT_EQ(box_invoke(rt_, "no.such.module", "{}"), nullptr);
    const char* err = box_last_error(rt_);
    ASSERT_NE(err, nullptr);
    EXPECT_NE(std::string(err).find("module not found"), std::string::npos);
}

TEST_F(AbiTest, NullArgumentsRejected) {
    EXPECT_EQ(box_invoke(nullptr, "devtools.hello", "{}"), nullptr);
    EXPECT_EQ(box_invoke(rt_, nullptr, "{}"), nullptr);
    EXPECT_EQ(box_invoke(rt_, "devtools.hello", nullptr), nullptr);
    EXPECT_EQ(box_list_modules(nullptr), nullptr);
    EXPECT_NE(box_last_error(rt_), nullptr);
}

TEST_F(AbiTest, GameAndTaskStubsReportNotImplemented) {
    void* game = nullptr;
    EXPECT_EQ(box_game_create(rt_, "games.snake", 42, &game), BOX_ERR_NOT_FOUND);
    EXPECT_NE(box_last_error(rt_), nullptr);

    EXPECT_EQ(box_task_start(rt_, "files.hash", "{}"), nullptr);
    EXPECT_NE(box_last_error(rt_), nullptr);
}

// ---- C ABI 边界兜底：模块漏出的异常不得穿出 box_invoke（否则 wasm / FFI 宿主直接终止） ----
namespace {
int invoke_throw_std(const char*, char** out) {
    if (out) *out = nullptr;
    throw std::runtime_error("boom from module");
}
int invoke_throw_nonstd(const char*, char** out) {
    if (out) *out = nullptr;
    throw 42;
}
const box::Module k_throwing_modules[] = {
    {"test.throw_std", "test", "throws std::exception", "[]", "{}", &invoke_throw_std, nullptr},
    {"test.throw_nonstd", "test", "throws non-standard", "[]", "{}", &invoke_throw_nonstd, nullptr},
};
struct ThrowingModulesRegistrar {
    ThrowingModulesRegistrar() {
        for (const auto& m : k_throwing_modules) box::Registry::instance().add(m);
    }
} k_throwing_modules_registrar;
} // namespace

TEST_F(AbiTest, StdExceptionInsideModuleBecomesError) {
    EXPECT_EQ(box_invoke(rt_, "test.throw_std", "{}"), nullptr);
    const char* err = box_last_error(rt_);
    ASSERT_NE(err, nullptr);
    const std::string msg(err);
    EXPECT_NE(msg.find("uncaught exception in module test.throw_std"), std::string::npos);
    EXPECT_NE(msg.find("boom from module"), std::string::npos);
}

TEST_F(AbiTest, NonStandardExceptionInsideModuleBecomesError) {
    EXPECT_EQ(box_invoke(rt_, "test.throw_nonstd", "{}"), nullptr);
    const char* err = box_last_error(rt_);
    ASSERT_NE(err, nullptr);
    EXPECT_NE(std::string(err).find("non-standard exception in module test.throw_nonstd"), std::string::npos);
}

TEST_F(AbiTest, InvokeStillWorksAfterCaughtException) {
    char* r = box_invoke(rt_, "devtools.hello", R"({"name":"after"})");
    ASSERT_NE(r, nullptr);
    box_free(r);
}

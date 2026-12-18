// p0_tools_test —— DEV-15 P0 四项：text.case / text.diff / calc.color / timestamp 反向解析
#include "box/box.h"
#include "support/json.hpp"

#include <gtest/gtest.h>
#include <cstdio>
#include <string>

namespace j = box::json;

namespace {

class P0ToolsTest : public ::testing::Test {
protected:
    void SetUp() override {
        rt_ = box_runtime_create();
        ASSERT_NE(rt_, nullptr);
    }
    void TearDown() override { box_runtime_destroy(rt_); }

    /* 调模块并断言 BOX_OK；返回解析后的响应 */
    j::Value invoke_ok(const char* module, const char* request) {
        char* r = box_invoke(rt_, module, request);
        EXPECT_NE(r, nullptr) << (r ? "" : box_last_error(rt_));
        if (!r) return j::Value();
        std::string err;
        j::Value v = j::Value::parse(r, &err);
        box_free(r);
        EXPECT_TRUE(err.empty()) << "bad json: " << err;
        EXPECT_TRUE(v.find("ok")->as_bool()) << "module reported failure";
        return v;
    }

    /* 调模块并断言业务级失败（ok=false）；返回错误描述 */
    std::string invoke_bad(const char* module, const char* request) {
        char* r = box_invoke(rt_, module, request);
        EXPECT_NE(r, nullptr);
        if (!r) return "";
        std::string err;
        j::Value v = j::Value::parse(r, &err);
        box_free(r);
        EXPECT_TRUE(v.find("ok") && !v.find("ok")->as_bool());
        return v.find("error") ? v.find("error")->as_string() : "";
    }

    box_runtime* rt_ = nullptr;
};

} // namespace

/* ---- text.case ---- */

TEST_F(P0ToolsTest, CaseToSnake) {
    j::Value v = invoke_ok("text.case", R"({"text":"helloWorld","style":"snake"})");
    EXPECT_EQ(v.find("text")->as_string(), "hello_world");
    EXPECT_EQ(v.find("style")->as_string(), "snake");
    const j::Value* item = &v.find("items")->items()[0];
    EXPECT_EQ(item->find("detected")->as_string(), "camel");
}

TEST_F(P0ToolsTest, CaseAllStylesFromSnake) {
    const char* req = R"({"text":"hello_world","style":"%s"})";
    const char* styles[] = {"camel", "pascal", "snake", "kebab", "constant"};
    const char* want[] = {"helloWorld", "HelloWorld", "hello_world", "hello-world",
                          "HELLO_WORLD"};
    for (int i = 0; i < 5; i++) {
        char buf[128];
        std::snprintf(buf, sizeof buf, req, styles[i]);
        j::Value v = invoke_ok("text.case", buf);
        EXPECT_EQ(v.find("text")->as_string(), want[i]) << styles[i];
    }
}

TEST_F(P0ToolsTest, CaseBoundaryAcronym) {
    // 连续大写后跟小写才断词：HTTPServer → http server
    j::Value v = invoke_ok("text.case", R"({"text":"HTTPServer","style":"snake"})");
    EXPECT_EQ(v.find("text")->as_string(), "http_server");
    // 数字贴词：parse2JSONValue → parse2 json value
    j::Value w = invoke_ok("text.case", R"({"text":"parse2JSONValue","style":"snake"})");
    EXPECT_EQ(w.find("text")->as_string(), "parse2_json_value");
}

TEST_F(P0ToolsTest, CaseBatchMultiline) {
    j::Value v = invoke_ok("text.case",
                           R"({"text":"helloWorld\nfoo_bar\nHttpServer","style":"kebab"})");
    EXPECT_EQ(v.find("text")->as_string(), "hello-world\nfoo-bar\nhttp-server");
    EXPECT_EQ(v.find("count")->as_number(0), 3);
}

TEST_F(P0ToolsTest, CaseDetection) {
    struct {
        const char* in;
        const char* want;
    } cases[] = {{"getUser", "camel"},
                 {"GetUser", "pascal"},
                 {"get_user", "snake"},
                 {"GET_USER", "constant"},
                 {"get-user", "kebab"},
                 {"getuser", "lower"},
                 {"GETUSER", "upper"}};
    for (const auto& c : cases) {
        char buf[96];
        std::snprintf(buf, sizeof buf, R"({"text":"%s","style":"snake"})", c.in);
        j::Value v = invoke_ok("text.case", buf);
        EXPECT_EQ(v.find("items")->items()[0].find("detected")->as_string(), c.want)
            << c.in;
    }
}

TEST_F(P0ToolsTest, CaseErrors) {
    EXPECT_NE(invoke_bad("text.case", R"({"text":"x","style":"dot"})").find("不支持"),
              std::string::npos);
    EXPECT_NE(invoke_bad("text.case", R"({"text":"  "})").find("输入为空"),
              std::string::npos);
}

/* ---- text.diff ---- */

TEST_F(P0ToolsTest, DiffIdentical) {
    j::Value v = invoke_ok("text.diff", R"({"a":"a\nb","b":"a\nb"})");
    EXPECT_TRUE(v.find("same")->as_bool());
    EXPECT_EQ(v.find("counts")->find("added")->as_number(0), 0);
    EXPECT_TRUE(v.find("changes")->items().empty());
}

TEST_F(P0ToolsTest, DiffChangedMergesRemoveAdd) {
    j::Value v = invoke_ok(
        "text.diff", R"({"a":"alpha\nbeta\ngamma","b":"alpha\nBeta\ngamma"})");
    EXPECT_FALSE(v.find("same")->as_bool());
    EXPECT_EQ(v.find("counts")->find("changed")->as_number(0), 1);
    const auto& c = v.find("changes")->items()[0];
    EXPECT_EQ(c.find("kind")->as_string(), "changed");
    EXPECT_EQ(c.find("path")->as_string(), "第 2 行");
    EXPECT_EQ(c.find("from")->as_string(), "beta");
    EXPECT_EQ(c.find("to")->as_string(), "Beta");
}

TEST_F(P0ToolsTest, DiffAddRemove) {
    j::Value v = invoke_ok("text.diff", R"({"a":"a\nb\nc","b":"a\nc"})");
    EXPECT_EQ(v.find("counts")->find("removed")->as_number(0), 1);
    EXPECT_EQ(v.find("changes")->items()[0].find("kind")->as_string(), "removed");
    EXPECT_EQ(v.find("changes")->items()[0].find("from")->as_string(), "b");

    j::Value w = invoke_ok("text.diff", R"({"a":"a\nc","b":"a\nb\nc"})");
    EXPECT_EQ(w.find("counts")->find("added")->as_number(0), 1);
    EXPECT_EQ(w.find("changes")->items()[0].find("path")->as_string(), "第 2 行");
    EXPECT_EQ(w.find("changes")->items()[0].find("to")->as_string(), "b");
}

TEST_F(P0ToolsTest, DiffCrlfAndTrailingNewline) {
    j::Value v = invoke_ok("text.diff", R"({"a":"a\r\nb\r\n","b":"a\nb"})");
    EXPECT_TRUE(v.find("same")->as_bool());
}

/* ---- calc.color ---- */

TEST_F(P0ToolsTest, ColorHexRoundtrip) {
    j::Value v = invoke_ok("calc.color", R"({"input":"#FF0000"})");
    EXPECT_EQ(v.find("hex")->as_string(), "#FF0000");
    EXPECT_EQ(v.find("rgb")->as_string(), "rgb(255, 0, 0)");
    EXPECT_EQ(v.find("hsl")->as_string(), "hsl(0, 100%, 50%)");
    // WCAG：红对白 4.00:1、对黑 5.25:1（实测 python，非臆造）
    EXPECT_EQ(v.find("contrast_white")->as_string(), "4.00:1");
    EXPECT_EQ(v.find("contrast_black")->as_string(), "5.25:1");
    EXPECT_EQ(v.find("suggest")->as_string(), "黑底用此色");
}

TEST_F(P0ToolsTest, ColorShortHexAndAlpha) {
    j::Value v = invoke_ok("calc.color", R"({"input":"#f00"})");
    EXPECT_EQ(v.find("hex")->as_string(), "#FF0000");
    j::Value a = invoke_ok("calc.color", R"({"input":"#FF000080"})");
    EXPECT_EQ(a.find("hex")->as_string(), "#FF000080");
    EXPECT_EQ(a.find("alpha")->as_number(0), 50);
}

TEST_F(P0ToolsTest, ColorRgbPercentAndHsl) {
    j::Value p = invoke_ok("calc.color", R"json({"input":"rgb(100%, 0%, 0%)"})json");
    EXPECT_EQ(p.find("hex")->as_string(), "#FF0000");
    j::Value g = invoke_ok("calc.color", R"json({"input":"hsl(120, 100%, 50%)"})json");
    EXPECT_EQ(g.find("hex")->as_string(), "#00FF00");
    j::Value w = invoke_ok("calc.color", R"json({"input":"rgb(0, 0, 0)"})json");
    EXPECT_EQ(w.find("contrast_white")->as_string(), "21.00:1");
    EXPECT_EQ(w.find("suggest")->as_string(), "白底用此色（对白底对比度达标 AA）");
}

TEST_F(P0ToolsTest, ColorInvalid) {
    EXPECT_NE(invoke_bad("calc.color", R"({"input":"not-a-color"})").find("无法解析"),
              std::string::npos);
    EXPECT_NE(invoke_bad("calc.color", R"({"input":"#12345"})").find("无法解析"),
              std::string::npos);
}

/* ---- devtools.timestamp 反向解析 ---- */

TEST_F(P0ToolsTest, TimestampTextDateOnly) {
    // 期望值经 `date -j -u -f` 实算：2026-12-18 UTC 零点 = 1797552000
    j::Value v = invoke_ok("devtools.timestamp", R"({"text":"2026-12-18"})");
    EXPECT_EQ(v.find("epoch_s")->as_number(0), 1797552000);
    EXPECT_EQ(v.find("iso")->as_string(), "2026-12-18T00:00:00Z");
}

TEST_F(P0ToolsTest, TimestampTextDateTimeAndZone) {
    j::Value v = invoke_ok("devtools.timestamp",
                           R"({"text":"2026-12-18 09:30:00"})");
    EXPECT_EQ(v.find("epoch_s")->as_number(0), 1797586200);

    j::Value z = invoke_ok("devtools.timestamp",
                           R"({"text":"2026-12-18T09:30:00Z"})");
    EXPECT_EQ(z.find("epoch_s")->as_number(0), 1797586200);

    // +08:00 → UTC 01:30
    j::Value c = invoke_ok("devtools.timestamp",
                           R"({"text":"2026-12-18T09:30:00+08:00"})");
    EXPECT_EQ(c.find("epoch_s")->as_number(0), 1797557400);

    j::Value f = invoke_ok("devtools.timestamp",
                           R"({"text":"2026-12-18T09:30:00.500Z"})");
    EXPECT_EQ(f.find("epoch_ms")->as_number(0), 1797586200500);
}

TEST_F(P0ToolsTest, TimestampTextPriorityAndNumeric) {
    // text 优先于 ts
    j::Value v = invoke_ok("devtools.timestamp",
                           R"({"text":"2026-12-18","ts":1000000000})");
    EXPECT_EQ(v.find("epoch_s")->as_number(0), 1797552000);
    // 纯数字文本按时间戳口径
    j::Value n = invoke_ok("devtools.timestamp", R"({"text":"1000000000"})");
    EXPECT_EQ(n.find("epoch_s")->as_number(0), 1000000000);
    EXPECT_EQ(n.find("epoch_ms")->as_number(0), 1000000000000);
    // ts 数字路径不回归
    j::Value t = invoke_ok("devtools.timestamp", R"({"ts":1000000000})");
    EXPECT_EQ(t.find("epoch_s")->as_number(0), 1000000000);
}

TEST_F(P0ToolsTest, TimestampTextErrors) {
    EXPECT_NE(invoke_bad("devtools.timestamp", R"({"text":"abc"})").find("无法解析"),
              std::string::npos);
    EXPECT_NE(invoke_bad("devtools.timestamp", R"({"text":"2026-13-01"})").find("月份"),
              std::string::npos);
    EXPECT_NE(invoke_bad("devtools.timestamp", R"({"text":"2026-02-29"})").find("闰年"),
              std::string::npos);
    EXPECT_NE(invoke_bad("devtools.timestamp", R"({"text":"2026-12-18X"})").find("时间"),
              std::string::npos);
}

/* ---- manifest 应包含全部 P0 新模块 ---- */

TEST_F(P0ToolsTest, ManifestListsP0Modules) {
    char* raw = box_list_modules(rt_);
    ASSERT_NE(raw, nullptr);
    std::string err;
    j::Value m = j::Value::parse(raw, &err);
    box_free(raw);
    ASSERT_TRUE(err.empty());

    const char* ids[] = {"text.case", "text.diff", "calc.color"};
    const j::Value* mods = m.find("modules");
    ASSERT_NE(mods, nullptr);
    for (const char* id : ids) {
        bool found = false;
        for (const auto& mod : mods->items())
            if (mod.find("id")->as_string() == id) found = true;
        EXPECT_TRUE(found) << "manifest 缺少模块 " << id;
    }
}

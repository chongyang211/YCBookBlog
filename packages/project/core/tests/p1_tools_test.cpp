// p1_tools_test —— DEV-15 P1 四项：text.clean / network.status / calc.datecalc / devtools.lorem
#include "box/box.h"
#include "support/json.hpp"

#include <gtest/gtest.h>
#include <cstdio>
#include <string>

namespace j = box::json;

namespace {

class P1ToolsTest : public ::testing::Test {
protected:
    void SetUp() override {
        rt_ = box_runtime_create();
        ASSERT_NE(rt_, nullptr);
    }
    void TearDown() override { box_runtime_destroy(rt_); }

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

/* ---- text.clean ---- */

TEST_F(P1ToolsTest, CleanTrimAndRemoveEmpty) {
    j::Value v = invoke_ok("text.clean",
                           R"({"text":"  a  \n\nb\t\n  \n c ","trim":true,"remove_empty":true})");
    EXPECT_EQ(v.find("text")->as_string(), "a\nb\nc");
    EXPECT_EQ(v.find("count_in")->as_number(), 5);
    EXPECT_EQ(v.find("count_out")->as_number(), 3);
    EXPECT_EQ(v.find("removed")->find("empty")->as_number(), 2);
}

TEST_F(P1ToolsTest, CleanUniqueKeepsOrder) {
    j::Value v = invoke_ok("text.clean",
                           R"({"text":"b\na\nb\nc\na","unique":true,"trim":true})");
    EXPECT_EQ(v.find("text")->as_string(), "b\na\nc");
    EXPECT_EQ(v.find("removed")->find("duplicate")->as_number(), 2);
}

TEST_F(P1ToolsTest, CleanSortModes) {
    j::Value v = invoke_ok("text.clean",
                           R"({"text":"pear\napple\nfig","sort":"asc","trim":true})");
    EXPECT_EQ(v.find("text")->as_string(), "apple\nfig\npear");
    j::Value w = invoke_ok("text.clean",
                           R"({"text":"pear\napple\nfig","sort":"length_asc","trim":true})");
    EXPECT_EQ(w.find("text")->as_string(), "fig\npear\napple");
    j::Value d = invoke_ok("text.clean",
                           R"({"text":"apple\nfig\npear","sort":"desc","trim":true})");
    EXPECT_EQ(d.find("text")->as_string(), "pear\nfig\napple");
}

TEST_F(P1ToolsTest, CleanRemoveByRegex) {
    // 删除以 # 开头的注释行
    j::Value v = invoke_ok("text.clean",
                           R"({"text":"keep\n# comment\nalso\n# another","remove_regex":"^#","trim":true,"remove_empty":true})");
    EXPECT_EQ(v.find("text")->as_string(), "keep\nalso");
    EXPECT_EQ(v.find("removed")->find("regex")->as_number(), 2);
}

TEST_F(P1ToolsTest, CleanInvalidRegexIsUserError) {
    const std::string err = invoke_bad("text.clean",
                                       R"({"text":"a\nb","remove_regex":"[unclosed"})");
    EXPECT_NE(err.find("正则"), std::string::npos);
}

TEST_F(P1ToolsTest, CleanInvalidSortIsUserError) {
    const std::string err = invoke_bad("text.clean", R"({"text":"a","sort":"weird"})");
    EXPECT_NE(err.find("排序"), std::string::npos);
}

/* ---- network.status ---- */

TEST_F(P1ToolsTest, StatusExactCode) {
    j::Value v = invoke_ok("network.status", R"({"code":404})");
    EXPECT_EQ(v.find("count")->as_number(), 1);
    const j::Value& item = v.find("items")->items()[0];
    EXPECT_EQ(item.find("code")->as_number(), 404);
    EXPECT_EQ(item.find("phrase")->as_string(), "Not Found");
    EXPECT_EQ(item.find("category")->as_string(), "client_error");
}

TEST_F(P1ToolsTest, StatusCategoryFilter) {
    j::Value v = invoke_ok("network.status", R"({"category":"server_error"})");
    const j::Value::Array& items = v.find("items")->items();
    EXPECT_GT(items.size(), 0u);
    for (const auto& it : items) {
        EXPECT_EQ(it.find("category")->as_string(), "server_error");
    }
}

TEST_F(P1ToolsTest, StatusQuerySearch) {
    // 关键词命中短语与描述
    j::Value v = invoke_ok("network.status", R"({"query":"重定向"})");
    const j::Value::Array& items = v.find("items")->items();
    EXPECT_GT(items.size(), 0u);
    for (const auto& it : items) {
        const std::string desc = it.find("description")->as_string();
        EXPECT_TRUE(desc.find("重定向") != std::string::npos || desc.find("重试") != std::string::npos)
            << desc;
    }
    // 编号搜索
    j::Value w = invoke_ok("network.status", R"({"query":"429"})");
    EXPECT_EQ(w.find("count")->as_number(), 1);
}

TEST_F(P1ToolsTest, StatusNoArgsSummaryAndUnknownCode) {
    j::Value v = invoke_ok("network.status", R"({})");
    EXPECT_TRUE(v.find("summary") != nullptr);
    EXPECT_TRUE(v.find("hint") != nullptr);
    // 自定义码 599 回退为区间归类说明
    j::Value w = invoke_ok("network.status", R"({"code":599})");
    EXPECT_EQ(w.find("count")->as_number(), 1);
    EXPECT_EQ(w.find("items")->items()[0].find("category")->as_string(), "server_error");
}

TEST_F(P1ToolsTest, StatusInvalidInputs) {
    invoke_bad("network.status", R"({"code":42})");
    invoke_bad("network.status", R"({"code":999})");
    invoke_bad("network.status", R"({"category":"weird"})");
}

/* ---- calc.datecalc ---- */

TEST_F(P1ToolsTest, DateDiffSameMonth) {
    j::Value v = invoke_ok("calc.datecalc",
                           R"({"mode":"diff","date1":"2026-01-01","date2":"2026-01-31"})");
    EXPECT_EQ(v.find("days")->as_number(), 30);
    EXPECT_EQ(v.find("weeks_days")->as_string(), "4 周 + 2 天");
    EXPECT_EQ(v.find("hours")->as_number(), 720);
}

TEST_F(P1ToolsTest, DateDiffLeapYearAndNegative) {
    // 2024 闰年
    j::Value v = invoke_ok("calc.datecalc",
                           R"({"mode":"diff","date1":"2024-02-28","date2":"2024-03-01"})");
    EXPECT_EQ(v.find("days")->as_number(), 2);
    // 反向为负；周数向下取整口径：-10 天 = -2 周 + 4 天
    j::Value w = invoke_ok("calc.datecalc",
                           R"({"mode":"diff","date1":"2026-01-11","date2":"2026-01-01"})");
    EXPECT_EQ(w.find("days")->as_number(), -10);
    EXPECT_EQ(w.find("weeks_days")->as_string(), "-2 周 + 4 天");
}

TEST_F(P1ToolsTest, DateDiffWeekdayKnownDate) {
    // 2026-01-01 是周四
    j::Value v = invoke_ok("calc.datecalc",
                           R"({"mode":"diff","date1":"2026-01-01","date2":"2026-01-02"})");
    EXPECT_EQ(v.find("date1")->find("weekday")->as_string(), "周四");
}

TEST_F(P1ToolsTest, DateAddDays) {
    // 跨月：2026-01-31 + 1 = 2026-02-01（周日）
    j::Value v = invoke_ok("calc.datecalc",
                           R"({"mode":"add","date1":"2026-01-31","days":1})");
    EXPECT_EQ(v.find("result")->find("date")->as_string(), "2026-02-01");
    EXPECT_EQ(v.find("result")->find("weekday")->as_string(), "周日");
    // 负天数与闰年：2024-03-01 - 1 = 2024-02-29
    j::Value w = invoke_ok("calc.datecalc",
                           R"({"mode":"add","date1":"2024-03-01","days":-1})");
    EXPECT_EQ(w.find("result")->find("date")->as_string(), "2024-02-29");
}

TEST_F(P1ToolsTest, DateWorkdays) {
    // 2026-01-05（周一）至 2026-01-11（周日）：5 工作日 + 2 周末
    j::Value v = invoke_ok("calc.datecalc",
                           R"({"mode":"workdays","date1":"2026-01-05","date2":"2026-01-11"})");
    EXPECT_EQ(v.find("workdays")->as_number(), 5);
    EXPECT_EQ(v.find("weekend_days")->as_number(), 2);
    EXPECT_EQ(v.find("total_days")->as_number(), 7);
    // 反向区间自动交换
    j::Value w = invoke_ok("calc.datecalc",
                           R"({"mode":"workdays","date1":"2026-01-11","date2":"2026-01-05"})");
    EXPECT_EQ(w.find("workdays")->as_number(), 5);
    EXPECT_EQ(w.find("reversed")->as_bool(), true);
}

TEST_F(P1ToolsTest, DateInvalidInputs) {
    const std::string e1 = invoke_bad("calc.datecalc",
                                      R"({"mode":"diff","date1":"2026-02-30","date2":"2026-03-01"})");
    EXPECT_NE(e1.find("日超出"), std::string::npos);
    const std::string e2 = invoke_bad("calc.datecalc",
                                      R"({"mode":"diff","date1":"2025-02-29","date2":"2025-03-01"})");
    EXPECT_NE(e2.find("闰年"), std::string::npos);
    invoke_bad("calc.datecalc", R"({"mode":"diff","date1":"20260101","date2":"2026-01-02"})");
    invoke_bad("calc.datecalc", R"({"mode":"add","date1":"2026-01-01"})");
}

/* ---- devtools.lorem ---- */

TEST_F(P1ToolsTest, LoremObjectStructureAndCount) {
    j::Value v = invoke_ok("devtools.lorem",
                           R"json({"sample":"{\"id\":1,\"name\":\"x\",\"age\":30,\"email\":\"a@b.c\",\"tags\":[\"t\"],\"active\":true,\"note\":null}","count":5})json");
    const j::Value::Array& items = v.find("items")->items();
    EXPECT_EQ(items.size(), 5u);
    for (const auto& it : items) {
        EXPECT_TRUE(it.find("id") != nullptr);
        EXPECT_TRUE(it.find("name")->is_string());
        // age 走键名启发式：18-65
        EXPECT_GE(it.find("age")->as_number(), 18);
        EXPECT_LE(it.find("age")->as_number(), 65);
        EXPECT_TRUE(it.find("email")->is_string());
        EXPECT_NE(it.find("email")->as_string().find("@"), std::string::npos);
        // 数组按模板生成 2-3 个元素
        EXPECT_GE(it.find("tags")->items().size(), 2u);
        EXPECT_LE(it.find("tags")->items().size(), 3u);
        EXPECT_TRUE(it.find("active")->is_bool());
        EXPECT_TRUE(it.find("note")->is_null());
    }
}

TEST_F(P1ToolsTest, LoremSeedReproducible) {
    const char* req = R"({"sample":"{\"name\":\"x\",\"price\":9.9}","count":3,"seed":1234})";
    j::Value a = invoke_ok("devtools.lorem", req);
    j::Value b = invoke_ok("devtools.lorem", req);
    EXPECT_EQ(a.find("items")->dump(), b.find("items")->dump());
    // 不同种子结果不同（极小概率相同，取 10 字段对拍足够区分）
    j::Value c = invoke_ok("devtools.lorem",
                           R"({"sample":"{\"name\":\"x\",\"price\":9.9}","count":3,"seed":999})");
    EXPECT_NE(a.find("items")->dump(), c.find("items")->dump());
}

TEST_F(P1ToolsTest, LoremArrayTemplateAndPhoneHeuristic) {
    j::Value v = invoke_ok("devtools.lorem",
                           R"({"sample":"[{\"user_name\":\"x\",\"phone\":\"1\",\"price\":1}]","count":2})");
    const j::Value::Array& items = v.find("items")->items();
    EXPECT_EQ(items.size(), 2u);
    for (const auto& it : items) {
        // user_name 命中 name 启发式 → 中文姓名
        EXPECT_LE(it.find("user_name")->as_string().size(), 8u);
        // phone → 13 开头 11 位
        const std::string phone = it.find("phone")->as_string();
        EXPECT_EQ(phone.size(), 11u);
        EXPECT_EQ(phone.substr(0, 2), "13");
        EXPECT_GT(it.find("price")->as_number(), 10);
    }
}

TEST_F(P1ToolsTest, LoremInvalidInputs) {
    invoke_bad("devtools.lorem", R"({"sample":"not json"})");
    invoke_bad("devtools.lorem", R"({"sample":"\"just a string\""})");
    invoke_bad("devtools.lorem", R"({"sample":"[]"})");
    invoke_bad("devtools.lorem", R"({"sample":"{}","count":0})");
    invoke_bad("devtools.lorem", R"({"sample":"{}","count":101})");
}

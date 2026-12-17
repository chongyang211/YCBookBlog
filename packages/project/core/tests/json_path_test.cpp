// json_path_test —— devtools.json.path 的 JSONPath 子集语法表（DEV-7 spec §3.3）
#include "box/box.h"
#include "support/json.hpp"

#include <gtest/gtest.h>
#include <string>

namespace j = box::json;

namespace {

class JsonPathTest : public ::testing::Test {
protected:
    void SetUp() override {
        rt_ = box_runtime_create();
        ASSERT_NE(rt_, nullptr);
    }
    void TearDown() override { box_runtime_destroy(rt_); }

    j::Value query(const char* text, const char* path, int limit = 200) {
        const std::string req = std::string(R"({"text":)") + j::Value(text).dump() +
                                R"(,"path":")" + path + R"(","limit":)" +
                                std::to_string(limit) + "}";
        char* r = box_invoke(rt_, "devtools.json.path", req.c_str());
        EXPECT_NE(r, nullptr) << (r ? "" : box_last_error(rt_));
        if (!r) return j::Value();
        std::string err;
        j::Value v = j::Value::parse(r, &err);
        box_free(r);
        EXPECT_TRUE(err.empty()) << "bad json: " << err;
        EXPECT_TRUE(v.find("ok")->as_bool()) << "module reported failure";
        return v;
    }

    std::string query_bad(const char* text, const char* path) {
        const std::string req = std::string(R"({"text":)") + j::Value(text).dump() +
                                R"(,"path":")" + path + "\"}";
        char* r = box_invoke(rt_, "devtools.json.path", req.c_str());
        EXPECT_NE(r, nullptr);
        if (!r) return "";
        std::string err;
        j::Value v = j::Value::parse(r, &err);
        box_free(r);
        EXPECT_TRUE(v.find("ok") && !v.find("ok")->as_bool());
        return v.find("error") ? v.find("error")->as_string() : "";
    }

    static std::string path_at(const j::Value& resp, size_t i) {
        return resp.find("matches")->items()[i].find("path")->as_string();
    }

    static std::string value_at(const j::Value& resp, size_t i) {
        return resp.find("matches")->items()[i].find("value")->as_string();
    }

    box_runtime* rt_ = nullptr;
};

const char* kDoc = R"({"a":{"b":[10,20,{"c":"x","qty":5},{"c":"y","qty":15}],"n":1},
                    "items":[{"qty":2},{"qty":9}],"s":"hello"})";

} // namespace

TEST_F(JsonPathTest, RootAndChild) {
    j::Value v = query(kDoc, "$.a.n");
    ASSERT_EQ(v.find("count")->as_number(), 1);
    EXPECT_EQ(path_at(v, 0), "$.a.n");
    EXPECT_EQ(value_at(v, 0), "1");
}

TEST_F(JsonPathTest, QuotedChild) {
    j::Value v = query(kDoc, "$['s']");
    ASSERT_EQ(v.find("count")->as_number(), 1);
    EXPECT_EQ(value_at(v, 0), "\"hello\"");
}

TEST_F(JsonPathTest, IndexAndIndexList) {
    j::Value one = query(kDoc, "$.a.b[1]");
    ASSERT_EQ(one.find("count")->as_number(), 1);
    EXPECT_EQ(value_at(one, 0), "20");

    j::Value list = query(kDoc, "$.a.b[0,3]");
    ASSERT_EQ(list.find("count")->as_number(), 2);
    EXPECT_EQ(value_at(list, 0), "10");
    EXPECT_EQ(path_at(list, 1), "$.a.b[3]");
}

TEST_F(JsonPathTest, Wildcard) {
    j::Value v = query(R"([1,2,3])", "$[*]");
    ASSERT_EQ(v.find("count")->as_number(), 3);
    j::Value obj = query(R"({"x":1,"y":2})", "$.*");
    ASSERT_EQ(obj.find("count")->as_number(), 2);
}

TEST_F(JsonPathTest, RecursiveDescent) {
    j::Value v = query(kDoc, "$..c");
    ASSERT_EQ(v.find("count")->as_number(), 2);
    EXPECT_EQ(path_at(v, 0), "$.a.b[2].c");
    EXPECT_EQ(path_at(v, 1), "$.a.b[3].c");

    j::Value w = query(kDoc, "$..*");
    EXPECT_GT(w.find("count")->as_number(), 10); // 全部后代
}

TEST_F(JsonPathTest, FilterCompareAndCombine) {
    j::Value v = query(kDoc, "$.items[?(@.qty>5)]");
    ASSERT_EQ(v.find("count")->as_number(), 1);
    EXPECT_EQ(path_at(v, 0), "$.items[1]");

    j::Value combined = query(kDoc, "$.a.b[?(@.qty>0&&@.qty<10)].c");
    ASSERT_EQ(combined.find("count")->as_number(), 1);
    EXPECT_EQ(value_at(combined, 0), "\"x\"");

    j::Value eq = query(kDoc, "$.a.b[?(@.c=='y')]");
    ASSERT_EQ(eq.find("count")->as_number(), 1);
    EXPECT_EQ(path_at(eq, 0), "$.a.b[3]");

    j::Value exists = query(kDoc, "$.a.b[?(@.c)]");
    ASSERT_EQ(exists.find("count")->as_number(), 2);
}

TEST_F(JsonPathTest, LimitTruncates) {
    j::Value v = query(R"([1,2,3,4,5])", "$[*]", 2);
    ASSERT_EQ(v.find("count")->as_number(), 2);
    EXPECT_TRUE(v.find("truncated")->as_bool());
}

TEST_F(JsonPathTest, EmptyResultAndErrors) {
    j::Value v = query(kDoc, "$.nope.missing");
    ASSERT_EQ(v.find("count")->as_number(), 0);

    const std::string e1 = query_bad(kDoc, "a.b");   // 缺 $ 根
    EXPECT_NE(e1.find("JSONPath"), std::string::npos);
    const std::string e2 = query_bad(kDoc, "$.a[?(@.x>1||@.y>2)]"); // || 不支持
    EXPECT_NE(e2.find("||"), std::string::npos);
    const std::string e3 = query_bad(kDoc, "$.a[?(@.x"); // 缺闭合括号
    EXPECT_NE(e3.find("期望"), std::string::npos);
}

TEST_F(JsonPathTest, BadDocumentFails) {
    const std::string req =
        std::string(R"({"text":)") + j::Value("{bad").dump() + R"(,"path":"$.a"})";
    char* r = box_invoke(rt_, "devtools.json.path", req.c_str());
    ASSERT_NE(r, nullptr);
    std::string err;
    j::Value v = j::Value::parse(r, &err);
    box_free(r);
    EXPECT_TRUE(v.find("ok")->as_bool() == false);
    EXPECT_TRUE(v.find("valid") && !v.find("valid")->as_bool());
}

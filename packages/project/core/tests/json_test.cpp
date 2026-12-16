// json_test —— box::json 解析/序列化单测
#include "support/json.hpp"

#include <gtest/gtest.h>

namespace j = box::json;

TEST(JsonParse, Primitives) {
    std::string err;
    EXPECT_EQ(j::Value::parse("null", &err).type(), j::Value::Type::Null);
    EXPECT_TRUE(j::Value::parse("true", &err).as_bool());
    EXPECT_FALSE(j::Value::parse("false", &err).as_bool());
    EXPECT_EQ(j::Value::parse("42", &err).as_number(), 42.0);
    EXPECT_EQ(j::Value::parse("-1.5e2", &err).as_number(), -150.0);
    EXPECT_EQ(j::Value::parse("\"hi\"", &err).as_string(), "hi");
    EXPECT_TRUE(err.empty());
}

TEST(JsonParse, NestedStructures) {
    std::string err;
    auto v = j::Value::parse(R"({"a":[1,{"b":null}],"c":{}})", &err);
    ASSERT_TRUE(err.empty());
    ASSERT_TRUE(v.is_object());
    const j::Value* a = v.find("a");
    ASSERT_NE(a, nullptr);
    ASSERT_TRUE(a->is_array());
    ASSERT_EQ(a->items().size(), 2u);
    EXPECT_EQ(a->items()[0].as_number(), 1.0);
    ASSERT_EQ(v.find("c")->members().size(), 0u);
    EXPECT_EQ(v.find("missing"), nullptr);
}

TEST(JsonParse, StringEscapes) {
    std::string err;
    auto v = j::Value::parse("\"a\\nb\\t\\\"c\"", &err);
    ASSERT_TRUE(err.empty());
    EXPECT_EQ(v.as_string(), "a\nb\t\"c");

    // \uXXXX → UTF-8（BMP）
    EXPECT_EQ(j::Value::parse("\"\\u4e2d\"", &err).as_string(), u8"中");
    // 代理对 → UTF-8（增补平面）
    EXPECT_EQ(j::Value::parse("\"\\ud83d\\ude00\"", &err).as_string(), u8"😀");
    // 裸代理必须报错
    EXPECT_FALSE(j::Value::parse("\"\\ud83d\"", &err).is_string());
    EXPECT_FALSE(err.empty());
}

TEST(JsonParse, Errors) {
    std::string err;
    j::Value::parse("{\"a\":1,}", &err);
    EXPECT_NE(err.find("offset"), std::string::npos);

    j::Value::parse("[1,2", &err);
    EXPECT_NE(err.find("unterminated"), std::string::npos);

    j::Value::parse("\"abc", &err);
    EXPECT_NE(err.find("unterminated"), std::string::npos);

    j::Value::parse("1 2", &err); // 尾随垃圾
    EXPECT_NE(err.find("trailing"), std::string::npos);

    j::Value::parse("tru", &err);
    EXPECT_FALSE(err.empty());

    EXPECT_EQ(j::Value::parse("", &err).type(), j::Value::Type::Null);
    EXPECT_FALSE(err.empty());
}

TEST(JsonDump, CompactAndPretty) {
    j::Value v = j::Value::object();
    v.set("a", 1);
    v.set("flag", true);
    j::Value arr = j::Value::array();
    arr.push("x");
    arr.push(nullptr);
    v.set("list", std::move(arr));

    EXPECT_EQ(v.dump(), R"({"a":1,"flag":true,"list":["x",null]})");

    std::string pretty = v.dump(2);
    EXPECT_NE(pretty.find("\n  \"a\": 1"), std::string::npos);
    EXPECT_NE(pretty.find("\n    \"x\""), std::string::npos);

    // 空容器
    EXPECT_EQ(j::Value::array().dump(), "[]");
    EXPECT_EQ(j::Value::object().dump(2), "{}");
}

TEST(JsonDump, StringEscapingAndNumbers) {
    j::Value v("a\"b\\c\nd\x01");
    EXPECT_EQ(v.dump(), "\"a\\\"b\\\\c\\nd\\u0001\"");

    EXPECT_EQ(j::Value(100).dump(), "100");
    EXPECT_EQ(j::Value(-7).dump(), "-7");
    // 非整数走 %.17g，往返保持值不变
    double d = 0.1;
    std::string err;
    double back = j::Value::parse(j::Value(d).dump(), &err).as_number();
    EXPECT_DOUBLE_EQ(back, d);
}

TEST(JsonRoundTrip, ParseDumpParse) {
    std::string src = R"({"name":"百宝箱","items":[{"id":1,"ok":true},null],"note":"emoji 😀 ok"})";
    std::string err;
    auto v1 = j::Value::parse(src, &err);
    ASSERT_TRUE(err.empty());
    auto v2 = j::Value::parse(v1.dump(), &err);
    ASSERT_TRUE(err.empty());
    EXPECT_EQ(v1.dump(), v2.dump());
    EXPECT_EQ(v1.find("note")->as_string(), "emoji 😀 ok");
}

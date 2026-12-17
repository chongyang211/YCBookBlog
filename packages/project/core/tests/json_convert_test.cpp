// json_convert_test —— devtools.json.convert 五格式互转方向矩阵（DEV-7 spec §3.3）
#include "box/box.h"
#include "support/json.hpp"

#include <gtest/gtest.h>
#include <string>

namespace j = box::json;

namespace {

class JsonConvertTest : public ::testing::Test {
protected:
    void SetUp() override {
        rt_ = box_runtime_create();
        ASSERT_NE(rt_, nullptr);
    }
    void TearDown() override { box_runtime_destroy(rt_); }

    j::Value convert(const std::string& text, const std::string& from, const std::string& to,
                     const std::string& extra = "") {
        const std::string req = std::string(R"({"text":)") + j::Value(text).dump() +
                                R"(,"from":")" + from +
                                R"(","to":")" + to + R"(")" + extra + "}";
        char* r = box_invoke(rt_, "devtools.json.convert", req.c_str());
        EXPECT_NE(r, nullptr) << (r ? "" : box_last_error(rt_));
        if (!r) return j::Value();
        std::string err;
        j::Value v = j::Value::parse(r, &err);
        box_free(r);
        EXPECT_TRUE(err.empty()) << "bad json: " << err;
        return v;
    }

    /* 成功转换：ok=true，返回输出文本 */
    std::string ok_text(const std::string& text, const std::string& from, const std::string& to,
                        const std::string& extra = "") {
        j::Value v = convert(text, from, to, extra);
        EXPECT_TRUE(v.find("ok")->as_bool()) << "convert failed: " << v.dump();
        return v.find("text") ? v.find("text")->as_string() : "";
    }

    std::string bad_msg(const std::string& text, const std::string& from, const std::string& to) {
        j::Value v = convert(text, from, to);
        EXPECT_TRUE(v.find("ok") && !v.find("ok")->as_bool());
        return v.find("error") ? v.find("error")->as_string() : "";
    }

    bool has_warning(const j::Value& resp, const std::string& needle) {
        const j::Value* w = resp.find("warnings");
        if (!w) return false;
        for (const auto& item : w->items())
            if (item.as_string().find(needle) != std::string::npos) return true;
        return false;
    }

    box_runtime* rt_ = nullptr;
};

const char* kJson = R"({"name":"百宝箱","count":42,"ratio":0.5,"flag":true,"tags":["a","b"],"deep":{"x":null}})";

} // namespace

/* ---- YAML ---- */

TEST_F(JsonConvertTest, JsonToYamlBasic) {
    const std::string out = ok_text(kJson, "json", "yaml");
    EXPECT_NE(out.find("name: 百宝箱"), std::string::npos);
    EXPECT_NE(out.find("count: 42"), std::string::npos);
    EXPECT_NE(out.find("ratio: 0.5"), std::string::npos);
    EXPECT_NE(out.find("flag: true"), std::string::npos);
    EXPECT_NE(out.find("- a"), std::string::npos);
}

TEST_F(JsonConvertTest, YamlToJsonBasic) {
    const std::string yaml = "name: 百宝箱\ncount: 42\nnested:\n  x: 1\n  y:\n  - 2\n  - 3\n";
    const std::string out = ok_text(yaml, "yaml", "json");
    // 回读验证
    std::string perr;
    j::Value back = j::Value::parse(out, &perr);
    EXPECT_TRUE(perr.empty());
    ASSERT_TRUE(back.is_object());
    EXPECT_EQ(back.find("count")->as_number(), 42);
    EXPECT_EQ(back.find("nested")->find("y")->items().size(), 2u);
}

TEST_F(JsonConvertTest, YamlRoundTripNumbers) {
    // 整数/浮点在 JSON→YAML→JSON 往返后保持类型（spec：数字口径回归）
    const char* src = R"({"i":9223372036854775807,"f":0.1,"s":"123"})";
    const std::string y = ok_text(src, "json", "yaml");
    const std::string back = ok_text(y, "yaml", "json");
    j::Value v = j::Value::parse(back, nullptr);
    EXPECT_TRUE(v.find("i")->is_number());
    EXPECT_TRUE(v.find("f")->is_number());
    EXPECT_TRUE(v.find("s")->is_string()); // 字符串 "123" 不会被误推断成数字
}

TEST_F(JsonConvertTest, YamlParseError) {
    EXPECT_NE(bad_msg("a: [1, 2", "yaml", "json").find("YAML 解析失败"), std::string::npos);
}

/* ---- TOML ---- */

TEST_F(JsonConvertTest, JsonToTomlBasic) {
    const std::string out = ok_text(kJson, "json", "toml");
    EXPECT_NE(out.find("count = 42"), std::string::npos);
    EXPECT_NE(out.find("ratio = 0.5"), std::string::npos);
    EXPECT_NE(out.find("[deep]"), std::string::npos);
    EXPECT_NE(out.find("tags = ["), std::string::npos);
}

TEST_F(JsonConvertTest, JsonToTomlNullWarning) {
    j::Value v = convert(kJson, "json", "toml");
    EXPECT_TRUE(v.find("ok")->as_bool());
    EXPECT_TRUE(has_warning(v, "TOML 不支持 null"));
}

TEST_F(JsonConvertTest, JsonToTomlMixedArrayWarning) {
    j::Value v = convert(R"({"mix":[1,"a"]})", "json", "toml");
    EXPECT_TRUE(v.find("ok")->as_bool());
    EXPECT_TRUE(has_warning(v, "同类型"));
}

TEST_F(JsonConvertTest, TomlToJsonBasic) {
    const char* toml = "count = 42\nname = \"box\"\nnested = {x = 1}\narr = [1, 2, 3]\n";
    const std::string out = ok_text(toml, "toml", "json");
    std::string perr;
    j::Value v = j::Value::parse(out, &perr);
    EXPECT_TRUE(perr.empty());
    ASSERT_TRUE(v.is_object());
    EXPECT_EQ(v.find("count")->as_number(), 42);
    EXPECT_EQ(v.find("nested")->find("x")->as_number(), 1);
    EXPECT_EQ(v.find("arr")->items().size(), 3u);
}

TEST_F(JsonConvertTest, TomlTopLevelMustBeTable) {
    j::Value v = convert(R"([1,2,3])", "json", "toml");
    EXPECT_TRUE(v.find("ok") && !v.find("ok")->as_bool());
    EXPECT_NE(v.find("error")->as_string().find("顶层必须是表"), std::string::npos);
}

/* ---- XML ---- */

TEST_F(JsonConvertTest, JsonToXmlAttrsAndText) {
    const char* src = R"({"@id":"n1","#text":"hello","child":{"v":1}})";
    const std::string out = ok_text(src, "json", "xml", R"(,"xml_root":"item")");
    EXPECT_NE(out.find("<item id=\"n1\">"), std::string::npos);
    EXPECT_NE(out.find("hello"), std::string::npos);
    EXPECT_NE(out.find("<child>"), std::string::npos);
    EXPECT_NE(out.find("<v>1</v>"), std::string::npos);
}

TEST_F(JsonConvertTest, XmlToJsonAttrsAndArray) {
    const char* xml = "<root><a b=\"1\">x</a><a>y</a><z/></root>";
    const std::string out = ok_text(xml, "xml", "json");
    std::string perr;
    j::Value v = j::Value::parse(out, &perr);
    EXPECT_TRUE(perr.empty());
    const j::Value* root = v.find("root");
    ASSERT_NE(root, nullptr);
    const j::Value* a = root->find("a");
    ASSERT_NE(a, nullptr);
    EXPECT_EQ(a->items().size(), 2u); // 同名子元素 → 数组
    EXPECT_NE(a->items()[0].find("@b"), nullptr);
    EXPECT_EQ(a->items()[0].find("@b")->as_string(), "1");
    EXPECT_TRUE(root->find("z") && root->find("z")->is_null()); // 空元素 ↔ null
}

TEST_F(JsonConvertTest, XmlParseErrorHasOffset) {
    EXPECT_NE(bad_msg("<root><a></root>", "xml", "json").find("偏移"), std::string::npos);
}

/* ---- CSV ---- */

TEST_F(JsonConvertTest, JsonToCsvWithQuoting) {
    const char* src = R"([{"name":"a,1","n":2},{"name":"say \"hi\"","n":3}])";
    const std::string out = ok_text(src, "json", "csv", R"(,"csv_header":true)");
    EXPECT_NE(out.find("name,n"), std::string::npos);
    EXPECT_NE(out.find("\"a,1\""), std::string::npos);
    EXPECT_NE(out.find("\"say \"\"hi\"\"\""), std::string::npos);
}

TEST_F(JsonConvertTest, CsvToJsonHeader) {
    const char* csv = "name,n\nalpha,1\n\"b,eta\",2\n";
    const std::string out = ok_text(csv, "csv", "json");
    std::string perr;
    j::Value v = j::Value::parse(out, &perr);
    EXPECT_TRUE(perr.empty());
    ASSERT_TRUE(v.is_array());
    EXPECT_EQ(v.items().size(), 2u);
    EXPECT_EQ(v.items()[0].find("name")->as_string(), "alpha");
    EXPECT_EQ(v.items()[1].find("n")->as_number(), 2);       // 数字推断
    EXPECT_EQ(v.items()[1].find("name")->as_string(), "b,eta");
}

TEST_F(JsonConvertTest, CsvNestedCellWarns) {
    j::Value v = convert(R"([{"a":{"deep":1}}])", "json", "csv");
    EXPECT_TRUE(v.find("ok")->as_bool());
    EXPECT_TRUE(has_warning(v, "嵌套结构"));
}

TEST_F(JsonConvertTest, CsvTopLevelMustBeArray) {
    EXPECT_NE(bad_msg(R"({"a":1})", "json", "csv").find("顶层必须是数组"), std::string::npos);
}

/* ---- QueryString ---- */

TEST_F(JsonConvertTest, QueryStringRoundTrip) {
    const char* src = R"({"name":"百宝箱 box","n":3,"tags":["x","y"]})";
    const std::string qs = ok_text(src, "json", "querystring");
    EXPECT_NE(qs.find("tags=x&tags=y"), std::string::npos);
    const std::string back = ok_text(qs, "querystring", "json");
    j::Value v = j::Value::parse(back, nullptr);
    EXPECT_EQ(v.find("name")->as_string(), "百宝箱 box"); // '+' 解码为空格、百分号解码
    EXPECT_EQ(v.find("tags")->items().size(), 2u);
    EXPECT_EQ(v.find("n")->as_number(), 3);
}

TEST_F(JsonConvertTest, QueryStringNestedWarns) {
    j::Value v = convert(R"({"o":{"deep":1}})", "json", "querystring");
    EXPECT_TRUE(v.find("ok")->as_bool());
    EXPECT_TRUE(has_warning(v, "嵌套对象"));
}

/* ---- 方向与参数约束 ---- */

TEST_F(JsonConvertTest, SameDirectionRejected) {
    EXPECT_NE(bad_msg(R"({"a":1})", "json", "json").find("不能相同"), std::string::npos);
}

TEST_F(JsonConvertTest, FormatToFormatRejected) {
    EXPECT_NE(bad_msg("a: 1", "yaml", "toml").find("经 JSON 中转"), std::string::npos);
}

TEST_F(JsonConvertTest, UnknownFormatRejected) {
    EXPECT_NE(bad_msg(R"({"a":1})", "json", "ini").find("不支持的目标格式"), std::string::npos);
    EXPECT_NE(bad_msg(R"({"a":1})", "ini", "json").find("不支持的源格式"), std::string::npos);
}

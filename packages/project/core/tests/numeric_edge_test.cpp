// numeric_edge_test —— 8.1 高优缺陷回归：C ABI 边界内的数字解析与数值输出不得抛异常 / 死循环 / 产生非法 JSON
// 覆盖：cidr 超长前缀、url 超长端口、cron 超大步长、color / timestamp 超长数字、json NaN / inf 输出
#include "box/box.h"
#include "support/json.hpp"

#include <gtest/gtest.h>
#include <limits>
#include <string>

namespace j = box::json;

namespace {

class NumericEdgeTest : public ::testing::Test {
protected:
    void SetUp() override {
        rt_ = box_runtime_create();
        ASSERT_NE(rt_, nullptr);
    }
    void TearDown() override { box_runtime_destroy(rt_); }

    /* 调模块：返回响应（ok 可为 true / false）；模块崩出异常时 box_invoke 返回 null */
    j::Value invoke(const char* module, const char* request) {
        char* r = box_invoke(rt_, module, request);
        EXPECT_NE(r, nullptr) << (r ? "" : box_last_error(rt_));
        if (!r) return j::Value();
        std::string err;
        j::Value v = j::Value::parse(r, &err);
        box_free(r);
        EXPECT_TRUE(err.empty()) << "bad json: " << err;
        return v;
    }

    box_runtime* rt_ = nullptr;
};

const char* k_huge_digits = "99999999999999999999999999999999999999999999999999999999999999999999";

} // namespace

TEST_F(NumericEdgeTest, CidrHugePrefixIsRejectedNotThrown) {
    j::Value v = invoke("network.ip", R"({"op":"cidr","cidr":"10.0.0.0/99999999999999999999"})");
    ASSERT_TRUE(v.find("ok") && !v.find("ok")->as_bool());
    EXPECT_NE(v.find("error")->as_string().find("prefix"), std::string::npos);
}

TEST_F(NumericEdgeTest, UrlHugePortIsRejectedNotThrown) {
    j::Value v = invoke("network.url",
                        R"({"text":"http://example.com:99999999999999999999/"})");
    ASSERT_TRUE(v.find("ok") && !v.find("ok")->as_bool());
    EXPECT_NE(v.find("error")->as_string().find("端口"), std::string::npos);
}

TEST_F(NumericEdgeTest, CronHugeStepTerminates) {
    // 旧实现：int v += 2147483647 回绕为负数后永远 <= 59 → 死循环
    j::Value v = invoke("devtools.cron",
                        R"({"expr":"1-59/2147483647 * * * *","count":2,"ts":1730000000})");
    ASSERT_TRUE(v.find("ok") && v.find("ok")->as_bool()) << v.dump();
    // 只命中每小时的第 1 分钟：1730000000 = 2024-10-27T03:33:20Z → 下一个 xx:01 是 04:01
    EXPECT_EQ(v.find("next")->items()[0].find("iso")->as_string(), "2024-10-27T04:01:00Z");

    // 超出 64 位的步长按非法处理
    j::Value bad = invoke("devtools.cron",
                          R"({"expr":"*/99999999999999999999 * * * *","count":1})");
    ASSERT_TRUE(bad.find("ok") && !bad.find("ok")->as_bool());
    EXPECT_NE(bad.find("error")->as_string().find("步长"), std::string::npos);
}

TEST_F(NumericEdgeTest, ColorHugeNumberIsRejectedNotThrown) {
    const std::string req = std::string("{\"input\":\"rgb(") + k_huge_digits + ",0,0)\"}";
    j::Value v = invoke("calc.color", req.c_str());
    ASSERT_TRUE(v.find("ok") && !v.find("ok")->as_bool());
    EXPECT_NE(v.find("error")->as_string().find("无法解析"), std::string::npos);
}

TEST_F(NumericEdgeTest, TimestampHugeNumberIsReportedNotThrown) {
    std::string req = std::string("{\"text\":\"") + k_huge_digits + "\"}";
    j::Value v = invoke("devtools.timestamp", req.c_str());
    ASSERT_TRUE(v.find("ok") && !v.find("ok")->as_bool()) << v.dump();
    EXPECT_NE(v.find("error")->as_string().find("无法解析"), std::string::npos);

    // ts 入参超出 int64 同样要拦住，不能强转后给出 292278994 年这种结果
    j::Value t = invoke("devtools.timestamp", R"({"ts":1e300})");
    ASSERT_TRUE(t.find("ok") && !t.find("ok")->as_bool()) << t.dump();
    EXPECT_NE(t.find("error")->as_string().find("范围"), std::string::npos);
}

TEST_F(NumericEdgeTest, JsonDumpNonFiniteNumbersAsNull) {
    // NaN / inf 不是合法 JSON：按 JSON.stringify 口径输出 null，而不是 "nan" / "inf"
    j::Value arr = j::Value::array();
    arr.push(j::Value(std::numeric_limits<double>::quiet_NaN()));
    arr.push(j::Value(std::numeric_limits<double>::infinity()));
    arr.push(j::Value(-std::numeric_limits<double>::infinity()));
    arr.push(j::Value(1.5));
    EXPECT_EQ(arr.dump(), "[null,null,null,1.5]");

    // 超出 int64 但有限的整数仍按浮点输出（不触发越界转换）
    j::Value big = j::Value(1e300);
    EXPECT_EQ(big.dump().find("inf"), std::string::npos);
    EXPECT_EQ(big.dump().find("nan"), std::string::npos);
}

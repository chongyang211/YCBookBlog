// network_ip_test —— DEV-10 network.ip 三操作（info/cidr/convert）
// 期望值由 python3 ipaddress 实算核对（CIDR/主机数/IPv6 规范形）。
#include "box/box.h"
#include "support/json.hpp"

#include <gtest/gtest.h>
#include <string>

namespace j = box::json;

namespace {

class NetworkIpTest : public ::testing::Test {
protected:
    box_runtime* rt_ = nullptr;

    void SetUp() override {
        rt_ = box_runtime_create();
        ASSERT_NE(rt_, nullptr);
    }
    void TearDown() override { box_runtime_destroy(rt_); }

    j::Value run(const std::string& request) {
        char* r = box_invoke(rt_, "network.ip", request.c_str());
        EXPECT_NE(r, nullptr) << (r ? "" : box_last_error(rt_));
        if (!r) return j::Value();
        std::string err;
        j::Value v = j::Value::parse(r, &err);
        box_free(r);
        EXPECT_TRUE(err.empty()) << "bad json: " << err;
        return v;
    }

    j::Value run_ok(const std::string& request) {
        j::Value v = run(request);
        EXPECT_TRUE(v.find("ok") && v.find("ok")->as_bool())
            << "network.ip failure: " << (v.find("error") ? v.find("error")->as_string() : "");
        return v;
    }

    std::string run_bad(const std::string& request) {
        j::Value v = run(request);
        EXPECT_TRUE(v.find("ok") && !v.find("ok")->as_bool());
        return v.find("error") ? v.find("error")->as_string() : "";
    }
};

/* ---- info ---- */

TEST_F(NetworkIpTest, InfoIpv4Types) {
    struct Case {
        const char* ip;
        const char* type;
    };
    const Case cases[] = {
        {"8.8.8.8", "public"},      {"192.168.1.1", "private"},  {"10.0.0.5", "private"},
        {"172.16.0.1", "private"},  {"172.31.255.255", "private"}, {"127.0.0.1", "loopback"},
        {"169.254.9.9", "linklocal"}, {"224.0.0.1", "multicast"}, {"240.0.0.1", "reserved"},
        {"0.1.2.3", "reserved"},    {"100.64.1.1", "reserved"},  {"203.0.113.5", "reserved"},
    };
    for (const auto& c : cases) {
        const j::Value v = run_ok(std::string(R"({"op":"info","ip":")") + c.ip + R"("})");
        EXPECT_EQ(v.find("type")->as_string(), c.type) << c.ip;
        EXPECT_EQ(int(v.find("version")->as_number()), 4) << c.ip;
        EXPECT_EQ(v.find("canonical")->as_string(), std::string(c.ip)) << c.ip;
    }
}

TEST_F(NetworkIpTest, InfoIpv4Invalid) {
    EXPECT_NE(run_bad(R"({"op":"info","ip":"256.1.1.1"})").find("合法"), std::string::npos);
    EXPECT_NE(run_bad(R"({"op":"info","ip":"1.2.3"})").find("合法"), std::string::npos);
    EXPECT_NE(run_bad(R"({"op":"info","ip":"01.2.3.4"})").find("合法"), std::string::npos); // 前导零
    EXPECT_NE(run_bad(R"({"op":"info","ip":"a.b.c.d"})").find("合法"), std::string::npos);
}

TEST_F(NetworkIpTest, InfoIpv6TypesAndCanonical) {
    struct Case {
        const char* in;
        const char* canonical;
        const char* type;
    };
    const Case cases[] = {
        {"::", "::", "unspecified"},
        {"::1", "::1", "loopback"},
        {"fe80::1", "fe80::1", "linklocal"},
        {"fd00::1", "fd00::1", "private"},
        {"ff02::1", "ff02::1", "multicast"},
        {"2001:db8::1", "2001:db8::1", "reserved"},
        {"2606:4700::1111", "2606:4700::1111", "public"},
        {"::ffff:1.2.3.4", "::ffff:102:304", "v4mapped"},
        // 0000::/8 保留段（RFC 4291，python ipaddress 同口径），v4mapped 特判豁免
        {"1::", "1::", "reserved"},
        {"2001:0DB8:0000:0000:0000:FF00:0042:8329", "2001:db8::ff00:42:8329", "reserved"},
        {"1:2:3:4:5:6:7:8", "1:2:3:4:5:6:7:8", "reserved"},
    };
    for (const auto& c : cases) {
        const j::Value v = run_ok(std::string(R"({"op":"info","ip":")") + c.in + R"("})");
        EXPECT_EQ(int(v.find("version")->as_number()), 6) << c.in;
        EXPECT_EQ(v.find("canonical")->as_string(), c.canonical) << c.in;
        EXPECT_EQ(v.find("type")->as_string(), c.type) << c.in;
    }
    // 大小写不敏感 + 前导零组内合法
    const j::Value v = run_ok(R"({"op":"info","ip":"2001:0db8:85a3:0000:0000:8a2e:0370:7334"})");
    EXPECT_EQ(v.find("canonical")->as_string(), "2001:db8:85a3::8a2e:370:7334");
}

TEST_F(NetworkIpTest, InfoIpv6Invalid) {
    EXPECT_NE(run_bad(R"({"op":"info","ip":"1::2::3"})").find("合法"), std::string::npos); // :: 两次
    EXPECT_NE(run_bad(R"({"op":"info","ip":"1:2:3:4:5:6:7:8:9"})").find("合法"), std::string::npos);
    EXPECT_NE(run_bad(R"({"op":"info","ip":":1:2"})").find("合法"), std::string::npos);
}

/* ---- cidr ---- */

TEST_F(NetworkIpTest, CidrIpv4Slash26) {
    const j::Value v = run_ok(R"({"op":"cidr","cidr":"192.168.1.130/26"})");
    EXPECT_EQ(v.find("network")->as_string(), "192.168.1.128");
    EXPECT_EQ(v.find("broadcast")->as_string(), "192.168.1.191");
    EXPECT_EQ(v.find("mask")->as_string(), "255.255.255.192");
    EXPECT_EQ(v.find("first")->as_string(), "192.168.1.129");
    EXPECT_EQ(v.find("last")->as_string(), "192.168.1.190");
    EXPECT_EQ(v.find("count")->as_number(), 62);
}

TEST_F(NetworkIpTest, CidrIpv4Boundaries) {
    const j::Value v8 = run_ok(R"({"op":"cidr","cidr":"10.0.0.0/8"})");
    EXPECT_EQ(v8.find("first")->as_string(), "10.0.0.1");
    EXPECT_EQ(v8.find("last")->as_string(), "10.255.255.254");
    EXPECT_EQ(v8.find("count")->as_number(), 16777214);
    const j::Value v0 = run_ok(R"({"op":"cidr","cidr":"0.0.0.0/0"})");
    EXPECT_EQ(v0.find("count")->as_number(), 4294967296.0);
    EXPECT_EQ(v0.find("first")->as_string(), "0.0.0.0");
    EXPECT_EQ(v0.find("last")->as_string(), "255.255.255.255");
    const j::Value v31 = run_ok(R"({"op":"cidr","cidr":"1.2.3.4/31"})");
    EXPECT_EQ(v31.find("first")->as_string(), "1.2.3.4");
    EXPECT_EQ(v31.find("last")->as_string(), "1.2.3.5");
    EXPECT_EQ(v31.find("count")->as_number(), 2);
    const j::Value v32 = run_ok(R"({"op":"cidr","cidr":"1.2.3.4/32"})");
    EXPECT_EQ(v32.find("count")->as_number(), 1);
}

TEST_F(NetworkIpTest, CidrIpv6AndErrors) {
    const j::Value v = run_ok(R"({"op":"cidr","cidr":"fe80::/64"})");
    EXPECT_EQ(int(v.find("version")->as_number()), 6);
    EXPECT_EQ(v.find("network")->as_string(), "fe80::");
    EXPECT_EQ(v.find("count_str")->as_string(), "2^64");
    EXPECT_NE(run_bad(R"({"op":"cidr","cidr":"1.2.3.4/33"})").find("prefix"), std::string::npos);
    EXPECT_NE(run_bad(R"({"op":"cidr","cidr":"1.2.3.4"})").find("/prefix"), std::string::npos);
    EXPECT_NE(run_bad(R"({"op":"cidr","cidr":"abc/24"})").find("合法"), std::string::npos);
}

/* ---- convert ---- */

TEST_F(NetworkIpTest, ConvertRoundtrip) {
    const j::Value v = run_ok(R"({"op":"convert","ip":"192.168.1.1"})");
    EXPECT_EQ(v.find("int")->as_number(), 3232235777.0);
    const j::Value hex = run_ok(R"({"op":"convert","ip":"255.255.255.255","to":"hex"})");
    EXPECT_EQ(hex.find("hex")->as_string(), "0xffffffff");
    // 整数 → IP（反向）
    const j::Value back = run_ok(R"({"op":"convert","ip":3232235777})");
    EXPECT_EQ(back.find("ip")->as_string(), "192.168.1.1");
    // IPv6 只给 hex
    const j::Value v6 = run_ok(R"({"op":"convert","ip":"::1","to":"hex"})");
    EXPECT_EQ(v6.find("hex")->as_string(), "0x00000000000000000000000000000001");
    EXPECT_NE(run_bad(R"({"op":"convert","ip":"::1","to":"int"})").find("hex"), std::string::npos);
    EXPECT_NE(run_bad(R"({"op":"convert","ip":4294967296.0})").find("4294967295"), std::string::npos);
}

TEST_F(NetworkIpTest, OpUnknownRejected) {
    EXPECT_NE(run_bad(R"({"op":"xxx","ip":"1.2.3.4"})").find("不支持的操作"), std::string::npos);
    EXPECT_NE(run_bad(R"({"op":"info"})").find("ip"), std::string::npos);
}

} // namespace

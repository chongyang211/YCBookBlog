// qrcode_v2_test —— DEV-9 二维码模板拼装（op=template）与识别解析（op=parse）、version 指定
// 转义规则：WiFi/MeCARD 值 \ ; , : " 前加 \；vCard 值换行→\n、;→\;、,→\,
// 期望值由 python3 按同一转义规则实算核对。
#include "box/box.h"
#include "support/json.hpp"

#include <gtest/gtest.h>
#include <string>

namespace j = box::json;

namespace {

class QrcodeV2Test : public ::testing::Test {
protected:
    box_runtime* rt_ = nullptr;

    void SetUp() override {
        rt_ = box_runtime_create();
        ASSERT_NE(rt_, nullptr);
    }
    void TearDown() override { box_runtime_destroy(rt_); }

    j::Value run(const std::string& request) {
        char* r = box_invoke(rt_, "devtools.qrcode", request.c_str());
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
            << "qrcode failure: " << (v.find("error") ? v.find("error")->as_string() : "");
        return v;
    }

    std::string run_bad(const std::string& request) {
        j::Value v = run(request);
        EXPECT_TRUE(v.find("ok") && !v.find("ok")->as_bool());
        return v.find("error") ? v.find("error")->as_string() : "";
    }
};

TEST_F(QrcodeV2Test, TemplateWifiEscapeAllSpecialChars) {
    // ssid 含全部 5 个需转义字符：\ ; , : "（\ 自身也要转义，故 a\; 输出为 a\\\;）
    const j::Value v = run_ok(
        R"json({"op":"template","type":"wifi","fields":{"ssid":"a\\;b,c:d\"e\\","password":"p1"}})json");
    EXPECT_EQ(v.find("text")->as_string(), "WIFI:T:WPA;S:a\\\\\\;b\\,c\\:d\\\"e\\\\;P:p1;;");
}

TEST_F(QrcodeV2Test, TemplateWifiFullAndHidden) {
    const j::Value v = run_ok(
        R"json({"op":"template","type":"wifi","fields":{"ssid":"MyHome","password":"p@ss","encryption":"WPA","hidden":true}})json");
    EXPECT_EQ(v.find("text")->as_string(), "WIFI:T:WPA;S:MyHome;P:p@ss;H:true;;");
}

TEST_F(QrcodeV2Test, TemplateWifiNopassOmitsPassword) {
    const j::Value v = run_ok(
        R"json({"op":"template","type":"wifi","fields":{"ssid":"open-net","encryption":"nopass"}})json");
    EXPECT_EQ(v.find("text")->as_string(), "WIFI:T:nopass;S:open-net;;");
    EXPECT_EQ(v.find("payload_type")->as_string(), "wifi");
}

TEST_F(QrcodeV2Test, TemplateVcardEscapeAndFieldOrder) {
    // note 含换行、org 含逗号分号 → 转义
    const j::Value v = run_ok(
        R"json({"op":"template","type":"vcard","fields":{"full_name":"张三","org":"A,B;C","phone":"+8613800000000","note":"line1\nline2"}})json");
    const std::string& t = v.find("text")->as_string();
    EXPECT_NE(t.find("BEGIN:VCARD\nVERSION:3.0\nFN:张三\nN:张三;;;"), std::string::npos);
    EXPECT_NE(t.find("\nORG:A\\,B\\;C"), std::string::npos);
    EXPECT_NE(t.find("\nTEL;TYPE=CELL:+8613800000000"), std::string::npos);
    EXPECT_NE(t.find("\nNOTE:line1\\nline2"), std::string::npos);
    EXPECT_NE(t.find("\nEND:VCARD"), std::string::npos);
}

TEST_F(QrcodeV2Test, TemplateMecard) {
    const j::Value v = run_ok(
        R"json({"op":"template","type":"mecard","fields":{"name":"Tom;Lee","phone":"13800000000","memo":"hi:there"}})json");
    EXPECT_EQ(v.find("text")->as_string(),
              "MECARD:N:Tom\\;Lee;TEL:13800000000;NOTE:hi\\:there;;");
}

TEST_F(QrcodeV2Test, TemplateMailtoPercentEncodesQuery) {
    const j::Value v = run_ok(
        R"json({"op":"template","type":"mailto","fields":{"email":"a@b.com","subject":"你好","body":"hi you&me"}})json");
    // 你好 = E4 BD A0 E5 A5 BD（UTF-8 percent 编码）；& 必须编码否则破坏 query 结构
    EXPECT_EQ(v.find("text")->as_string(),
              "mailto:a@b.com?subject=%E4%BD%A0%E5%A5%BD&body=hi%20you%26me");
}

TEST_F(QrcodeV2Test, TemplateSmsTelGeoUrl) {
    EXPECT_EQ(run_ok(R"({"op":"template","type":"sms","fields":{"phone":"10086","message":"余额"}})")
                  .find("text")->as_string(),
              "SMSTO:10086:余额");
    EXPECT_EQ(run_ok(R"({"op":"template","type":"tel","fields":{"phone":"10086"}})")
                  .find("text")->as_string(),
              "tel:10086");
    EXPECT_EQ(run_ok(R"({"op":"template","type":"geo","fields":{"lat":39.9,"lng":116.4}})")
                  .find("text")->as_string(),
              "geo:39.9,116.4");
    EXPECT_EQ(run_ok(R"({"op":"template","type":"url","fields":{"url":"https://example.com"}})")
                  .find("text")->as_string(),
              "https://example.com");
}

TEST_F(QrcodeV2Test, TemplateMissingRequiredFieldErrors) {
    EXPECT_NE(run_bad(R"({"op":"template","type":"wifi","fields":{}})").find("ssid"),
              std::string::npos);
    EXPECT_NE(run_bad(R"({"op":"template","type":"vcard","fields":{}})").find("full_name"),
              std::string::npos);
    EXPECT_NE(run_bad(R"({"op":"template","type":"text","fields":{}})").find("text"),
              std::string::npos);
    EXPECT_NE(run_bad(R"({"op":"template","type":"wifi","fields":{"ssid":"x","encryption":"XYZ"}})")
                  .find("encryption"),
              std::string::npos);
    EXPECT_NE(run_bad(R"({"op":"template","type":"calendar","fields":{}})")
                  .find("不支持的模板类型"),
              std::string::npos);
    EXPECT_NE(run_bad(R"({"op":"template","type":"wifi"})").find("fields"), std::string::npos);
}

/* ---- op=parse：与 template 往返 ---- */

TEST_F(QrcodeV2Test, ParseWifiRoundtrip) {
    const j::Value v = run(
        R"json({"op":"parse","text":"WIFI:T:WPA;S:a\\;b\\,c\\:d\\\"e\\\\;P:p1;H:true;;"})json");
    ASSERT_TRUE(v.find("ok") && v.find("ok")->as_bool());
    EXPECT_EQ(v.find("kind")->as_string(), "wifi");
    EXPECT_EQ(v.find("label")->as_string(), "WiFi 网络");
    const j::Value* f = v.find("fields");
    ASSERT_NE(f, nullptr);
    EXPECT_EQ(f->find("ssid")->as_string(), "a;b,c:d\"e\\");
    EXPECT_EQ(f->find("password")->as_string(), "p1");
    EXPECT_TRUE(f->find("hidden")->as_bool());
    EXPECT_EQ(f->find("encryption")->as_string(), "WPA");
}

TEST_F(QrcodeV2Test, ParseVcardFields) {
    const j::Value v = run(
        R"({"op":"parse","text":"BEGIN:VCARD\nVERSION:3.0\nFN:张三\nORG:Acme\nTEL:13800000000\nEMAIL:a@b.com\nEND:VCARD"})");
    ASSERT_TRUE(v.find("ok") && v.find("ok")->as_bool());
    EXPECT_EQ(v.find("kind")->as_string(), "vcard");
    const j::Value* f = v.find("fields");
    ASSERT_NE(f, nullptr);
    EXPECT_EQ(f->find("full_name")->as_string(), "张三");
    EXPECT_EQ(f->find("org")->as_string(), "Acme");
    EXPECT_EQ(f->find("phone")->as_string(), "13800000000");
    EXPECT_EQ(f->find("email")->as_string(), "a@b.com");
}

TEST_F(QrcodeV2Test, ParseMecardSmsMailtoTelGeoUrlText) {
    const j::Value me = run(R"({"op":"parse","text":"MECARD:N:Tom;TEL:13800000000;;"})");
    EXPECT_EQ(me.find("kind")->as_string(), "mecard");
    EXPECT_EQ(me.find("fields")->find("name")->as_string(), "Tom");
    EXPECT_EQ(me.find("fields")->find("phone")->as_string(), "13800000000");

    const j::Value sms = run(R"({"op":"parse","text":"SMSTO:10086:余额查询"})");
    EXPECT_EQ(sms.find("kind")->as_string(), "sms");
    EXPECT_EQ(sms.find("fields")->find("phone")->as_string(), "10086");
    EXPECT_EQ(sms.find("fields")->find("message")->as_string(), "余额查询");

    const j::Value mail = run(
        R"({"op":"parse","text":"mailto:a@b.com?subject=%E4%BD%A0%E5%A5%BD&body=hi"})");
    EXPECT_EQ(mail.find("kind")->as_string(), "mailto");
    EXPECT_EQ(mail.find("fields")->find("email")->as_string(), "a@b.com");
    EXPECT_EQ(mail.find("fields")->find("subject")->as_string(), "你好");
    EXPECT_EQ(mail.find("fields")->find("body")->as_string(), "hi");

    EXPECT_EQ(run(R"({"op":"parse","text":"tel:10086"})").find("kind")->as_string(), "tel");
    const j::Value geo = run(R"({"op":"parse","text":"geo:39.9,116.4"})");
    EXPECT_EQ(geo.find("fields")->find("lat")->as_string(), "39.9");
    EXPECT_EQ(geo.find("fields")->find("lng")->as_string(), "116.4");
    EXPECT_EQ(run(R"({"op":"parse","text":"https://example.com/x"})").find("kind")->as_string(),
              "url");
    const j::Value txt = run(R"({"op":"parse","text":"普通文本内容"})");
    EXPECT_EQ(txt.find("kind")->as_string(), "text");
    EXPECT_EQ(txt.find("fields")->find("text")->as_string(), "普通文本内容");
}

/* ---- gen：version 指定 ---- */

TEST_F(QrcodeV2Test, GenVersionSpecified) {
    const j::Value v1 = run_ok(R"({"text":"hello","ecc":"M","version":1})");
    EXPECT_EQ(int(v1.find("version")->as_number()), 1);
    EXPECT_EQ(v1.find("size")->as_number(), 21); // v1 恒 21x21
    const j::Value v3 =
        run_ok(R"({"text":"hello","ecc":"M","version":3})");
    EXPECT_EQ(int(v3.find("version")->as_number()), 3);
    EXPECT_EQ(int(v3.find("size")->as_number()), 29); // v3 恒 29x29
    // 默认（缺省 version=auto）回归：与 modules_test 既有用例互不干扰
    const j::Value auto1 = run_ok(R"({"text":"hello","ecc":"M"})");
    EXPECT_TRUE(auto1.find("version")->as_number() >= 1);
}

TEST_F(QrcodeV2Test, GenVersionOutOfRange) {
    EXPECT_NE(run_bad(R"({"text":"hello","version":41})").find("version"), std::string::npos);
    EXPECT_NE(run_bad(R"({"text":"hello","version":-1})").find("version"), std::string::npos);
}

TEST_F(QrcodeV2Test, GenVersionTooSmallFits) {
    // 长文本指定 v1 放不下 → 明确报错（版本号出现在错误信息中）
    EXPECT_NE(run_bad(R"({"text":"aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa","ecc":"M","version":1})")
                  .find("v1"),
              std::string::npos);
}

TEST_F(QrcodeV2Test, OpUnknownRejected) {
    EXPECT_NE(run_bad(R"({"op":"xxx","text":"hello"})").find("不支持的操作"), std::string::npos);
    EXPECT_NE(run_bad(R"({"op":"parse"})").find("text"), std::string::npos);
}

} // namespace

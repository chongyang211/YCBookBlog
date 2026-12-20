// media_fixtures_test —— 黄金夹具回归（DEV-22）
// 夹具与期望清单：packages/project/fixtures/media/manifest.json
// 口径：正向夹具逐项断言 manifest.expect 字段；负向夹具断言 ok=false 且有中文报错。
#include "box/box.h"
#include "support/json.hpp"

#include <gtest/gtest.h>
#include <cstdint>
#include <fstream>
#include <iostream>
#include <string>
#include <vector>

#ifndef BOX_MEDIA_FIXTURE_DIR
#define BOX_MEDIA_FIXTURE_DIR "../fixtures/media"
#endif

namespace j = box::json;

namespace {

std::string read_file(const std::string& path) {
    std::ifstream f(path, std::ios::binary);
    if (!f) return {};
    std::ostringstream ss;
    ss << f.rdbuf();
    return ss.str();
}

std::string b64(const std::string& bytes) {
    static const char* tab = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    std::string out;
    for (size_t i = 0; i < bytes.size(); i += 3) {
        const uint32_t v = uint32_t(uint8_t(bytes[i])) << 16 |
                           (i + 1 < bytes.size() ? uint32_t(uint8_t(bytes[i + 1])) << 8 : 0) |
                           (i + 2 < bytes.size() ? uint32_t(uint8_t(bytes[i + 2])) : 0);
        out += tab[(v >> 18) & 63];
        out += tab[(v >> 12) & 63];
        out += i + 1 < bytes.size() ? tab[(v >> 6) & 63] : '=';
        out += i + 2 < bytes.size() ? tab[v & 63] : '=';
    }
    return out;
}

class MediaFixturesTest : public ::testing::Test {
protected:
    void SetUp() override {
        rt_ = box_runtime_create();
        ASSERT_NE(rt_, nullptr);
    }
    void TearDown() override { box_runtime_destroy(rt_); }

    // 返回 inspect 的原始 JSON 文本（调用方负责 box_free 由本函数内部处理）
    std::string inspect_raw(const std::string& bytes) {
        const std::string req = R"({"b64":")" + b64(bytes) + R"("})";
        char* r = box_invoke(rt_, "media.image.inspect", req.c_str());
        EXPECT_NE(r, nullptr) << "box_invoke 失败: " << box_last_error(rt_);
        if (!r) return {};
        std::string s(r);
        box_free(r);
        return s;
    }

    j::Value inspect(const std::string& bytes) {
        const std::string raw = inspect_raw(bytes);
        std::string err;
        j::Value v = j::Value::parse(raw, &err);
        EXPECT_TRUE(err.empty()) << "bad json: " << err;
        return v;
    }

    box_runtime* rt_ = nullptr;
};

// manifest 逐项断言（主用例）
TEST_F(MediaFixturesTest, ManifestDrivenRegression) {
    const std::string manifest_text = read_file(BOX_MEDIA_FIXTURE_DIR "/manifest.json");
    ASSERT_FALSE(manifest_text.empty()) << "读不到 manifest.json（" BOX_MEDIA_FIXTURE_DIR "）";
    std::string err;
    j::Value manifest = j::Value::parse(manifest_text, &err);
    ASSERT_TRUE(err.empty()) << "manifest.json 解析失败: " << err;
    const j::Value* list = manifest.find("fixtures");
    ASSERT_NE(list, nullptr);
    ASSERT_GT(list->items().size(), 0u);

    for (const auto& item : list->items()) {
        const std::string file = item.find("file") ? item.find("file")->as_string() : "";
        ASSERT_FALSE(file.empty());
        const std::string bytes = read_file(BOX_MEDIA_FIXTURE_DIR "/" + file);
        SCOPED_TRACE(file);
        ASSERT_FALSE(bytes.empty()) << "夹具文件缺失";
        if (item.find("bytes")) {
            ASSERT_EQ(bytes.size(), size_t(item.find("bytes")->as_number())) << "字节数与 manifest 不符";
        }
        const j::Value* expect = item.find("expect");
        if (!expect) continue; // 无期望字段（如仅登记 sha256）则跳过
        const j::Value v = inspect(bytes);
        const bool negative = item.find("negative") && item.find("negative")->as_bool();
        if (negative) {
            ASSERT_TRUE(v.find("ok") && !v.find("ok")->as_bool()) << "负向夹具应解析失败";
            ASSERT_TRUE(v.find("error") && !v.find("error")->as_string().empty()) << "负向夹具应有中文报错";
            continue;
        }
        ASSERT_TRUE(v.find("ok") && v.find("ok")->as_bool()) << "正向夹具应解析成功";
        for (const auto& kv : expect->members()) {
            const j::Value* got = v.find(kv.first);
            ASSERT_NE(got, nullptr) << "缺少字段: " << kv.first;
            if (kv.second.is_bool()) {
                EXPECT_EQ(got->as_bool(), kv.second.as_bool()) << kv.first;
            } else if (kv.second.is_number()) {
                EXPECT_DOUBLE_EQ(got->as_number(), kv.second.as_number()) << kv.first;
            } else {
                EXPECT_EQ(got->as_string(), kv.second.as_string()) << kv.first;
            }
        }
    }
}

// 一次性 dump：打印每个夹具的 inspect 输出，用于回填 manifest 期望值（保留便于夹具演进时复核）
TEST_F(MediaFixturesTest, DumpInspectOutputForBaseline) {
    const std::string manifest_text = read_file(BOX_MEDIA_FIXTURE_DIR "/manifest.json");
    ASSERT_FALSE(manifest_text.empty());
    std::string err;
    j::Value manifest = j::Value::parse(manifest_text, &err);
    ASSERT_TRUE(err.empty());
    const j::Value* list = manifest.find("fixtures");
    ASSERT_NE(list, nullptr);
    for (const auto& item : list->items()) {
        const std::string file = item.find("file") ? item.find("file")->as_string() : "";
        const std::string bytes = read_file(BOX_MEDIA_FIXTURE_DIR "/" + file);
        if (bytes.empty()) continue;
        std::cout << "[dump] " << file << " -> " << inspect_raw(bytes) << std::endl;
    }
}

} // namespace

// media_inspect_test —— media.image.inspect 头部解析测试（手工构造最小头部夹具）
#include "box/box.h"
#include "support/json.hpp"

#include <gtest/gtest.h>
#include <cstdint>
#include <string>
#include <vector>

namespace j = box::json;

namespace {

class MediaInspectTest : public ::testing::Test {
protected:
    void SetUp() override {
        rt_ = box_runtime_create();
        ASSERT_NE(rt_, nullptr);
    }
    void TearDown() override { box_runtime_destroy(rt_); }

    j::Value inspect(const std::string& bytes) {
        char* r = box_invoke(rt_, "media.image.inspect", b64_req(bytes).c_str());
        EXPECT_NE(r, nullptr) << (r ? "" : box_last_error(rt_));
        if (!r) return j::Value();
        std::string err;
        j::Value v = j::Value::parse(r, &err);
        box_free(r);
        EXPECT_TRUE(err.empty()) << "bad json: " << err;
        return v;
    }

    std::string invoke_bad(const std::string& bytes) {
        char* r = box_invoke(rt_, "media.image.inspect", b64_req(bytes).c_str());
        EXPECT_NE(r, nullptr);
        if (!r) return "";
        std::string err;
        j::Value v = j::Value::parse(r, &err);
        box_free(r);
        EXPECT_TRUE(v.find("ok") && !v.find("ok")->as_bool());
        return v.find("error") ? v.find("error")->as_string() : "";
    }

    static std::string b64_req(const std::string& bytes) {
        static const char* tab = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
        std::string b64;
        for (size_t i = 0; i < bytes.size(); i += 3) {
            const uint32_t v = uint32_t(uint8_t(bytes[i])) << 16 |
                               (i + 1 < bytes.size() ? uint32_t(uint8_t(bytes[i + 1])) << 8 : 0) |
                               (i + 2 < bytes.size() ? uint32_t(uint8_t(bytes[i + 2])) : 0);
            b64 += tab[(v >> 18) & 63];
            b64 += tab[(v >> 12) & 63];
            b64 += i + 1 < bytes.size() ? tab[(v >> 6) & 63] : '=';
            b64 += i + 2 < bytes.size() ? tab[v & 63] : '=';
        }
        return R"({"b64":")" + b64 + R"("})";
    }

    box_runtime* rt_ = nullptr;
};

void push16le(std::vector<uint8_t>& v, uint16_t x) {
    v.push_back(uint8_t(x & 0xFF));
    v.push_back(uint8_t(x >> 8));
}
void push32le(std::vector<uint8_t>& v, uint32_t x) {
    for (int k = 0; k < 4; k++) v.push_back(uint8_t((x >> (8 * k)) & 0xFF));
}
void push16be(std::vector<uint8_t>& v, uint16_t x) {
    v.push_back(uint8_t(x >> 8));
    v.push_back(uint8_t(x & 0xFF));
}
void push32be(std::vector<uint8_t>& v, uint32_t x) {
    for (int k = 3; k >= 0; k--) v.push_back(uint8_t((x >> (8 * k)) & 0xFF));
}

std::string to_str(const std::vector<uint8_t>& v) {
    return std::string(v.begin(), v.end());
}

/* PNG：签名 + IHDR(3x2, 8bit, RGBA) + tRNS */
std::string png_fixture() {
    std::vector<uint8_t> v = {0x89, 'P', 'N', 'G', 0x0D, 0x0A, 0x1A, 0x0A};
    push32be(v, 13);
    for (char c : std::string("IHDR")) v.push_back(uint8_t(c));
    push32be(v, 3);
    push32be(v, 2);
    v.push_back(8);  // 位深
    v.push_back(6);  // colorType RGBA
    v.push_back(0);
    v.push_back(0);
    v.push_back(0);
    push32be(v, 0); // CRC（解析器不校验）
    push32be(v, 1);
    for (char c : std::string("tRNS")) v.push_back(uint8_t(c));
    v.push_back(0);
    push32be(v, 0);
    return to_str(v);
}

/* GIF89a：逻辑屏 5x4、GCT、GCE 透明、两帧描述符 */
std::string gif_fixture() {
    std::vector<uint8_t> v;
    for (char c : std::string("GIF89a")) v.push_back(uint8_t(c));
    push16le(v, 5);
    push16le(v, 4);
    v.push_back(0x80); // GCT 标志 + 2 色（3×2^1 = 6 字节）
    v.push_back(0);    // 背景色
    v.push_back(0);    // 宽高比
    v.insert(v.end(), {0, 0, 0, 0xFF, 0xFF, 0xFF}); // GCT
    // GCE：size 4 + flags(透明位) + delay(2) + 透明索引 + 终止符
    v.insert(v.end(), {0x21, 0xF9, 0x04, 0x01, 0x00, 0x00, 0x00, 0x00});
    // 两帧图像描述符（各带 LZW 数据子块）
    for (int f = 0; f < 2; f++) {
        v.push_back(0x2C);
        push16le(v, 0);
        push16le(v, 0);
        push16le(v, 5);
        push16le(v, 4);
        v.push_back(0); // 无局部色表
        v.push_back(2); // LZW 最小码长
        v.insert(v.end(), {2, 0xAA, 0xBB, 0x00});
    }
    v.push_back(0x3B);
    return to_str(v);
}

/* BMP：54 字节标准 24bpp 头 */
std::string bmp_fixture() {
    std::vector<uint8_t> v = {'B', 'M'};
    push32le(v, 54);
    push32le(v, 0);
    push32le(v, 54);
    push32le(v, 40); // DIB 头大小
    push32le(v, 7);
    push32le(v, 5);
    push16le(v, 1);
    push16le(v, 24);
    while (v.size() < 54) v.push_back(0);
    return to_str(v);
}

/* WebP：RIFF/WEBP + VP8X（alpha，画布 80x40） */
std::string webp_fixture() {
    std::vector<uint8_t> v;
    for (char c : std::string("RIFF")) v.push_back(uint8_t(c));
    push32le(v, 26);
    for (char c : std::string("WEBP")) v.push_back(uint8_t(c));
    for (char c : std::string("VP8X")) v.push_back(uint8_t(c));
    push32le(v, 10);
    v.push_back(0x10); // Alpha 标志
    v.insert(v.end(), 3, 0);
    v.push_back(79);  // 宽-1 u24le
    v.push_back(0);
    v.push_back(0);
    v.push_back(39);  // 高-1 u24le
    v.push_back(0);
    v.push_back(0);
    return to_str(v);
}

/* JPEG：SOF0(32x16) + APP1 Exif（Orientation=6、曝光 1/100、f/2.8、GPS 39°54'30"N） */
std::string jpeg_fixture() {
    std::vector<uint8_t> v = {0xFF, 0xD8};

    // EXIF 段（little-endian TIFF）
    std::vector<uint8_t> tif;
    tif.insert(tif.end(), {'I', 'I', 0x2A, 0x00});
    push32le(tif, 8); // IFD0 偏移
    // IFD0：3 条目（Orientation / ExifIFD / GPSIFD）
    push16le(tif, 3);
    // 0x0112 SHORT 1 值 6（内联）
    push16le(tif, 0x0112);
    push16le(tif, 3);
    push32le(tif, 1);
    push16le(tif, 6);
    push16le(tif, 0);
    // 0x8769 LONG 1 值 = ExifIFD 偏移（回填）
    const size_t exif_tag_pos = tif.size();
    push16le(tif, 0x8769);
    push16le(tif, 4);
    push32le(tif, 1);
    push32le(tif, 0); // 回填
    // 0x8825 LONG 1 值 = GPS IFD 偏移（回填）
    const size_t gps_tag_pos = tif.size();
    push16le(tif, 0x8825);
    push16le(tif, 4);
    push32le(tif, 1);
    push32le(tif, 0); // 回填
    push32le(tif, 0); // 下一 IFD = 0
    // Exif IFD：2 条目（曝光 / 光圈）
    const size_t exif_ifd_off = tif.size();
    push16le(tif, 2);
    // 0x829A RATIONAL 1 偏移 → 1/100
    push16le(tif, 0x829A);
    push16le(tif, 5);
    push32le(tif, 1);
    push32le(tif, 0); // 回填
    // 0x829D RATIONAL 1 → 28/10 (f/2.8)
    push16le(tif, 0x829D);
    push16le(tif, 5);
    push32le(tif, 1);
    push32le(tif, 0); // 回填
    push32le(tif, 0);
    // 两个 RATIONAL 值区
    const size_t rat_off = tif.size();
    push32le(tif, 1);
    push32le(tif, 100);
    push32le(tif, 28);
    push32le(tif, 10);
    // GPS IFD：2 条目（latRef N / lat 39,54,30）
    const size_t gps_ifd_off = tif.size();
    push16le(tif, 2);
    // 0x0001 ASCII 2 "N"
    push16le(tif, 0x0001);
    push16le(tif, 2);
    push32le(tif, 2);
    tif.push_back('N');
    tif.push_back(0);
    tif.push_back(0);
    tif.push_back(0);
    // 0x0002 RATIONAL 3 偏移
    push16le(tif, 0x0002);
    push16le(tif, 5);
    push32le(tif, 3);
    push32le(tif, 0); // 回填
    push32le(tif, 0);
    const size_t gps_rat_off = tif.size();
    push32le(tif, 39);
    push32le(tif, 1);
    push32le(tif, 54);
    push32le(tif, 1);
    push32le(tif, 30);
    push32le(tif, 1);
    // 回填偏移（条目 i 的值区在 IFD 起点后 2 + i*12 + 8）
    auto poke32 = [&](size_t pos, uint32_t val) {
        for (int k = 0; k < 4; k++) tif[pos + k] = uint8_t((val >> (8 * k)) & 0xFF);
    };
    poke32(exif_tag_pos + 8, uint32_t(exif_ifd_off));
    poke32(gps_tag_pos + 8, uint32_t(gps_ifd_off));
    poke32(exif_ifd_off + 2 + 8, uint32_t(rat_off));
    poke32(exif_ifd_off + 2 + 12 + 8, uint32_t(rat_off + 8));
    poke32(gps_ifd_off + 2 + 12 + 8, uint32_t(gps_rat_off));

    // APP1 段
    v.push_back(0xFF);
    v.push_back(0xE1);
    push16be(v, uint16_t(2 + 6 + tif.size()));
    for (char c : std::string("Exif\0\0", 6)) v.push_back(uint8_t(c));
    v.insert(v.end(), tif.begin(), tif.end());

    // SOF0：精度 8、16x32、1 分量
    v.push_back(0xFF);
    v.push_back(0xC0);
    push16be(v, 11);
    v.push_back(8);
    push16be(v, 16);
    push16be(v, 32);
    v.push_back(1);
    v.push_back(0x00);
    v.push_back(0x11);
    v.push_back(0x00);
    return to_str(v);
}

} // namespace

TEST_F(MediaInspectTest, PngHeader) {
    j::Value v = inspect(png_fixture());
    ASSERT_TRUE(v.find("ok")->as_bool());
    EXPECT_EQ(v.find("format")->as_string(), "png");
    EXPECT_EQ(v.find("mime")->as_string(), "image/png");
    EXPECT_EQ(v.find("width")->as_number(0), 3);
    EXPECT_EQ(v.find("height")->as_number(0), 2);
    EXPECT_EQ(v.find("bit_depth")->as_number(0), 8);
    EXPECT_TRUE(v.find("has_alpha")->as_bool());
}

TEST_F(MediaInspectTest, GifFramesAndAlpha) {
    j::Value v = inspect(gif_fixture());
    ASSERT_TRUE(v.find("ok")->as_bool());
    EXPECT_EQ(v.find("format")->as_string(), "gif");
    EXPECT_EQ(v.find("width")->as_number(0), 5);
    EXPECT_EQ(v.find("height")->as_number(0), 4);
    const j::Value* frames = v.find("frames");
    ASSERT_NE(frames, nullptr);
    EXPECT_EQ(frames->as_number(0), 2);
    const j::Value* animated = v.find("animated");
    ASSERT_NE(animated, nullptr);
    EXPECT_TRUE(animated->as_bool());
    const j::Value* alpha = v.find("has_alpha");
    ASSERT_NE(alpha, nullptr);
    EXPECT_TRUE(alpha->as_bool());
}

TEST_F(MediaInspectTest, BmpHeader) {
    j::Value v = inspect(bmp_fixture());
    ASSERT_TRUE(v.find("ok")->as_bool());
    EXPECT_EQ(v.find("format")->as_string(), "bmp");
    EXPECT_EQ(v.find("width")->as_number(0), 7);
    EXPECT_EQ(v.find("height")->as_number(0), 5);
    EXPECT_EQ(v.find("bit_depth")->as_number(0), 24);
}

TEST_F(MediaInspectTest, WebpVp8x) {
    j::Value v = inspect(webp_fixture());
    ASSERT_TRUE(v.find("ok")->as_bool());
    EXPECT_EQ(v.find("format")->as_string(), "webp");
    EXPECT_EQ(v.find("width")->as_number(0), 80);
    EXPECT_EQ(v.find("height")->as_number(0), 40);
    EXPECT_TRUE(v.find("has_alpha")->as_bool());
}

TEST_F(MediaInspectTest, JpegExifAndGps) {
    j::Value v = inspect(jpeg_fixture());
    ASSERT_TRUE(v.find("ok")->as_bool());
    EXPECT_EQ(v.find("format")->as_string(), "jpeg");
    EXPECT_EQ(v.find("width")->as_number(0), 32);
    EXPECT_EQ(v.find("height")->as_number(0), 16);
    EXPECT_EQ(v.find("bit_depth")->as_number(0), 8);
    EXPECT_FALSE(v.find("progressive")->as_bool());
    EXPECT_EQ(v.find("orientation")->as_number(0), 6);
    const j::Value* exif = v.find("exif");
    ASSERT_NE(exif, nullptr);
    EXPECT_NEAR(exif->find("exposure")->as_number(0), 0.01, 1e-9);
    EXPECT_NEAR(exif->find("f_number")->as_number(0), 2.8, 1e-9);
    const j::Value* gps = exif->find("gps");
    ASSERT_NE(gps, nullptr);
    EXPECT_TRUE(gps->find("present")->as_bool());
    EXPECT_NEAR(gps->find("lat")->as_number(0), 39 + 54 / 60.0 + 30 / 3600.0, 1e-9);
}

TEST_F(MediaInspectTest, UnknownFormatRejected) {
    EXPECT_NE(invoke_bad("hello world!").find("无法识别"), std::string::npos);
}

TEST_F(MediaInspectTest, TruncatedHeaderRejected) {
    std::vector<uint8_t> v = {0x89, 'P', 'N', 'G', 0x0D, 0x0A, 0x1A, 0x0A};
    EXPECT_NE(invoke_bad(to_str(v)).find("IHDR"), std::string::npos);
}

TEST_F(MediaInspectTest, BadBase64Rejected) {
    char* r = box_invoke(rt_, "media.image.inspect", R"({"b64":"a!b"})");
    ASSERT_NE(r, nullptr);
    std::string perr;
    j::Value v = j::Value::parse(r, &perr);
    box_free(r);
    EXPECT_TRUE(v.find("ok") && !v.find("ok")->as_bool());
    EXPECT_NE(v.find("error")->as_string().find("base64"), std::string::npos);
}

TEST_F(MediaInspectTest, ManifestListsInspect) {
    char* raw = box_list_modules(rt_);
    ASSERT_NE(raw, nullptr);
    std::string perr;
    j::Value m = j::Value::parse(raw, &perr);
    box_free(raw);
    bool found = false;
    for (const auto& mod : m.find("modules")->items())
        if (mod.find("id")->as_string() == "media.image.inspect") found = true;
    EXPECT_TRUE(found);
}

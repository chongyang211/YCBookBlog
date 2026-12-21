// media/image/image_l1.cpp —— 图片域 L1 独立 wasm 模块（DEV-26 扩面：滤镜像素链 + 锐化）
// 数值口径与 frontend/apps/web/src/workspaces/image-studio/engine/filters.ts 逐行对齐：
// - applyFilterPixel 八步固定顺序（亮度→色温→对比度→饱和度→色相→灰度→褐色→反相），模糊走 CSS 不在此；
// - applySharpen 反锐化掩模（3×3 均值，边界收缩，alpha 不动）；
// - clamp255 = Math.round(clamp(v,0,255))；Uint8Clamped 赋值语义 = 半位向上取整后钳制。
// 约定见 common/media_l1.h：指针式 C 接口、无全局状态；锐化的 scratch 由 TS 侧分配传入。
#include <cmath>
#include <cstdint>

extern "C" {

int32_t box_media_image_version(void) {
    return 1;
}

namespace {

inline int clamp255(double v) {
    double c = v < 0.0 ? 0.0 : v > 255.0 ? 255.0 : v;
    return static_cast<int>(std::floor(c + 0.5)); // Math.round（滤镜路径，半位向上）
}

// Uint8ClampedArray 赋值语义：钳制后半位到偶（ECMA ToUint8Clamp；实测 62.5→62）
inline uint8_t clamped_store(double v) {
    double c = v < 0.0 ? 0.0 : v > 255.0 ? 255.0 : v;
    const double f = std::floor(c);
    const double diff = c - f;
    if (diff < 0.5) return static_cast<uint8_t>(f);
    if (diff > 0.5) return static_cast<uint8_t>(f + 1.0);
    return static_cast<uint8_t>(std::fmod(f, 2.0) == 0.0 ? f : f + 1.0);
}

struct FParams {
    double brightness, contrast, saturation, hue, temperature, grayscale, sepia, invert;
};

inline void filter_pixel(double r, double g, double b, const FParams& p, uint8_t out[3]) {
    if (p.brightness != 0.0) {
        const double off = (p.brightness / 100.0) * 127.5;
        r += off; g += off; b += off;
    }
    if (p.temperature != 0.0) {
        const double t = (p.temperature / 100.0) * 60.0;
        r += t; b -= t;
    }
    if (p.contrast != 0.0) {
        const double c = (p.contrast / 100.0) * 127.5;
        const double f = (259.0 * (c + 255.0)) / (255.0 * (259.0 - c));
        r = f * (r - 128.0) + 128.0;
        g = f * (g - 128.0) + 128.0;
        b = f * (b - 128.0) + 128.0;
    }
    if (p.saturation != 0.0) {
        const double s = 1.0 + p.saturation / 100.0;
        const double y = 0.299 * r + 0.587 * g + 0.114 * b;
        r = y + (r - y) * s;
        g = y + (g - y) * s;
        b = y + (b - y) * s;
    }
    if (p.hue != 0.0) {
        const double rad = (p.hue * 3.141592653589793) / 180.0;
        const double cs = std::cos(rad);
        const double sn = std::sin(rad);
        const double nr = r * (0.213 + cs * 0.787 - sn * 0.213) + g * (0.715 - cs * 0.715 - sn * 0.715) + b * (0.072 - cs * 0.072 + sn * 0.928);
        const double ng = r * (0.213 - cs * 0.213 + sn * 0.143) + g * (0.715 + cs * 0.285 + sn * 0.14) + b * (0.072 - cs * 0.072 - sn * 0.283);
        const double nb = r * (0.213 - cs * 0.213 - sn * 0.787) + g * (0.715 - cs * 0.715 + sn * 0.715) + b * (0.072 + cs * 0.928 + sn * 0.072);
        r = nr; g = ng; b = nb;
    }
    if (p.grayscale > 0.0) {
        const double a = p.grayscale / 100.0 < 1.0 ? p.grayscale / 100.0 : 1.0;
        const double y = 0.299 * r + 0.587 * g + 0.114 * b;
        r += (y - r) * a; g += (y - g) * a; b += (y - b) * a;
    }
    if (p.sepia > 0.0) {
        const double a = p.sepia / 100.0 < 1.0 ? p.sepia / 100.0 : 1.0;
        const double sr = 0.393 * r + 0.769 * g + 0.189 * b;
        const double sg = 0.349 * r + 0.686 * g + 0.168 * b;
        const double sb = 0.272 * r + 0.534 * g + 0.131 * b;
        r += (sr - r) * a; g += (sg - g) * a; b += (sb - b) * a;
    }
    if (p.invert > 0.0) {
        const double a = p.invert / 100.0 < 1.0 ? p.invert / 100.0 : 1.0;
        r += (255.0 - 2.0 * r) * a;
        g += (255.0 - 2.0 * g) * a;
        b += (255.0 - 2.0 * b) * a;
    }
    out[0] = static_cast<uint8_t>(clamp255(r));
    out[1] = static_cast<uint8_t>(clamp255(g));
    out[2] = static_cast<uint8_t>(clamp255(b));
}

} // namespace

/* RGBA 缓冲滤镜（原地；params 10 项按 FilterParams 顺序，blur/sharpen 两项忽略）。
 * 返回处理像素数（byteLen/4）；byteLen 非 4 倍数返回 -2。 */
int32_t box_media_image_filter(uint8_t* rgba, int32_t byteLen, const float* params) {
    if (!rgba || !params || byteLen < 0 || byteLen % 4 != 0) return -2;
    FParams p{
        params[0], params[1], params[2], params[3],
        params[4], params[5], params[6], params[7],
    };
    const int32_t n = byteLen / 4;
    for (int32_t i = 0; i < n; i++) {
        uint8_t* px = rgba + i * 4;
        uint8_t out[3];
        filter_pixel(px[0], px[1], px[2], p, out);
        px[0] = out[0]; px[1] = out[1]; px[2] = out[2];
    }
    return n;
}

/* 锐化（对齐 applySharpen）：data 原地写结果，src 为调用方预拷贝的原缓冲（等长）。
 * amount ≤ 0 或尺寸非法返回 0；参数缺失返回 -2。返回处理像素数。 */
int32_t box_media_image_sharpen(uint8_t* data, const uint8_t* src, int32_t width, int32_t height, float amount) {
    if (!data || !src || width < 1 || height < 1) return -2;
    if (amount <= 0) return 0;
    const double k = (amount < 100.0 ? amount : 100.0) / 100.0 * 1.5;
    for (int32_t y = 0; y < height; y++) {
        for (int32_t x = 0; x < width; x++) {
            const int32_t i = (y * width + x) * 4;
            for (int32_t c = 0; c < 3; c++) {
                double sum = 0.0;
                int n = 0;
                for (int32_t dy = -1; dy <= 1; dy++) {
                    const int32_t yy = y + dy;
                    if (yy < 0 || yy >= height) continue;
                    for (int32_t dx = -1; dx <= 1; dx++) {
                        const int32_t xx = x + dx;
                        if (xx < 0 || xx >= width) continue;
                        sum += src[(yy * width + xx) * 4 + c];
                        n++;
                    }
                }
                const double s = static_cast<double>(src[i + c]);
                data[i + c] = clamped_store(s + k * (s - sum / n));
            }
        }
    }
    return width * height;
}

} // extern "C"

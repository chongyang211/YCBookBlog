// media/audio/audio_l1.cpp —— 音频域 L1 独立 wasm 模块（DEV-25 试点一：PCM 纯函数）
// 数值口径与 frontend/apps/web/src/workspaces/audio-studio/engine/pcm.ts 逐行对齐
// （resampleLinear / applyGain / applyFades），对齐单测锁定；不做参数校验以外的逻辑。
// 约定见 common/media_l1.h：指针式 C 接口、无全局状态、负返回 = 参数错误。
#include <cmath>
#include <cstdint>

extern "C" {

int32_t box_media_audio_version(void) {
    return 1; // L1 音频域 ABI 版本（接口变化时递增）
}

/* 线性插值重采样（对齐 pcm.ts resampleLinear；单声道一段）。
 * dst 容量不足返回 -1；参数非法返回 -2。返回写出帧数。 */
int32_t box_media_audio_resample(const float* src, int32_t srcLen, int32_t srcRate, int32_t dstRate,
                                 float* dst, int32_t dstCap) {
    if (!src || !dst || srcLen <= 0 || srcRate <= 0 || dstRate <= 0) return -2;
    if (dstRate == srcRate) return -3; // 同率调用无意义，TS 侧短路
    const int32_t outLen =
        srcLen * dstRate > 0 ? static_cast<int32_t>(std::llround(static_cast<double>(srcLen) * dstRate / srcRate)) : 1;
    const int32_t n = outLen < 1 ? 1 : outLen;
    if (dstCap < n) return -1;
    const double step = static_cast<double>(srcRate) / dstRate;
    for (int32_t i = 0; i < n; i++) {
        const double pos = static_cast<double>(i) * step;
        const int32_t i0 = static_cast<int32_t>(std::floor(pos));
        const double frac = pos - static_cast<double>(i0);
        const int32_t ia = i0 < srcLen ? i0 : srcLen - 1;
        const int32_t ib = i0 + 1 < srcLen ? i0 + 1 : srcLen - 1;
        const double a = static_cast<double>(src[ia < 0 ? 0 : ia]);
        const double b = static_cast<double>(src[ib < 0 ? 0 : ib]);
        dst[i] = static_cast<float>(a + (b - a) * frac);
    }
    return n;
}

/* 增益（对齐 pcm.ts applyGain：原地，钳制 ±1）。返回处理样本数。 */
int32_t box_media_audio_gain(float* data, int32_t len, float gain) {
    if (!data || len < 0) return -2;
    const double g = static_cast<double>(gain);
    for (int32_t i = 0; i < len; i++) {
        const double v = static_cast<double>(data[i]) * g;
        data[i] = static_cast<float>(v > 1.0 ? 1.0 : v < -1.0 ? -1.0 : v);
    }
    return len;
}

/* 线性淡入淡出（对齐 pcm.ts applyFades：淡入首样本=0 起，淡出尾样本=0 止；单声道一段）。
 * 返回处理样本数。 */
int32_t box_media_audio_fades(float* data, int32_t len, int32_t sampleRate, double fadeInSec, double fadeOutSec) {
    if (!data || len <= 0 || sampleRate <= 0) return -2;
    const int32_t inN = static_cast<int32_t>(
        std::llround((fadeInSec > 0 ? fadeInSec : 0) * sampleRate));
    const int32_t outN = static_cast<int32_t>(
        std::llround((fadeOutSec > 0 ? fadeOutSec : 0) * sampleRate));
    const int32_t inUse = inN < len ? inN : len;
    const int32_t outUse = outN < len ? outN : len;
    for (int32_t i = 0; i < inUse; i++) data[i] = static_cast<float>(static_cast<double>(data[i]) * (i / static_cast<double>(inUse)));
    for (int32_t k = 0; k < outUse; k++)
        data[len - 1 - k] = static_cast<float>(static_cast<double>(data[len - 1 - k]) * (k / static_cast<double>(outUse)));
    return len;
}

} // extern "C"

#pragma once
// box::datetime —— 公历时间 → Unix epoch 的纯算术换算（UTC 口径，不依赖 timegm / 平台时区）。
//
// Windows 没有 timegm；localtime/mktime 受时区与 DST 影响。证书有效期、时间戳工具等需要
// "把 UTC 的年月日时分秒换成 epoch" 的地方统一走这里，三端（原生 / wasm / Windows）口径一致。

#include <cstdint>

namespace box::datetime {

/* Howard Hinnant days_from_civil：公历日期 → 1970-01-01 起的天数 */
inline int64_t days_from_civil(int64_t y, unsigned m, unsigned d) {
    y -= m <= 2;
    const int64_t era = (y >= 0 ? y : y - 399) / 400;
    const unsigned yoe = unsigned(y - era * 400);                                  // [0, 399]
    const unsigned doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1;           // [0, 365]
    const unsigned doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;                    // [0, 146096]
    return era * 146097 + int64_t(doe) - 719468;
}

/* UTC 的年月日时分秒 → epoch 秒（调用方负责校验各字段取值范围） */
inline int64_t civil_to_epoch(int64_t year, unsigned month, unsigned day, unsigned hour,
                              unsigned minute, unsigned second) {
    return days_from_civil(year, month, day) * 86400 + hour * 3600 + minute * 60 + second;
}

} // namespace box::datetime

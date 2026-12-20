// media.image.inspect —— 图片头部解析（A 档纯函数）：格式嗅探 / 尺寸 / 位深 / 透明 / 动画 / EXIF 摘要
// 输入 base64 头部字节（≤512KB 解码后）；畸形输入不崩溃，全越界守卫
#include "abi/registry.hpp"
#include "box/box.h"
#include "support/json.hpp"

#include <cstdint>
#include <cstring>
#include <string>

namespace {

using box::json::Value;

constexpr size_t k_max_bytes = 512 * 1024;

/* ---- base64 解码（标准字母表，容忍空白与 padding） ---- */
int b64_val(char c) {
    if (c >= 'A' && c <= 'Z') return c - 'A';
    if (c >= 'a' && c <= 'z') return c - 'a' + 26;
    if (c >= '0' && c <= '9') return c - '0' + 52;
    if (c == '+') return 62;
    if (c == '/') return 63;
    return -1;
}

bool b64_decode(const std::string& s, std::string* out) {
    int acc = 0, bits = 0;
    for (char c : s) {
        if (c == '\n' || c == '\r' || c == ' ' || c == '\t') continue;
        if (c == '=') break;
        const int v = b64_val(c);
        if (v < 0) return false;
        acc = (acc << 6) | v;
        bits += 6;
        if (bits >= 8) {
            bits -= 8;
            out->push_back(char((acc >> bits) & 0xFF));
        }
    }
    return true;
}

/* ---- 安全读取器：越界返回 false / 0 ---- */
struct Bytes {
    const uint8_t* p;
    size_t n;
    bool u16le(size_t off, uint32_t* v) const {
        if (off + 2 > n) return false;
        *v = p[off] | (p[off + 1] << 8);
        return true;
    }
    bool u16be(size_t off, uint32_t* v) const {
        if (off + 2 > n) return false;
        *v = (p[off] << 8) | p[off + 1];
        return true;
    }
    bool u24le(size_t off, uint32_t* v) const {
        if (off + 3 > n) return false;
        *v = p[off] | (p[off + 1] << 8) | (p[off + 2] << 16);
        return true;
    }
    bool u32le(size_t off, uint32_t* v) const {
        if (off + 4 > n) return false;
        *v = p[off] | (p[off + 1] << 8) | (p[off + 2] << 16) | (uint32_t(p[off + 3]) << 24);
        return true;
    }
    bool u32be(size_t off, uint32_t* v) const {
        if (off + 4 > n) return false;
        *v = (uint32_t(p[off]) << 24) | (p[off + 1] << 16) | (p[off + 2] << 8) | p[off + 3];
        return true;
    }
    bool mem(size_t off, const char* lit, size_t len) const {
        return off + len <= n && std::memcmp(p + off, lit, len) == 0;
    }
};

/* ---- EXIF（TIFF 结构）解析 ---- */
struct Exif {
    bool ok = false;
    std::string make, model, date_time, date_time_original;
    int orientation = 0;
    double exposure = 0;   // 秒
    double f_number = 0;
    int iso = 0;
    double focal_length = 0; // mm
    bool gps_present = false;
    double lat = 0, lon = 0;
    std::string warning;
};

struct Tiff {
    const uint8_t* p;
    size_t n;
    bool little;

    bool u16(size_t off, uint32_t* v) const { return little ? Bytes{p, n}.u16le(off, v) : Bytes{p, n}.u16be(off, v); }
    bool u32(size_t off, uint32_t* v) const { return little ? Bytes{p, n}.u32le(off, v) : Bytes{p, n}.u32be(off, v); }
    /* 有符号 32 位（BMP 高度用） */
};

/* 单个 IFD 条目取值：type 2=ASCII 3=SHORT 4=LONG 5=RATIONAL */
size_t type_size(uint16_t t) {
    switch (t) {
        case 1: case 2: case 7: return 1;
        case 3: return 2;
        case 4: return 4;
        case 5: case 10: return 8;
        default: return 0;
    }
}

/* 读标量（SHORT/LONG）：count=1 时有效 */
bool entry_scalar(const Tiff& t, size_t eoff, int64_t* out) {
    uint32_t tag, typ, cnt;
    if (!t.u16(eoff, &tag) || !t.u16(eoff + 2, &typ) || !t.u32(eoff + 4, &cnt)) return false;
    const size_t ts = type_size(uint16_t(typ));
    if (ts == 0 || cnt == 0) return false;
    if (ts * cnt <= 4) {
        if (typ == 3) {
            uint32_t v;
            if (!t.u16(eoff + 8, &v)) return false;
            *out = v;
            return true;
        }
        uint32_t v;
        if (!t.u32(eoff + 8, &v)) return false;
        *out = v;
        return true;
    }
    uint32_t off;
    if (!t.u32(eoff + 8, &off)) return false;
    if (typ == 3) {
        uint32_t v;
        if (!t.u16(off, &v)) return false;
        *out = v;
        return true;
    }
    uint32_t v;
    if (!t.u32(off, &v)) return false;
    *out = v;
    return true;
}

/* 读字符串（ASCII） */
std::string entry_string(const Tiff& t, size_t eoff, bool* ok) {
    *ok = false;
    uint32_t typ, cnt;
    if (!t.u16(eoff + 2, &typ) || !t.u32(eoff + 4, &cnt)) return "";
    if (typ != 2 || cnt == 0) return "";
    const char* dst;
    if (cnt <= 4) {
        dst = reinterpret_cast<const char*>(t.p + eoff + 8);
        if (eoff + 8 + cnt > t.n) return "";
    } else {
        uint32_t off;
        if (!t.u32(eoff + 8, &off) || off + cnt > t.n) return "";
        dst = reinterpret_cast<const char*>(t.p + off);
    }
    std::string s(dst, cnt - 1); // 去掉结尾 NUL
    while (!s.empty() && (s.back() == ' ' || s.back() == '\0')) s.pop_back();
    *ok = true;
    return s;
}

/* 读 RATIONAL 数组第 idx 项 */
bool entry_rational(const Tiff& t, size_t eoff, size_t idx, double* out) {
    uint32_t typ, cnt;
    if (!t.u16(eoff + 2, &typ) || !t.u32(eoff + 4, &cnt)) return false;
    if (typ != 5 || idx >= cnt) return false;
    uint32_t off;
    if (!t.u32(eoff + 8, &off)) return false;
    if (typ == 5 && cnt > 1) off += idx * 8;
    uint32_t num, den;
    if (!t.u32(off, &num) || !t.u32(off + 4, &den)) return false;
    if (den == 0) return false;
    *out = double(num) / double(den);
    return true;
}

void parse_ifd(const Tiff& t, uint32_t ifd_off, Exif* e, int depth);
void parse_gps(const Tiff& t, uint32_t ifd_off, Exif* e, int depth);

void parse_ifd(const Tiff& t, uint32_t ifd_off, Exif* e, int depth) {
    if (depth > 3 || ifd_off + 2 > t.n) return;
    uint32_t cnt;
    if (!t.u16(ifd_off, &cnt) || cnt > 512) return;
    for (uint32_t i = 0; i < cnt; i++) {
        const size_t eoff = ifd_off + 2 + i * 12;
        if (eoff + 12 > t.n) return;
        uint32_t tag;
        if (!t.u16(eoff, &tag)) return;
        int64_t scalar;
        switch (tag) {
            case 0x010F: { bool ok; e->make = entry_string(t, eoff, &ok); break; }
            case 0x0110: { bool ok; e->model = entry_string(t, eoff, &ok); break; }
            case 0x0112:
                if (entry_scalar(t, eoff, &scalar)) e->orientation = int(scalar);
                break;
            case 0x0132: { bool ok; e->date_time = entry_string(t, eoff, &ok); break; }
            case 0x8769:
                if (entry_scalar(t, eoff, &scalar)) parse_ifd(t, uint32_t(scalar), e, depth + 1);
                break;
            case 0x8825:
                if (entry_scalar(t, eoff, &scalar)) parse_gps(t, uint32_t(scalar), e, depth + 1);
                break;
            case 0x829A:
                if (entry_rational(t, eoff, 0, &e->exposure)) {}
                break;
            case 0x829D:
                entry_rational(t, eoff, 0, &e->f_number);
                break;
            case 0x8827:
                if (entry_scalar(t, eoff, &scalar)) e->iso = int(scalar);
                break;
            case 0x920A:
                entry_rational(t, eoff, 0, &e->focal_length);
                break;
            case 0x9003: { bool ok; e->date_time_original = entry_string(t, eoff, &ok); break; }
            default: break;
        }
    }
}

void parse_gps(const Tiff& t, uint32_t ifd_off, Exif* e, int depth) {
    e->gps_present = true;
    if (depth > 3 || ifd_off + 2 > t.n) return;
    uint32_t cnt;
    if (!t.u16(ifd_off, &cnt) || cnt > 256) return;
    char lat_ref = 'N', lon_ref = 'E';
    double lat_d = 0, lat_m = 0, lat_s = 0, lon_d = 0, lon_m = 0, lon_s = 0;
    for (uint32_t i = 0; i < cnt; i++) {
        const size_t eoff = ifd_off + 2 + i * 12;
        if (eoff + 12 > t.n) return;
        uint32_t tag;
        if (!t.u16(eoff, &tag)) return;
        switch (tag) {
            case 0x0001: { bool ok; const std::string s = entry_string(t, eoff, &ok); if (ok && !s.empty()) lat_ref = s[0]; break; }
            case 0x0002:
                entry_rational(t, eoff, 0, &lat_d);
                entry_rational(t, eoff, 1, &lat_m);
                entry_rational(t, eoff, 2, &lat_s);
                break;
            case 0x0003: { bool ok; const std::string s = entry_string(t, eoff, &ok); if (ok && !s.empty()) lon_ref = s[0]; break; }
            case 0x0004:
                entry_rational(t, eoff, 0, &lon_d);
                entry_rational(t, eoff, 1, &lon_m);
                entry_rational(t, eoff, 2, &lon_s);
                break;
            default: break;
        }
    }
    e->lat = lat_d + lat_m / 60 + lat_s / 3600;
    e->lon = lon_d + lon_m / 60 + lon_s / 3600;
    if (lat_ref == 'S' || lat_ref == 's') e->lat = -e->lat;
    if (lon_ref == 'W' || lon_ref == 'w') e->lon = -e->lon;
}

/* JPEG：扫描 SOF 与 APP1 Exif */
bool parse_jpeg(const Bytes& b, Value* out, std::string* why) {
    size_t i = 2;
    bool sof_found = false;
    while (i + 1 < b.n) {
        if (b.p[i] != 0xFF) {
            i++;
            continue;
        }
        const uint8_t m = b.p[i + 1];
        if (m == 0xFF) {
            i++;
            continue;
        }
        if (m == 0xD8 || (m >= 0xD0 && m <= 0xD9)) {
            i += 2;
            continue;
        }
        if (m == 0xDA) break; // SOS：头部扫描结束
        uint32_t len;
        if (!b.u16be(i + 2, &len) || len < 2) {
            *why = "JPEG 段长度异常";
            return false;
        }
        if (m >= 0xC0 && m <= 0xCF && m != 0xC4 && m != 0xC8 && m != 0xCC && !sof_found) {
            uint32_t h, w, depth;
            if (b.u16be(i + 5, &h) && b.u16be(i + 7, &w) && i + 5 < b.n) {
                depth = b.p[i + 4];
                out->set("width", int64_t(w));
                out->set("height", int64_t(h));
                out->set("bit_depth", int64_t(depth));
                out->set("progressive", m == 0xC2);
                sof_found = true;
            }
        }
        if (m == 0xE1 && len >= 10 && b.mem(i + 4, "Exif\0\0", 6)) {
            const size_t tiff_off = i + 10;
            if (tiff_off + 8 <= b.n) {
                const bool little = b.p[tiff_off] == 'I' && b.p[tiff_off + 1] == 'I';
                Tiff t{b.p + tiff_off, b.n - tiff_off, little};
                Exif e;
                uint32_t ifd0;
                if (t.u32(4, &ifd0)) {
                    parse_ifd(t, ifd0, &e, 0);
                    if (e.orientation > 0 && e.orientation < 9)
                        out->set("orientation", int64_t(e.orientation));
                    if (e.make.size() || e.model.size() || e.date_time.size() || e.gps_present ||
                        e.iso || e.f_number > 0 || e.exposure > 0 || e.focal_length > 0 ||
                        e.date_time_original.size()) {
                        Value exif = Value::object();
                        if (!e.make.empty()) exif.set("make", e.make);
                        if (!e.model.empty()) exif.set("model", e.model);
                        if (!e.date_time.empty()) exif.set("date_time", e.date_time);
                        if (!e.date_time_original.empty())
                            exif.set("date_time_original", e.date_time_original);
                        if (e.exposure > 0) exif.set("exposure", e.exposure);
                        if (e.f_number > 0) exif.set("f_number", e.f_number);
                        if (e.iso > 0) exif.set("iso", int64_t(e.iso));
                        if (e.focal_length > 0) exif.set("focal_length", e.focal_length);
                        if (e.gps_present) {
                            Value gps = Value::object();
                            gps.set("present", true);
                            gps.set("lat", e.lat);
                            gps.set("lon", e.lon);
                            exif.set("gps", std::move(gps));
                        }
                        out->set("exif", std::move(exif));
                    }
                }
            }
        }
        if (m == 0xE2 && b.mem(i + 4, "ICC_PROFILE\0", 12)) out->set("icc_present", true);
        i += 2 + len;
    }
    if (!sof_found) {
        *why = "未找到 JPEG SOF 帧（文件可能被截断）";
        return false;
    }
    return true;
}

int invoke(const char* request_json, char** out_response_json) {
    if (!request_json || !out_response_json) {
        box::set_error("media.image.inspect: null argument");
        return BOX_ERR_ARGS;
    }
    std::string err;
    Value req = Value::parse(request_json, &err);
    if (!err.empty()) {
        box::set_error("media.image.inspect: 请求不是合法 JSON: " + err);
        return BOX_ERR_ARGS;
    }
    const Value* b64v = req.find("b64");
    if (!b64v || !b64v->is_string()) {
        box::set_error("media.image.inspect: 缺少字符串参数 b64");
        return BOX_ERR_ARGS;
    }
    std::string raw;
    if (!b64_decode(b64v->as_string(), &raw)) {
        Value r = Value::object();
        r.set("ok", false);
        r.set("error", "b64 不是合法 base64");
        *out_response_json = box::dup_cstr(r.dump());
        return *out_response_json ? BOX_OK : BOX_ERR_INTERNAL;
    }
    if (raw.size() > k_max_bytes) {
        Value r = Value::object();
        r.set("ok", false);
        r.set("error", "头部片段超过 512KB 上限（实际 " + std::to_string(raw.size()) + " 字节）");
        *out_response_json = box::dup_cstr(r.dump());
        return *out_response_json ? BOX_OK : BOX_ERR_INTERNAL;
    }
    if (raw.size() < 8) {
        Value r = Value::object();
        r.set("ok", false);
        r.set("error", "头部片段过短，无法识别图片格式");
        *out_response_json = box::dup_cstr(r.dump());
        return *out_response_json ? BOX_OK : BOX_ERR_INTERNAL;
    }

    const Bytes b{reinterpret_cast<const uint8_t*>(raw.data()), raw.size()};
    Value out = Value::object();
    std::string format;
    bool has_alpha = false, animated = false, icc = false;
    int64_t frames = 0;
    std::string why;
    bool parsed = true;

    if (b.mem(0, "\x89PNG\r\n\x1a\n", 8)) {
        format = "png";
        uint32_t w = 0, h = 0, depth = 0, ctype = 0;
        if (b.u32be(16, &w) && b.u32be(20, &h) && b.n >= 26) {
            depth = b.p[24];
            ctype = b.p[25];
            out.set("width", int64_t(w));
            out.set("height", int64_t(h));
            out.set("bit_depth", int64_t(depth));
            has_alpha = ctype == 4 || ctype == 6;
        } else {
            why = "PNG IHDR 不完整";
            parsed = false;
        }
        // 扫 tRNS（透明）与 iCCP（ICC）
        size_t pos = 8;
        while (pos + 8 <= b.n) {
            uint32_t clen;
            if (!b.u32be(pos, &clen) || pos + 12 + clen > b.n) break;
            if (b.mem(pos + 4, "tRNS", 4)) has_alpha = true;
            if (b.mem(pos + 4, "iCCP", 4)) icc = true;
            pos += 12 + clen;
        }
    } else if (b.p[0] == 0xFF && b.p[1] == 0xD8) {
        format = "jpeg";
        parsed = parse_jpeg(b, &out, &why);
    } else if (b.mem(0, "GIF87a", 6) || b.mem(0, "GIF89a", 6)) {
        format = "gif";
        uint32_t w = 0, h = 0, flags = 0;
        if (b.u16le(6, &w) && b.u16le(8, &h) && b.n > 10) {
            flags = b.p[10];
            out.set("width", int64_t(w));
            out.set("height", int64_t(h));
            // 逐块扫描帧与透明标志
            size_t pos = 13 + ((flags & 0x80) ? (3 << ((flags & 7) + 1)) : 0);
            while (pos < b.n) {
                const uint8_t blk = b.p[pos];
                if (blk == 0x3B) break;
                if (blk == 0x21) { // 扩展
                    if (pos + 3 > b.n) break;
                    const uint8_t label = b.p[pos + 1];
                    pos += 2;
                    // 图形控制扩展：0x21 0xF9 0x04 flags transparentIndex 0x00
                    if (label == 0xF9 && pos + 1 < b.n && b.p[pos] == 4)
                        has_alpha = has_alpha || (b.p[pos + 1] & 1) != 0;
                    while (pos < b.n) { // 子块链
                        const uint8_t len = b.p[pos++];
                        if (len == 0) break;
                        pos += len;
                    }
                    continue;
                }
                if (blk == 0x2C) { // 图像描述符：分隔符+4+4+2+2+1 共 10 字节
                    frames++;
                    if (pos + 10 > b.n) break;
                    const uint8_t lf = b.p[pos + 9];
                    pos += 10;
                    if (lf & 0x80) pos += 3 << ((lf & 7) + 1); // 局部色表
                    if (pos >= b.n) break;
                    pos++; // LZW 最小码长
                    while (pos < b.n) {
                        const uint8_t len = b.p[pos++];
                        if (len == 0) break;
                        pos += len;
                    }
                    continue;
                }
                break; // 未知块，停止
            }
            if (frames > 0) {
                out.set("frames", frames);
                animated = frames > 1;
            }
        } else {
            why = "GIF 逻辑屏描述符不完整";
            parsed = false;
        }
    } else if (b.p[0] == 'B' && b.p[1] == 'M') {
        format = "bmp";
        uint32_t w = 0, h = 0;
        if (b.n >= 30 && b.u32le(18, &w) && b.u32le(22, &h)) {
            // 高位为 1 表示自顶向下存储（高度为负值）
            const int64_t hh = int64_t(int32_t(h));
            out.set("width", int64_t(w));
            out.set("height", hh);
            out.set("bit_depth", int64_t(b.p[28]));
        } else {
            why = "BMP DIB 头不完整";
            parsed = false;
        }
    } else if (b.mem(0, "RIFF", 4) && b.mem(8, "WEBP", 4)) {
        format = "webp";
        // 逐 chunk 找 VP8/VP8L/VP8X
        size_t pos = 12;
        bool found = false;
        while (pos + 8 <= b.n) {
            uint32_t clen;
            if (!b.u32le(pos + 4, &clen)) break;
            if (b.mem(pos, "VP8X", 4) && clen >= 10) {
                const uint8_t f = b.p[pos + 8];
                icc = (f & 0x20) != 0;
                has_alpha = (f & 0x10) != 0;
                if (f & 0x08) out.set("exif_present", true);
                uint32_t w = 0, h = 0;
                if (b.u24le(pos + 12, &w) && b.u24le(pos + 15, &h)) {
                    out.set("width", int64_t(w + 1));
                    out.set("height", int64_t(h + 1));
                    found = true;
                }
            } else if (b.mem(pos, "VP8 ", 4) && clen >= 10) {
                if (b.mem(pos + 11, "\x9d\x01\x2a", 3)) {
                    uint32_t w = 0, h = 0;
                    if (b.u16le(pos + 14, &w) && b.u16le(pos + 16, &h)) {
                        out.set("width", int64_t(w & 0x3FFF));
                        out.set("height", int64_t(h & 0x3FFF));
                        found = true;
                    }
                }
            } else if (b.mem(pos, "VP8L", 4) && clen >= 5 && b.p[pos + 8] == 0x2F) {
                uint32_t v;
                if (b.u32le(pos + 9, &v)) {
                    out.set("width", int64_t((v & 0x3FFF) + 1));
                    out.set("height", int64_t(((v >> 14) & 0x3FFF) + 1));
                    has_alpha = ((v >> 28) & 1) != 0;
                    found = true;
                }
            } else if (b.mem(pos, "ANIM", 4)) {
                animated = true;
            }
            if (found && animated) break;
            pos += 8 + clen + (clen & 1);
        }
        if (!found && !animated) {
            why = "WebP 未找到可解析的 VP8/VP8L/VP8X 块";
            parsed = false;
        }
    } else if (b.mem(4, "ftyp", 4) && b.n >= 12) {
        char brand[5] = {0};
        std::memcpy(brand, b.p + 8, 4);
        const std::string br = brand;
        if (br == "avif" || br == "avis") {
            format = "avif";
            // 扫 ispe 盒：size(4) 'ispe'(4) version/flags(4) width(4BE) height(4BE)
            for (size_t p = 0; p + 20 <= b.n; p++) {
                if (b.mem(p, "ispe", 4)) {
                    uint32_t w = 0, h = 0;
                    if (b.u32be(p + 8, &w) && b.u32be(p + 12, &h)) {
                        out.set("width", int64_t(w));
                        out.set("height", int64_t(h));
                    }
                    break;
                }
            }
        } else if (br == "heic" || br == "heix" || br == "mif1" || br == "hevc") {
            format = "heic";
        } else {
            format = "isobmff";
        }
        if (br == "avif" || br == "avis") out.set("mime", std::string("image/avif"));
    } else if ((b.p[0] == 'I' && b.p[1] == 'I' && b.p[2] == 42 && b.p[3] == 0) ||
               (b.p[0] == 'M' && b.p[1] == 'M' && b.p[2] == 0 && b.p[3] == 42)) {
        format = "tiff";
    } else {
        Value r = Value::object();
        r.set("ok", false);
        r.set("error", "无法识别的图片格式（支持 PNG/JPEG/GIF/BMP/WebP/AVIF/HEIC/TIFF）");
        *out_response_json = box::dup_cstr(r.dump());
        return *out_response_json ? BOX_OK : BOX_ERR_INTERNAL;
    }

    if (!parsed) {
        Value r = Value::object();
        r.set("ok", false);
        r.set("error", "图片头解析失败（" + format + "）：" + why);
        r.set("format", format);
        *out_response_json = box::dup_cstr(r.dump());
        return *out_response_json ? BOX_OK : BOX_ERR_INTERNAL;
    }

    static const struct {
        const char* f;
        const char* m;
    } k_mime[] = {{"png", "image/png"},   {"jpeg", "image/jpeg"}, {"gif", "image/gif"},
                  {"bmp", "image/bmp"},   {"webp", "image/webp"}, {"avif", "image/avif"},
                  {"heic", "image/heic"}, {"tiff", "image/tiff"}};
    std::string mime = "application/octet-stream";
    for (const auto& km : k_mime)
        if (format == km.f) mime = km.m;
    out.set("ok", true);
    out.set("format", format);
    out.set("mime", mime);
    if (has_alpha) out.set("has_alpha", true);
    if (animated) out.set("animated", true);
    if (icc) out.set("icc_present", true);
    *out_response_json = box::dup_cstr(out.dump());
    return *out_response_json ? BOX_OK : BOX_ERR_INTERNAL;
}

static const box::Module box_module_image_inspect = {
    "media.image.inspect",
    "media",
    "图片信息解析",
    R"([{"name":"b64","type":"string","multiline":true,"required":true}])",
    R"({"type":"json-tree"})",
    &invoke,
};

BOX_REGISTER_MODULE(box_module_image_inspect)

} // namespace

// codec.cpp —— base64 / hex / percent 编解码与 UTF-8 校验
#include <yc/yc_codec.h>

#include <string>

#include "../internal/yc_internal.h"

namespace {

using namespace yc;

const char kB64Std[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
const char kB64Url[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789-_";

int b64_value(unsigned char c) {
  if (c >= 'A' && c <= 'Z') return c - 'A';
  if (c >= 'a' && c <= 'z') return c - 'a' + 26;
  if (c >= '0' && c <= '9') return c - '0' + 52;
  if (c == '+' || c == '-') return 62;
  if (c == '/' || c == '_') return 63;
  return -1;
}

int hex_value(unsigned char c) {
  if (c >= '0' && c <= '9') return c - '0';
  if (c >= 'a' && c <= 'f') return c - 'a' + 10;
  if (c >= 'A' && c <= 'F') return c - 'A' + 10;
  return -1;
}

bool is_space(unsigned char c) { return c == ' ' || c == '\t' || c == '\r' || c == '\n' || c == '\f' || c == '\v'; }

bool check_in(const void* data, size_t len) { return data != nullptr || len == 0; }

}  // namespace

extern "C" {

YC_API int32_t YC_CALL yc_base64_encode(const void* data, size_t len, int32_t url_safe, int32_t pad,
                                        char** out, size_t* out_len) {
  return guarded("yc_base64_encode", [&]() -> int32_t {
    if (!out || !check_in(data, len)) return set_error(YC_E_INVALID_ARG, "yc_base64_encode: invalid argument");
    *out = nullptr;
    if (out_len) *out_len = 0;
    const char* tbl = url_safe ? kB64Url : kB64Std;
    const auto* p = static_cast<const unsigned char*>(data);
    std::string s;
    s.reserve((len + 2) / 3 * 4);
    size_t i = 0;
    for (; i + 3 <= len; i += 3) {
      const uint32_t v = (uint32_t(p[i]) << 16) | (uint32_t(p[i + 1]) << 8) | p[i + 2];
      s += tbl[(v >> 18) & 63];
      s += tbl[(v >> 12) & 63];
      s += tbl[(v >> 6) & 63];
      s += tbl[v & 63];
    }
    const size_t rest = len - i;
    if (rest == 1) {
      const uint32_t v = uint32_t(p[i]) << 16;
      s += tbl[(v >> 18) & 63];
      s += tbl[(v >> 12) & 63];
      if (pad) s += "==";
    } else if (rest == 2) {
      const uint32_t v = (uint32_t(p[i]) << 16) | (uint32_t(p[i + 1]) << 8);
      s += tbl[(v >> 18) & 63];
      s += tbl[(v >> 12) & 63];
      s += tbl[(v >> 6) & 63];
      if (pad) s += '=';
    }
    return dup_out_str(s, out, out_len);
  });
}

YC_API int32_t YC_CALL yc_base64_decode(const char* text, size_t len, void** out, size_t* out_len) {
  return guarded("yc_base64_decode", [&]() -> int32_t {
    if (!out) return set_error(YC_E_INVALID_ARG, "yc_base64_decode: out is NULL");
    *out = nullptr;
    if (out_len) *out_len = 0;
    len = resolve_len(text, len);
    if (!check_in(text, len)) return set_error(YC_E_INVALID_ARG, "yc_base64_decode: text is NULL");
    std::string bin;
    bin.reserve(len / 4 * 3 + 3);
    uint32_t acc = 0;
    int bits = 0;
    size_t sym = 0;      // 有效字母数
    size_t pad_cnt = 0;  // '=' 个数
    for (size_t i = 0; i < len; ++i) {
      const auto c = static_cast<unsigned char>(text[i]);
      if (is_space(c)) continue;
      if (c == '=') {
        ++pad_cnt;
        continue;
      }
      if (pad_cnt > 0) return set_error(YC_E_FORMAT, "yc_base64_decode: data after padding at %zu", i);
      const int v = b64_value(c);
      if (v < 0) return set_error(YC_E_FORMAT, "yc_base64_decode: invalid character at %zu", i);
      acc = (acc << 6) | static_cast<uint32_t>(v);
      bits += 6;
      ++sym;
      if (bits >= 8) {
        bits -= 8;
        bin += static_cast<char>((acc >> bits) & 0xFF);
      }
    }
    const size_t rem = sym % 4;
    if (rem == 1) return set_error(YC_E_FORMAT, "yc_base64_decode: truncated input");
    if (pad_cnt > 0 && ((sym + pad_cnt) % 4 != 0 || pad_cnt > 2))
      return set_error(YC_E_FORMAT, "yc_base64_decode: invalid padding");
    void* p = nullptr;
    const int32_t rc = dup_out(bin.data(), bin.size(), &p, out_len);
    if (rc == YC_OK) *out = p;
    return rc;
  });
}

YC_API int32_t YC_CALL yc_hex_encode(const void* data, size_t len, int32_t upper, char** out,
                                     size_t* out_len) {
  return guarded("yc_hex_encode", [&]() -> int32_t {
    if (!out || !check_in(data, len)) return set_error(YC_E_INVALID_ARG, "yc_hex_encode: invalid argument");
    *out = nullptr;
    if (out_len) *out_len = 0;
    const char* digits = upper ? "0123456789ABCDEF" : "0123456789abcdef";
    const auto* p = static_cast<const unsigned char*>(data);
    std::string s(len * 2, '\0');
    for (size_t i = 0; i < len; ++i) {
      s[i * 2] = digits[p[i] >> 4];
      s[i * 2 + 1] = digits[p[i] & 15];
    }
    return dup_out_str(s, out, out_len);
  });
}

YC_API int32_t YC_CALL yc_hex_decode(const char* text, size_t len, void** out, size_t* out_len) {
  return guarded("yc_hex_decode", [&]() -> int32_t {
    if (!out) return set_error(YC_E_INVALID_ARG, "yc_hex_decode: out is NULL");
    *out = nullptr;
    if (out_len) *out_len = 0;
    len = resolve_len(text, len);
    if (!check_in(text, len)) return set_error(YC_E_INVALID_ARG, "yc_hex_decode: text is NULL");
    if (len % 2 != 0) return set_error(YC_E_FORMAT, "yc_hex_decode: odd length %zu", len);
    std::string bin(len / 2, '\0');
    for (size_t i = 0; i < len; i += 2) {
      const int hi = hex_value(static_cast<unsigned char>(text[i]));
      const int lo = hex_value(static_cast<unsigned char>(text[i + 1]));
      if (hi < 0 || lo < 0) return set_error(YC_E_FORMAT, "yc_hex_decode: invalid character at %zu", hi < 0 ? i : i + 1);
      bin[i / 2] = static_cast<char>((hi << 4) | lo);
    }
    void* p = nullptr;
    const int32_t rc = dup_out(bin.data(), bin.size(), &p, out_len);
    if (rc == YC_OK) *out = p;
    return rc;
  });
}

YC_API int32_t YC_CALL yc_percent_encode(const char* text, size_t len, int32_t form, char** out,
                                         size_t* out_len) {
  return guarded("yc_percent_encode", [&]() -> int32_t {
    if (!out) return set_error(YC_E_INVALID_ARG, "yc_percent_encode: out is NULL");
    *out = nullptr;
    if (out_len) *out_len = 0;
    len = resolve_len(text, len);
    if (!check_in(text, len)) return set_error(YC_E_INVALID_ARG, "yc_percent_encode: text is NULL");
    static const char digits[] = "0123456789ABCDEF";
    std::string s;
    s.reserve(len * 3);
    for (size_t i = 0; i < len; ++i) {
      const auto c = static_cast<unsigned char>(text[i]);
      const bool keep = (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') ||
                        c == '-' || c == '.' || c == '_' || c == '~';
      if (keep) {
        s += static_cast<char>(c);
      } else if (form && c == ' ') {
        s += '+';
      } else {
        s += '%';
        s += digits[c >> 4];
        s += digits[c & 15];
      }
    }
    return dup_out_str(s, out, out_len);
  });
}

YC_API int32_t YC_CALL yc_percent_decode(const char* text, size_t len, int32_t form, char** out,
                                         size_t* out_len) {
  return guarded("yc_percent_decode", [&]() -> int32_t {
    if (!out) return set_error(YC_E_INVALID_ARG, "yc_percent_decode: out is NULL");
    *out = nullptr;
    if (out_len) *out_len = 0;
    len = resolve_len(text, len);
    if (!check_in(text, len)) return set_error(YC_E_INVALID_ARG, "yc_percent_decode: text is NULL");
    std::string s;
    s.reserve(len);
    for (size_t i = 0; i < len; ++i) {
      const char c = text[i];
      if (c == '%') {
        if (len - i < 3) {
          return set_error(YC_E_FORMAT, "yc_percent_decode: truncated escape at %zu", i);
        }
        const int hi = hex_value(static_cast<unsigned char>(text[i + 1]));
        const int lo = hex_value(static_cast<unsigned char>(text[i + 2]));
        if (hi < 0 || lo < 0) return set_error(YC_E_FORMAT, "yc_percent_decode: invalid escape at %zu", i);
        s += static_cast<char>((hi << 4) | lo);
        i += 2;
      } else if (form && c == '+') {
        s += ' ';
      } else {
        s += c;
      }
    }
    return dup_out_str(s, out, out_len);
  });
}

YC_API int32_t YC_CALL yc_utf8_validate(const char* text, size_t len, size_t* out_error_offset) {
  len = resolve_len(text, len);
  if (!check_in(text, len)) return set_error(YC_E_INVALID_ARG, "yc_utf8_validate: text is NULL");
  const auto* p = reinterpret_cast<const unsigned char*>(text);
  size_t i = 0;
  while (i < len) {
    const unsigned char c = p[i];
    size_t n = 0;
    uint32_t cp = 0;
    uint32_t min = 0;
    if (c < 0x80) {
      ++i;
      continue;
    } else if ((c & 0xE0) == 0xC0) {
      n = 1; cp = c & 0x1F; min = 0x80;
    } else if ((c & 0xF0) == 0xE0) {
      n = 2; cp = c & 0x0F; min = 0x800;
    } else if ((c & 0xF8) == 0xF0) {
      n = 3; cp = c & 0x07; min = 0x10000;
    } else {
      goto bad;
    }
    if (len - i <= n) goto bad;  // 后续字节不足
    for (size_t k = 1; k <= n; ++k) {
      if ((p[i + k] & 0xC0) != 0x80) goto bad;
      cp = (cp << 6) | (p[i + k] & 0x3F);
    }
    if (cp < min || cp > 0x10FFFF || (cp >= 0xD800 && cp <= 0xDFFF)) goto bad;
    i += n + 1;
  }
  if (out_error_offset) *out_error_offset = 0;
  return YC_OK;
bad:
  if (out_error_offset) *out_error_offset = i;
  return set_error(YC_E_FORMAT, "yc_utf8_validate: invalid UTF-8 at offset %zu", i);
}

}  // extern "C"

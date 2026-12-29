// codec/codec.cpp — common::codec 实现
#include "codec/codec.h"

#include <cstdint>

namespace common {
namespace codec {

namespace {

const char kB64Std[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
const char kB64Url[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789-_";

int B64Value(unsigned char c) {
  if (c >= 'A' && c <= 'Z') return c - 'A';
  if (c >= 'a' && c <= 'z') return c - 'a' + 26;
  if (c >= '0' && c <= '9') return c - '0' + 52;
  if (c == '+' || c == '-') return 62;
  if (c == '/' || c == '_') return 63;
  return -1;
}

int HexValue(unsigned char c) {
  if (c >= '0' && c <= '9') return c - '0';
  if (c >= 'a' && c <= 'f') return c - 'a' + 10;
  if (c >= 'A' && c <= 'F') return c - 'A' + 10;
  return -1;
}

bool IsSpace(unsigned char c) {
  return c == ' ' || c == '\t' || c == '\r' || c == '\n' || c == '\f' || c == '\v';
}

}  // namespace

std::string Base64Encode(const void* data, size_t len, bool url_safe, bool pad) {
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
  return s;
}

Status Base64Decode(std::string_view text, std::string* out) {
  if (!out) return MakeError(Errc::kInvalidArg, "out is null");
  std::string& bin = *out;
  bin.clear();
  bin.reserve(text.size() / 4 * 3 + 3);
  uint32_t acc = 0;
  int bits = 0;
  size_t sym = 0;      // 有效字母数
  size_t pad_cnt = 0;  // '=' 个数
  for (size_t i = 0; i < text.size(); ++i) {
    const auto c = static_cast<unsigned char>(text[i]);
    if (IsSpace(c)) continue;
    if (c == '=') {
      ++pad_cnt;
      continue;
    }
    if (pad_cnt > 0) return MakeError(Errc::kFormat, "data after padding at %zu", i);
    const int v = B64Value(c);
    if (v < 0) return MakeError(Errc::kFormat, "invalid character at %zu", i);
    acc = (acc << 6) | static_cast<uint32_t>(v);
    bits += 6;
    ++sym;
    if (bits >= 8) {
      bits -= 8;
      bin += static_cast<char>((acc >> bits) & 0xFF);
    }
  }
  const size_t rem = sym % 4;
  if (rem == 1) return MakeError(Errc::kFormat, "truncated input");
  if (pad_cnt > 0 && ((sym + pad_cnt) % 4 != 0 || pad_cnt > 2)) return MakeError(Errc::kFormat, "invalid padding");
  return Status::Ok();
}

std::string HexEncode(const void* data, size_t len, bool upper) {
  const char* digits = upper ? "0123456789ABCDEF" : "0123456789abcdef";
  const auto* p = static_cast<const unsigned char*>(data);
  std::string s(len * 2, '\0');
  for (size_t i = 0; i < len; ++i) {
    s[i * 2] = digits[p[i] >> 4];
    s[i * 2 + 1] = digits[p[i] & 15];
  }
  return s;
}

Status HexDecode(std::string_view text, std::string* out) {
  if (!out) return MakeError(Errc::kInvalidArg, "out is null");
  const size_t len = text.size();
  out->clear();
  if (len % 2 != 0) return MakeError(Errc::kFormat, "odd length %zu", len);
  out->assign(len / 2, '\0');
  for (size_t i = 0; i < len; i += 2) {
    const int hi = HexValue(static_cast<unsigned char>(text[i]));
    const int lo = HexValue(static_cast<unsigned char>(text[i + 1]));
    if (hi < 0 || lo < 0) return MakeError(Errc::kFormat, "invalid character at %zu", hi < 0 ? i : i + 1);
    (*out)[i / 2] = static_cast<char>((hi << 4) | lo);
  }
  return Status::Ok();
}

std::string PercentEncode(std::string_view text, bool form) {
  static const char digits[] = "0123456789ABCDEF";
  std::string s;
  s.reserve(text.size() * 3);
  for (const char ch : text) {
    const auto c = static_cast<unsigned char>(ch);
    const bool keep = (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '-' ||
                      c == '.' || c == '_' || c == '~';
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
  return s;
}

Status PercentDecode(std::string_view text, bool form, std::string* out) {
  if (!out) return MakeError(Errc::kInvalidArg, "out is null");
  const size_t len = text.size();
  std::string& s = *out;
  s.clear();
  s.reserve(len);
  for (size_t i = 0; i < len; ++i) {
    const char c = text[i];
    if (c == '%') {
      if (len - i < 3) return MakeError(Errc::kFormat, "truncated escape at %zu", i);
      const int hi = HexValue(static_cast<unsigned char>(text[i + 1]));
      const int lo = HexValue(static_cast<unsigned char>(text[i + 2]));
      if (hi < 0 || lo < 0) return MakeError(Errc::kFormat, "invalid escape at %zu", i);
      s += static_cast<char>((hi << 4) | lo);
      i += 2;
    } else if (form && c == '+') {
      s += ' ';
    } else {
      s += c;
    }
  }
  return Status::Ok();
}

Status ValidateUtf8(std::string_view text, size_t* error_offset) {
  const auto* p = reinterpret_cast<const unsigned char*>(text.data());
  const size_t len = text.size();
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
      break;
    }
    if (len - i <= n) break;  // 后续字节不足
    bool ok = true;
    for (size_t k = 1; k <= n; ++k) {
      if ((p[i + k] & 0xC0) != 0x80) {
        ok = false;
        break;
      }
      cp = (cp << 6) | (p[i + k] & 0x3F);
    }
    if (!ok || cp < min || cp > 0x10FFFF || (cp >= 0xD800 && cp <= 0xDFFF)) break;
    i += n + 1;
  }
  if (i >= len) {
    if (error_offset) *error_offset = 0;
    return Status::Ok();
  }
  if (error_offset) *error_offset = i;
  return MakeError(Errc::kFormat, "invalid UTF-8 at offset %zu", i);
}

}  // namespace codec
}  // namespace common

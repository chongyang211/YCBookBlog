// codec.cpp —— base64 / hex / percent 编解码与 UTF-8 校验（C ABI 薄转换）
//
// 算法在 packages/common_core/codec（common::codec）；本文件只做参数校验、
// Status → 错误码（详情补函数名前缀）与输出拷贝。
#include <yc/yc_codec.h>

#include <string>

#include "../internal/yc_internal.h"
#include "codec/codec.h"

namespace {

using namespace yc;
namespace codec = common::codec;

bool check_in(const void* data, size_t len) { return data != nullptr || len == 0; }

// 解码类接口的公共流程：清空输出 → 解析长度 → 调 core → 拷贝结果
template <typename Fn>
int32_t decode_to(const char* where, const char* text, size_t len, std::string* buf, Fn&& fn) {
  len = resolve_len(text, len);
  if (!check_in(text, len)) return set_error(YC_E_INVALID_ARG, "%s: text is NULL", where);
  return from_status(fn(as_view(text, len), buf), where);
}

}  // namespace

extern "C" {

YC_API int32_t YC_CALL yc_base64_encode(const void* data, size_t len, int32_t url_safe, int32_t pad,
                                        char** out, size_t* out_len) {
  return guarded("yc_base64_encode", [&]() -> int32_t {
    if (!out || !check_in(data, len)) return set_error(YC_E_INVALID_ARG, "yc_base64_encode: invalid argument");
    *out = nullptr;
    if (out_len) *out_len = 0;
    return dup_out_str(codec::Base64Encode(data, len, url_safe != 0, pad != 0), out, out_len);
  });
}

YC_API int32_t YC_CALL yc_base64_decode(const char* text, size_t len, void** out, size_t* out_len) {
  return guarded("yc_base64_decode", [&]() -> int32_t {
    if (!out) return set_error(YC_E_INVALID_ARG, "yc_base64_decode: out is NULL");
    *out = nullptr;
    if (out_len) *out_len = 0;
    std::string bin;
    const int32_t rc = decode_to("yc_base64_decode", text, len, &bin,
                                 [](std::string_view v, std::string* o) { return codec::Base64Decode(v, o); });
    if (rc != YC_OK) return rc;
    return dup_out(bin.data(), bin.size(), out, out_len);
  });
}

YC_API int32_t YC_CALL yc_hex_encode(const void* data, size_t len, int32_t upper, char** out,
                                     size_t* out_len) {
  return guarded("yc_hex_encode", [&]() -> int32_t {
    if (!out || !check_in(data, len)) return set_error(YC_E_INVALID_ARG, "yc_hex_encode: invalid argument");
    *out = nullptr;
    if (out_len) *out_len = 0;
    return dup_out_str(codec::HexEncode(data, len, upper != 0), out, out_len);
  });
}

YC_API int32_t YC_CALL yc_hex_decode(const char* text, size_t len, void** out, size_t* out_len) {
  return guarded("yc_hex_decode", [&]() -> int32_t {
    if (!out) return set_error(YC_E_INVALID_ARG, "yc_hex_decode: out is NULL");
    *out = nullptr;
    if (out_len) *out_len = 0;
    std::string bin;
    const int32_t rc = decode_to("yc_hex_decode", text, len, &bin,
                                 [](std::string_view v, std::string* o) { return codec::HexDecode(v, o); });
    if (rc != YC_OK) return rc;
    return dup_out(bin.data(), bin.size(), out, out_len);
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
    return dup_out_str(codec::PercentEncode(as_view(text, len), form != 0), out, out_len);
  });
}

YC_API int32_t YC_CALL yc_percent_decode(const char* text, size_t len, int32_t form, char** out,
                                         size_t* out_len) {
  return guarded("yc_percent_decode", [&]() -> int32_t {
    if (!out) return set_error(YC_E_INVALID_ARG, "yc_percent_decode: out is NULL");
    *out = nullptr;
    if (out_len) *out_len = 0;
    std::string s;
    const bool f = form != 0;
    const int32_t rc = decode_to("yc_percent_decode", text, len, &s, [f](std::string_view v, std::string* o) {
      return codec::PercentDecode(v, f, o);
    });
    if (rc != YC_OK) return rc;
    return dup_out_str(s, out, out_len);
  });
}

YC_API int32_t YC_CALL yc_utf8_validate(const char* text, size_t len, size_t* out_error_offset) {
  return guarded("yc_utf8_validate", [&]() -> int32_t {
    len = resolve_len(text, len);
    if (!check_in(text, len)) return set_error(YC_E_INVALID_ARG, "yc_utf8_validate: text is NULL");
    size_t off = 0;
    const common::Status st = codec::ValidateUtf8(as_view(text, len), &off);
    if (out_error_offset) *out_error_offset = off;
    return from_status(st, "yc_utf8_validate");
  });
}

}  // extern "C"

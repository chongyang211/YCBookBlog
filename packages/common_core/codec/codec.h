// ============================================================================
// codec/codec.h — common::codec 文本编解码：base64 / hex / percent + UTF-8 校验
//
// 功能：二进制与文本互转，纯函数、无全局状态、线程安全
// 使用场景：URL 参数拼装、摘要转十六进制、PEM/JWT 片段解码、外部输入 UTF-8 校验
// 约定：编码永不失败（只可能抛 std::bad_alloc）；解码失败返回 Errc::kFormat，
//       out 内容不确定；message 不带函数名前缀，由调用方按需补充
// ============================================================================
#ifndef COMMON_CODEC_CODEC_H_
#define COMMON_CODEC_CODEC_H_

#include <cstddef>
#include <string>
#include <string_view>

#include "base/status.h"

namespace common {
namespace codec {

// url_safe=true 使用 "-_" 字母表；pad=true 输出 '=' 填充
std::string Base64Encode(const void* data, size_t len, bool url_safe = false, bool pad = true);

// 同时接受标准与 url-safe 字母表，填充可省略，忽略空白字符（便于解析 PEM）
Status Base64Decode(std::string_view text, std::string* out);

std::string HexEncode(const void* data, size_t len, bool upper = false);

// 大小写均可；奇数长度或非 hex 字符返回 kFormat
Status HexDecode(std::string_view text, std::string* out);

// 保留 A-Z a-z 0-9 - . _ ~，其余字节编码为 %XX（大写）；
// form=true 时按 application/x-www-form-urlencoded：空格编码为 '+'
std::string PercentEncode(std::string_view text, bool form = false);

// form=true 时 '+' 解码为空格；非法 %XX 返回 kFormat
Status PercentDecode(std::string_view text, bool form, std::string* out);

// 严格 UTF-8 校验（拒绝过长编码、代理区、超出 U+10FFFF）；
// 非法时返回 kFormat，error_offset（可为 nullptr）给出首个非法字节偏移，合法时置 0
Status ValidateUtf8(std::string_view text, size_t* error_offset = nullptr);

}  // namespace codec
}  // namespace common

#endif  // COMMON_CODEC_CODEC_H_

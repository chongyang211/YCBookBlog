// yc_internal.h —— 库内部公共设施（不对外安装）
//
// 分层：本库（common_abi）只做 C ABI 薄转换，全部业务逻辑在 packages/common_core
// 的 C++ 模块里（common::codec / digest / Executor / KvStore / JobScheduler /
// TopicBus / ByteCache、clog::LogEngine）。每个 yc_* 函数只负责：
//   参数校验 → 结构体版本协商 → 调 core → Status 转错误码 → 输出拷贝到库分配的内存。
//
// 1. 错误边界：guarded() 把 C++ 异常转换为错误码，保证异常不穿出 C ABI；
// 2. 线程局部错误详情：set_error() 写入，yc_last_error_message() 读取；
//    from_status() 把 core 的 common::Status 转成 "<函数名>: <详情>"；
// 3. 结构体版本协商：read_config() 按 struct_size 拷贝入参，缺失字段保留默认值；
// 4. 输出缓冲：dup_out() 用库分配器复制数据并补一个 NUL。
#ifndef YC_INTERNAL_H
#define YC_INTERNAL_H

#include <yc/yc_types.h>

#include <cstdarg>
#include <cstddef>
#include <cstdlib>
#include <cstring>
#include <new>
#include <string>
#include <string_view>

#include "base/status.h"

#ifndef YC_HAS_THREADS
#define YC_HAS_THREADS 1
#endif
#ifndef YC_HAS_MEDIA
#define YC_HAS_MEDIA 0
#endif
#ifndef YC_HAS_CURL
#define YC_HAS_CURL 0
#endif

namespace common {
class Executor;
}
struct yc_executor;

namespace yc {

// yc_executor 句柄 → core 执行器（executor.cpp 定义；NULL 返回 nullptr）。
// bus / scheduler 用它把 C 句柄交给 common::TopicBus / JobScheduler
common::Executor* unwrap_executor(yc_executor* ex);

// 写入本线程错误详情并返回 code，便于 `return set_error(YC_E_IO, "...")`
int32_t set_error(int32_t code, const char* fmt, ...)
#if defined(__GNUC__) || defined(__clang__)
    // mingw 下 printf 为 ANSI 版（__USE_MINGW_ANSI_STDIO），格式检查按 gnu_printf 才接受 %zu
#  if defined(__MINGW32__) || defined(__MINGW64__)
    __attribute__((format(gnu_printf, 2, 3)))
#  else
    __attribute__((format(printf, 2, 3)))
#  endif
#endif
    ;

// 异常边界。F 返回 int32_t。
template <typename F>
int32_t guarded(const char* where, F&& f) noexcept {
  try {
    return f();
  } catch (const std::bad_alloc&) {
    return set_error(YC_E_NO_MEMORY, "%s: out of memory", where);
  } catch (const std::exception& e) {
    return set_error(YC_E_INTERNAL, "%s: %s", where, e.what());
  } catch (...) {
    return set_error(YC_E_INTERNAL, "%s: unknown exception", where);
  }
}

// 无返回值版本：吞掉异常，只记录错误详情
template <typename F>
void guarded_void(const char* where, F&& f) noexcept {
  (void)guarded(where, [&]() -> int32_t {
    f();
    return YC_OK;
  });
}

// 按 struct_size 读取入参结构体：dst 先由 init 填默认值，再覆盖调用方提供的部分。
// min_size 为该结构体首个发布版本的尺寸，小于它视为非法。
template <typename T>
int32_t read_config(const T* src, T* dst, size_t min_size, const char* where) {
  if (!src) return YC_OK;  // NULL 表示全部用默认值
  const uint32_t n = src->struct_size;
  if (n < min_size) return set_error(YC_E_INVALID_ARG, "%s: struct_size %u too small", where, n);
  const size_t copy = n < sizeof(T) ? n : sizeof(T);
  std::memcpy(static_cast<void*>(dst), static_cast<const void*>(src), copy);
  dst->struct_size = static_cast<uint32_t>(sizeof(T));
  return YC_OK;
}

// 写输出结构体：最多写调用方声明的 struct_size 字节
template <typename T>
int32_t write_out(const T& value, T* out, size_t min_size, const char* where) {
  if (!out) return set_error(YC_E_INVALID_ARG, "%s: out is NULL", where);
  const uint32_t n = out->struct_size;
  if (n < min_size) return set_error(YC_E_INVALID_ARG, "%s: out struct_size %u too small", where, n);
  const size_t copy = n < sizeof(T) ? n : sizeof(T);
  T tmp = value;
  tmp.struct_size = static_cast<uint32_t>(copy);
  std::memcpy(static_cast<void*>(out), static_cast<const void*>(&tmp), copy);
  return YC_OK;
}

// 复制到库分配的缓冲区，末尾额外补 NUL
inline int32_t dup_out(const void* data, size_t len, void** out, size_t* out_len) {
  char* p = static_cast<char*>(std::malloc(len + 1));
  if (!p) return set_error(YC_E_NO_MEMORY, "out of memory (%zu bytes)", len);
  if (len) std::memcpy(p, data, len);
  p[len] = '\0';
  *out = p;
  if (out_len) *out_len = len;
  return YC_OK;
}

inline int32_t dup_out_str(const std::string& s, char** out, size_t* out_len) {
  void* p = nullptr;
  const int32_t rc = dup_out(s.data(), s.size(), &p, out_len);
  if (rc == YC_OK) *out = static_cast<char*>(p);
  return rc;
}

// (指针, 长度) 入参的长度解析
inline size_t resolve_len(const char* text, size_t len) {
  return len == YC_NUL_TERMINATED ? (text ? std::strlen(text) : 0) : len;
}

// (指针, 长度) → string_view；调用方已保证 text 非空或 len 为 0
inline std::string_view as_view(const void* data, size_t len) {
  return len ? std::string_view(static_cast<const char*>(data), len) : std::string_view();
}

// core 的 Status 转错误码：成功返回 YC_OK；失败写入 "<where>: <详情>" 并返回对应 YC_E_*
// （common::Errc 的数值与 YC_E_* 一一对应）
inline int32_t from_status(const common::Status& st, const char* where) {
  if (st.ok()) return YC_OK;
  const int32_t code = static_cast<int32_t>(st.code());
  if (st.message().empty()) return set_error(code, "%s: %s", where, common::ErrcName(st.code()));
  return set_error(code, "%s: %s", where, st.message().c_str());
}

}  // namespace yc

#endif  // YC_INTERNAL_H

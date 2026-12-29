// base.cpp —— 版本、能力查询、错误描述、内存
#include <yc/yc_base.h>
#include <yc/yc_log.h>

#include <cstdio>
#include <string>

#include "../internal/yc_internal.h"

namespace yc {

namespace {
thread_local std::string t_last_error;
}

int32_t set_error(int32_t code, const char* fmt, ...) {
  char buf[512];
  va_list ap;
  va_start(ap, fmt);
  const int n = std::vsnprintf(buf, sizeof(buf), fmt, ap);
  va_end(ap);
  try {
    if (n >= 0) t_last_error.assign(buf, static_cast<size_t>(n) < sizeof(buf) ? static_cast<size_t>(n) : sizeof(buf) - 1);
  } catch (...) {
    // 内存不足时保留旧内容，错误码仍然正确返回
  }
  return code;
}

void report_callback_exception(const char* where) noexcept {
  yc_log_writef(YC_LOG_ERROR, "yc", nullptr, 0, "exception thrown from host callback in %s", where);
}

}  // namespace yc

#ifndef YC_VERSION_OVERRIDE_STRING
#define YC_VERSION_OVERRIDE_STRING YC_VERSION_STRING
#endif

#define YC_STR2(x) #x
#define YC_STR(x) YC_STR2(x)

extern "C" {

YC_API const char* YC_CALL yc_version_string(void) {
  return "yc_common " YC_VERSION_OVERRIDE_STRING " (abi " YC_STR(YC_ABI_VERSION_MAJOR) "." YC_STR(
      YC_ABI_VERSION_MINOR) ")";
}

YC_API uint32_t YC_CALL yc_abi_version(void) { return YC_ABI_VERSION; }

YC_API int32_t YC_CALL yc_has_feature(const char* name) {
  if (!name) return 0;
  const std::string n(name);
  if (n == "threads") return YC_HAS_THREADS ? 1 : 0;
  if (n == "media") return YC_HAS_MEDIA ? 1 : 0;
  if (n == "curl") return YC_HAS_CURL ? 1 : 0;
  return 0;
}

YC_API const char* YC_CALL yc_error_name(int32_t code) {
  switch (code) {
    case YC_OK: return "YC_OK";
    case YC_E_INVALID_ARG: return "YC_E_INVALID_ARG";
    case YC_E_NOT_FOUND: return "YC_E_NOT_FOUND";
    case YC_E_IO: return "YC_E_IO";
    case YC_E_NO_MEMORY: return "YC_E_NO_MEMORY";
    case YC_E_STATE: return "YC_E_STATE";
    case YC_E_UNSUPPORTED: return "YC_E_UNSUPPORTED";
    case YC_E_TIMEOUT: return "YC_E_TIMEOUT";
    case YC_E_CANCELLED: return "YC_E_CANCELLED";
    case YC_E_BUSY: return "YC_E_BUSY";
    case YC_E_BUFFER_TOO_SMALL: return "YC_E_BUFFER_TOO_SMALL";
    case YC_E_FORMAT: return "YC_E_FORMAT";
    case YC_E_NETWORK: return "YC_E_NETWORK";
    case YC_E_INTERNAL: return "YC_E_INTERNAL";
    default: return "YC_E_UNKNOWN";
  }
}

YC_API const char* YC_CALL yc_error_message(int32_t code) {
  switch (code) {
    case YC_OK: return "成功";
    case YC_E_INVALID_ARG: return "参数非法";
    case YC_E_NOT_FOUND: return "不存在";
    case YC_E_IO: return "读写失败";
    case YC_E_NO_MEMORY: return "内存不足";
    case YC_E_STATE: return "当前状态不允许该操作";
    case YC_E_UNSUPPORTED: return "当前构建不支持该能力";
    case YC_E_TIMEOUT: return "超时";
    case YC_E_CANCELLED: return "已取消";
    case YC_E_BUSY: return "资源忙或队列已满";
    case YC_E_BUFFER_TOO_SMALL: return "缓冲区不足";
    case YC_E_FORMAT: return "数据格式错误";
    case YC_E_NETWORK: return "网络错误";
    case YC_E_INTERNAL: return "内部错误";
    default: return "未知错误";
  }
}

YC_API const char* YC_CALL yc_last_error_message(void) { return yc::t_last_error.c_str(); }

YC_API void* YC_CALL yc_alloc(size_t size) { return std::malloc(size ? size : 1); }

YC_API void YC_CALL yc_free(void* p) { std::free(p); }

}  // extern "C"

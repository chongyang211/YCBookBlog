// ============================================================================
// base/status.h — common::base 统一错误码与 Status
//
// 功能：新增模块（codec / digest / executor / kv / JobScheduler / TopicBus /
//       ByteCache）统一用 Status 返回“错误码 + 可读详情”，不抛异常表达业务失败
// 使用场景：C++ 宿主直接判断 st.ok()；C ABI 层（common_abi）把 code 原样转成
//       int32_t 错误码、把 message 写进线程局部错误详情
// 关系：Errc 的数值与 common_abi 的 YC_E_*（yc_types.h）一一对应，只追加不改值
// ============================================================================
#ifndef COMMON_BASE_STATUS_H_
#define COMMON_BASE_STATUS_H_

#include <cstdint>
#include <string>
#include <utility>

#if defined(__GNUC__) || defined(__clang__)
// mingw 下 printf 被重定向到 ANSI 版（__USE_MINGW_ANSI_STDIO），格式检查要按 gnu_printf 做才能接受 %zu
#if defined(__MINGW32__) || defined(__MINGW64__)
#define COMMON_PRINTF_FMT(fmt_idx, arg_idx) __attribute__((format(gnu_printf, fmt_idx, arg_idx)))
#else
#define COMMON_PRINTF_FMT(fmt_idx, arg_idx) __attribute__((format(printf, fmt_idx, arg_idx)))
#endif
#else
#define COMMON_PRINTF_FMT(fmt_idx, arg_idx)
#endif

namespace common {

// 错误码：0 成功，负数失败
enum class Errc : int32_t {
  kOk = 0,
  kInvalidArg = -1,      // 参数非法
  kNotFound = -2,        // 键、任务、订阅、文件不存在
  kIo = -3,              // 文件读写失败
  kNoMemory = -4,        // 内存不足
  kState = -5,           // 当前状态不允许：已关闭、已占用、正在执行
  kUnsupported = -6,     // 当前构建未启用该能力
  kTimeout = -7,         // 超时
  kCancelled = -8,       // 被取消
  kBusy = -9,            // 资源忙或队列已满
  kBufferTooSmall = -10, // 调用方缓冲区不足
  kFormat = -11,         // 数据格式错误：解析失败、文件损坏
  kNetwork = -12,        // 网络层失败
  kInternal = -99,       // 内部错误
};

// 错误码名称，如 "kNotFound"
const char* ErrcName(Errc code);

// 操作结果：默认构造即成功；失败时带错误码与详情
class Status {
 public:
  Status() = default;
  Status(Errc code, std::string message) : code_(code), message_(std::move(message)) {}

  static Status Ok() { return Status(); }

  bool ok() const { return code_ == Errc::kOk; }
  explicit operator bool() const { return ok(); }
  Errc code() const { return code_; }
  const std::string& message() const { return message_; }

  // "kNotFound: key not found"，成功返回 "kOk"
  std::string ToString() const;

 private:
  Errc code_ = Errc::kOk;
  std::string message_;
};

// printf 风格构造失败的 Status
Status MakeError(Errc code, const char* fmt, ...) COMMON_PRINTF_FMT(2, 3);

}  // namespace common

#endif  // COMMON_BASE_STATUS_H_

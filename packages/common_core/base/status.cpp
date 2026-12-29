// base/status.cpp — common::base Status 实现
#include "base/status.h"

#include <cstdarg>
#include <cstdio>

namespace common {

const char* ErrcName(Errc code) {
  switch (code) {
    case Errc::kOk: return "kOk";
    case Errc::kInvalidArg: return "kInvalidArg";
    case Errc::kNotFound: return "kNotFound";
    case Errc::kIo: return "kIo";
    case Errc::kNoMemory: return "kNoMemory";
    case Errc::kState: return "kState";
    case Errc::kUnsupported: return "kUnsupported";
    case Errc::kTimeout: return "kTimeout";
    case Errc::kCancelled: return "kCancelled";
    case Errc::kBusy: return "kBusy";
    case Errc::kBufferTooSmall: return "kBufferTooSmall";
    case Errc::kFormat: return "kFormat";
    case Errc::kNetwork: return "kNetwork";
    case Errc::kInternal: return "kInternal";
  }
  return "kUnknown";
}

std::string Status::ToString() const {
  if (ok()) return "kOk";
  return message_.empty() ? std::string(ErrcName(code_)) : std::string(ErrcName(code_)) + ": " + message_;
}

Status MakeError(Errc code, const char* fmt, ...) {
  char buf[512];
  va_list ap;
  va_start(ap, fmt);
  va_list ap2;
  va_copy(ap2, ap);
  const int n = std::vsnprintf(buf, sizeof(buf), fmt, ap);
  va_end(ap);
  std::string msg;
  if (n < 0) {
    msg = "(error message format failed)";
  } else if (static_cast<size_t>(n) < sizeof(buf)) {
    msg.assign(buf, static_cast<size_t>(n));
  } else {
    msg.resize(static_cast<size_t>(n) + 1);
    std::vsnprintf(&msg[0], msg.size(), fmt, ap2);
    msg.resize(static_cast<size_t>(n));
  }
  va_end(ap2);
  return Status(code, std::move(msg));
}

}  // namespace common

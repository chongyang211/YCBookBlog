// base/platform.cpp — common::base 平台差异实现（文件、时间、线程）
#include "base/platform.h"

#include <chrono>
#include <ctime>
#include <filesystem>
#include <system_error>
#include <thread>

#if defined(_WIN32)
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <io.h>
#include <windows.h>
#else
#include <pthread.h>
#include <unistd.h>
#if defined(__linux__) || defined(__ANDROID__)
#include <sys/syscall.h>
#endif
#endif

namespace fs = std::filesystem;

namespace common {
namespace platform {

namespace {

#if defined(_WIN32)
std::wstring widen(const std::string& s) {
  if (s.empty()) return std::wstring();
  const int n = MultiByteToWideChar(CP_UTF8, 0, s.data(), static_cast<int>(s.size()), nullptr, 0);
  std::wstring w(static_cast<size_t>(n), L'\0');
  MultiByteToWideChar(CP_UTF8, 0, s.data(), static_cast<int>(s.size()), &w[0], n);
  return w;
}
#endif

}  // namespace

fs::path to_path(const std::string& s) {
#if defined(_WIN32)
  return fs::path(widen(s));
#else
  return fs::path(s);
#endif
}

std::string from_path(const fs::path& p) {
#if defined(_WIN32)
  const std::wstring w = p.wstring();
  if (w.empty()) return std::string();
  const int n = WideCharToMultiByte(CP_UTF8, 0, w.data(), static_cast<int>(w.size()), nullptr, 0,
                                    nullptr, nullptr);
  std::string s(static_cast<size_t>(n), '\0');
  WideCharToMultiByte(CP_UTF8, 0, w.data(), static_cast<int>(w.size()), &s[0], n, nullptr, nullptr);
  return s;
#else
  return p.string();
#endif
}


std::FILE* fopen_utf8(const std::string& path, const char* mode) {
#if defined(_WIN32)
  return _wfopen(widen(path).c_str(), widen(mode).c_str());
#else
  return std::fopen(path.c_str(), mode);
#endif
}

bool make_dirs(const std::string& dir) {
  if (dir.empty()) return true;
  std::error_code ec;
  const fs::path p = to_path(dir);
  if (fs::is_directory(p, ec)) return true;
  fs::create_directories(p, ec);
  return fs::is_directory(p, ec);
}

std::string parent_dir(const std::string& path) {
  return from_path(to_path(path).parent_path());
}

bool file_exists(const std::string& path) {
  std::error_code ec;
  return fs::exists(to_path(path), ec);
}

bool remove_file(const std::string& path) {
  std::error_code ec;
  return fs::remove(to_path(path), ec);
}

bool replace_file(const std::string& from, const std::string& to) {
#if defined(_WIN32)
  return MoveFileExW(widen(from).c_str(), widen(to).c_str(),
                     MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH) != 0;
#else
  return std::rename(from.c_str(), to.c_str()) == 0;
#endif
}

bool fsync_file(std::FILE* f) {
  if (!f) return false;
  if (std::fflush(f) != 0) return false;
#if defined(_WIN32)
  return _commit(_fileno(f)) == 0;
#elif defined(__EMSCRIPTEN__)
  return true;
#else
  return ::fsync(fileno(f)) == 0;
#endif
}

bool truncate_file(const std::string& path, uint64_t size) {
  std::error_code ec;
  fs::resize_file(to_path(path), size, ec);
  return !ec;
}

std::string normalize_path(const std::string& path) {
  std::error_code ec;
  fs::path p = fs::weakly_canonical(to_path(path), ec);
  if (ec) p = fs::absolute(to_path(path), ec);
  std::string s = from_path(p.lexically_normal());
  while (s.size() > 1 && (s.back() == '/' || s.back() == '\\')) s.pop_back();
  return s;
}

int64_t wall_ms() {
  using namespace std::chrono;
  return duration_cast<milliseconds>(system_clock::now().time_since_epoch()).count();
}

int64_t steady_ms() {
  using namespace std::chrono;
  return duration_cast<milliseconds>(steady_clock::now().time_since_epoch()).count();
}

void format_local_time(int64_t unix_ms, char* buf, size_t cap) {
  const std::time_t secs = static_cast<std::time_t>(unix_ms / 1000);
  const int ms = static_cast<int>(unix_ms % 1000);
  std::tm tm{};
#if defined(_WIN32)
  localtime_s(&tm, &secs);
#else
  localtime_r(&secs, &tm);
#endif
  std::snprintf(buf, cap, "%04d-%02d-%02d %02d:%02d:%02d.%03d", tm.tm_year + 1900, tm.tm_mon + 1,
                tm.tm_mday, tm.tm_hour, tm.tm_min, tm.tm_sec, ms < 0 ? 0 : ms);
}

uint64_t current_thread_id() {
#if defined(_WIN32)
  return static_cast<uint64_t>(GetCurrentThreadId());
#elif defined(__APPLE__)
  uint64_t tid = 0;
  pthread_threadid_np(nullptr, &tid);
  return tid;
#elif defined(__linux__) || defined(__ANDROID__)
  return static_cast<uint64_t>(::syscall(SYS_gettid));
#else
  return static_cast<uint64_t>(std::hash<std::thread::id>()(std::this_thread::get_id()));
#endif
}

void set_current_thread_name(const std::string& name) {
#if defined(_WIN32)
  // SetThreadDescription 自 Windows 10 1607 提供，动态查找以兼容旧系统与 mingw
  using SetDesc = HRESULT(WINAPI*)(HANDLE, PCWSTR);
  static SetDesc fn = reinterpret_cast<SetDesc>(
      reinterpret_cast<void*>(GetProcAddress(GetModuleHandleW(L"kernel32.dll"), "SetThreadDescription")));
  if (fn) fn(GetCurrentThread(), widen(name).c_str());
#elif defined(__APPLE__)
  pthread_setname_np(name.substr(0, 63).c_str());
#elif defined(__linux__) || defined(__ANDROID__)
  pthread_setname_np(pthread_self(), name.substr(0, 15).c_str());  // Linux 上限 16 字节含 NUL
#else
  (void)name;
#endif
}

int cpu_count() {
  const unsigned n = std::thread::hardware_concurrency();
  return n == 0 ? 2 : static_cast<int>(n);
}

}  // namespace platform
}  // namespace common

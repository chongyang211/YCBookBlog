// ============================================================================
// base/platform.h — common::platform 平台差异封装（文件、时间、线程）
//
// 功能：把 Windows / POSIX 的文件、时钟、线程命名差异收敛成一组函数
// 使用场景：kv 持久化、日志文件 sink、执行器线程命名等需要跨平台的地方
// 约定：所有路径参数都是 UTF-8；Windows 上内部转宽字符调用 W 版本 API，
//       中文路径可直接使用
// ============================================================================
#ifndef COMMON_BASE_PLATFORM_H_
#define COMMON_BASE_PLATFORM_H_

#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <string>

namespace common {
namespace platform {

// UTF-8 字符串与 std::filesystem::path 互转（Windows 上经宽字符）
std::filesystem::path to_path(const std::string& utf8);
std::string from_path(const std::filesystem::path& p);

// 打开文件，mode 同 fopen
std::FILE* fopen_utf8(const std::string& path, const char* mode);

// 递归创建目录；已存在视为成功
bool make_dirs(const std::string& dir);

// 父目录（不含末尾分隔符），没有父目录时返回空串
std::string parent_dir(const std::string& path);

bool file_exists(const std::string& path);
bool remove_file(const std::string& path);

// 用 from 原子替换 to（to 可以不存在）
bool replace_file(const std::string& from, const std::string& to);

// 把 FILE 缓冲与系统缓冲都刷到磁盘
bool fsync_file(std::FILE* f);

// 截断文件到指定长度
bool truncate_file(const std::string& path, uint64_t size);

// 规范化路径，用于判断“是否同一目录”
std::string normalize_path(const std::string& path);

// 时间
int64_t wall_ms();    // Unix 毫秒
int64_t steady_ms();  // 单调时钟毫秒
// 本地时间格式化为 "YYYY-MM-DD HH:MM:SS.mmm"
void format_local_time(int64_t unix_ms, char* buf, size_t cap);

// 线程
uint64_t current_thread_id();
void set_current_thread_name(const std::string& name);
int cpu_count();

}  // namespace platform
}  // namespace common

#endif  // COMMON_BASE_PLATFORM_H_

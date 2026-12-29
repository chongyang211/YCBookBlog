// test_util.h —— 测试辅助：临时目录、库内存守卫
#ifndef YC_TEST_UTIL_H
#define YC_TEST_UTIL_H

#include <yc/yc_common.h>

#include <atomic>
#include <chrono>
#include <filesystem>
#include <random>
#include <string>

namespace yc_test {

// 自动清理的临时目录
class TempDir {
 public:
  TempDir() {
    std::random_device rd;
    const auto tick = std::chrono::steady_clock::now().time_since_epoch().count();
    path_ = (std::filesystem::temp_directory_path() /
             ("yc_test_" + std::to_string(rd()) + "_" + std::to_string(tick)))
                .string();
    std::filesystem::create_directories(path_);
  }
  ~TempDir() {
    std::error_code ec;
    std::filesystem::remove_all(path_, ec);
  }
  const std::string& path() const { return path_; }
  std::string file(const std::string& name) const { return (std::filesystem::path(path_) / name).string(); }

 private:
  std::string path_;
};

// 计数型回调辅助
struct Counter {
  std::atomic<int> n{0};
  static void YC_CALL inc(void* u) { static_cast<Counter*>(u)->n++; }
};

}  // namespace yc_test

#endif

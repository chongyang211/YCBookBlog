// yc_test.h —— 极简单头文件测试框架（零外部依赖）
//
//   YC_TEST(suite, name) { YC_EXPECT_EQ(1 + 1, 2); }
//   int main(int argc, char** argv) { return yc_test::run_all(argc, argv); }
//
// 运行参数：可传一个子串过滤用例名（如 "kv."）。
// 失败时打印 文件:行 与期望/实际值，进程以失败用例数作为退出码。
#ifndef YC_TEST_H
#define YC_TEST_H

#include <chrono>
#include <cstdio>
#include <cstring>
#include <functional>
#include <sstream>
#include <string>
#include <thread>
#include <vector>

namespace yc_test {

struct Case {
  const char* suite;
  const char* name;
  void (*fn)();
};

inline std::vector<Case>& registry() {
  static std::vector<Case> r;
  return r;
}

inline int& failures_in_case() {
  static int n = 0;
  return n;
}

struct Registrar {
  Registrar(const char* s, const char* n, void (*f)()) { registry().push_back({s, n, f}); }
};

template <typename T>
std::string to_str(const T& v) {
  std::ostringstream os;
  os << v;
  return os.str();
}
inline std::string to_str(const std::string& v) { return "\"" + v + "\""; }
inline std::string to_str(const char* v) { return v ? "\"" + std::string(v) + "\"" : "(null)"; }
inline std::string to_str(std::nullptr_t) { return "nullptr"; }

inline void fail(const char* file, int line, const std::string& msg) {
  ++failures_in_case();
  std::fprintf(stderr, "    FAIL %s:%d: %s\n", file, line, msg.c_str());
}

// 在 timeout_ms 内轮询条件
inline bool wait_until(const std::function<bool()>& pred, int timeout_ms = 3000) {
  const auto end = std::chrono::steady_clock::now() + std::chrono::milliseconds(timeout_ms);
  while (std::chrono::steady_clock::now() < end) {
    if (pred()) return true;
    std::this_thread::sleep_for(std::chrono::milliseconds(2));
  }
  return pred();
}

inline int run_all(int argc, char** argv) {
  const char* filter = argc > 1 ? argv[1] : nullptr;
  int failed = 0, ran = 0;
  for (const Case& c : registry()) {
    const std::string full = std::string(c.suite) + "." + c.name;
    if (filter && full.find(filter) == std::string::npos) continue;
    ++ran;
    failures_in_case() = 0;
    const auto t0 = std::chrono::steady_clock::now();
    try {
      c.fn();
    } catch (const std::exception& e) {
      fail(__FILE__, __LINE__, std::string("uncaught exception: ") + e.what());
    } catch (...) {
      fail(__FILE__, __LINE__, "uncaught unknown exception");
    }
    const auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - t0).count();
    if (failures_in_case() == 0) {
      std::printf("[  OK  ] %s (%lld ms)\n", full.c_str(), static_cast<long long>(ms));
    } else {
      std::printf("[ FAIL ] %s\n", full.c_str());
      ++failed;
    }
  }
  std::printf("\n%d/%d passed\n", ran - failed, ran);
  return failed;
}

}  // namespace yc_test

#define YC_TEST(suite, name)                                                  \
  static void yc_test_##suite##_##name();                                     \
  static ::yc_test::Registrar yc_test_reg_##suite##_##name(#suite, #name,     \
                                                            &yc_test_##suite##_##name); \
  static void yc_test_##suite##_##name()

#define YC_EXPECT_TRUE(c) \
  do { if (!(c)) ::yc_test::fail(__FILE__, __LINE__, "expected true: " #c); } while (0)
#define YC_EXPECT_FALSE(c) \
  do { if (c) ::yc_test::fail(__FILE__, __LINE__, "expected false: " #c); } while (0)
#define YC_EXPECT_OP(a, op, b)                                                         \
  do {                                                                                 \
    const auto& yc_a_ = (a);                                                           \
    const auto& yc_b_ = (b);                                                           \
    if (!(yc_a_ op yc_b_))                                                             \
      ::yc_test::fail(__FILE__, __LINE__, std::string(#a " " #op " " #b "  (") +       \
                                              ::yc_test::to_str(yc_a_) + " vs " +      \
                                              ::yc_test::to_str(yc_b_) + ")");         \
  } while (0)
#define YC_EXPECT_EQ(a, b) YC_EXPECT_OP(a, ==, b)
#define YC_EXPECT_NE(a, b) YC_EXPECT_OP(a, !=, b)
#define YC_EXPECT_LT(a, b) YC_EXPECT_OP(a, <, b)
#define YC_EXPECT_LE(a, b) YC_EXPECT_OP(a, <=, b)
#define YC_EXPECT_GT(a, b) YC_EXPECT_OP(a, >, b)
#define YC_EXPECT_GE(a, b) YC_EXPECT_OP(a, >=, b)
#define YC_EXPECT_STREQ(a, b) YC_EXPECT_EQ(std::string(a), std::string(b))
// 断言失败后直接返回当前用例
#define YC_ASSERT_TRUE(c) \
  do { if (!(c)) { ::yc_test::fail(__FILE__, __LINE__, "assert: " #c); return; } } while (0)
#define YC_ASSERT_EQ(a, b)                                    \
  do {                                                        \
    const int yc_before_ = ::yc_test::failures_in_case();     \
    YC_EXPECT_EQ(a, b);                                       \
    if (::yc_test::failures_in_case() != yc_before_) return;  \
  } while (0)

#endif  // YC_TEST_H

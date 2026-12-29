// yc_common 测试入口：所有 *_test.cpp 通过 YC_TEST 自注册
#include <cstdio>

#include "test_util.h"
#include "yc_test.h"

int main(int argc, char** argv) {
  // 测试期间日志只走 stderr 的 WARN 以上，避免刷屏
  yc_log_config cfg;
  yc_log_config_init(&cfg);
  cfg.level = YC_LOG_WARN;
  cfg.async = 0;
  yc_log_init(&cfg);

  std::printf("%s\n", yc_version_string());
  const int failed = yc_test::run_all(argc, argv);
  yc_log_shutdown();
  return failed == 0 ? 0 : 1;
}

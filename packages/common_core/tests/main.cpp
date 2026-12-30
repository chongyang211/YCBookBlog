// common_core 测试入口：所有 *_test.cpp 通过 YC_TEST 自注册
#include "yc_test.h"

int main(int argc, char** argv) {
  return yc_test::run_all(argc, argv);
}

// 每个用例文件用 MP_TEST_ENTRY 生成 run_<name>()，由 testmain.cpp 统一调用。
#pragma once

#include <QTest>

#define MP_TEST_ENTRY(TestClass, runName)                         \
    int runName(int argc, char** argv) {                          \
        TestClass t;                                              \
        return QTest::qExec(&t, argc, argv);                      \
    }

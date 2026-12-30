// common::base — Status 错误码 + 平台基础函数使用示例（可直接运行）
//
// 演示：Status / Errc / MakeError / ErrcName、UTF-8 路径文件操作、时钟与线程信息
// 编译运行（在 common_core 目录下）：
//   cmake --preset min && cmake --build --preset min
//   ./build/min/examples/common_example_base

#include "base/platform.h"
#include "base/status.h"

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <iostream>
#include <string>

// 极简断言：失败计数 + 打印，最后统一报 ALL PASS / FAILED
int failed = 0;
#define CHECK(cond)                                                                  \
    do {                                                                             \
        if (cond) {                                                                  \
            std::cout << "  [PASS] " << #cond << "\n";                               \
        } else {                                                                     \
            std::cout << "  [FAIL] " << #cond << "  (line " << __LINE__ << ")\n";    \
            failed++;                                                                \
        }                                                                            \
    } while (0)

int main() {
    using namespace common;

    // -----------------------------------------------------------------------
    // 1. Status 成功值：默认构造即成功，错误码 kOk
    // -----------------------------------------------------------------------
    std::cout << "=== 1. Status 成功值 ===\n";
    Status ok;
    CHECK(ok.ok());
    CHECK(ok.code() == Errc::kOk);
    CHECK(ok.ToString() == "kOk");

    // -----------------------------------------------------------------------
    // 2. MakeError 构造失败值 + ErrcName 取错误码名字
    // -----------------------------------------------------------------------
    std::cout << "=== 2. MakeError 与 ErrcName ===\n";
    Status err = MakeError(Errc::kNotFound, "file %s missing", "a.txt");
    CHECK(!err.ok());
    CHECK(err.code() == Errc::kNotFound);
    CHECK(err.message().find("a.txt") != std::string::npos);
    CHECK(std::string(ErrcName(Errc::kNotFound)) == "kNotFound");
    CHECK(err.ToString().rfind("kNotFound", 0) == 0);

    // -----------------------------------------------------------------------
    // 3. 错误码数值与 C ABI 的 YC_E_* 一一对应（只追加不改值）
    // -----------------------------------------------------------------------
    std::cout << "=== 3. 错误码数值与 C ABI 对齐 ===\n";
    CHECK(static_cast<int32_t>(Errc::kOk) == 0);
    CHECK(static_cast<int32_t>(Errc::kInvalidArg) == -1);
    CHECK(static_cast<int32_t>(Errc::kBusy) == -9);
    CHECK(static_cast<int32_t>(Errc::kNetwork) == -12);

    // -----------------------------------------------------------------------
    // 4. 平台：UTF-8 路径文件操作（Windows 上内部走宽字符 API）
    // -----------------------------------------------------------------------
    std::cout << "=== 4. 平台：目录与文件 ===\n";
    const std::string demo_dir = "/tmp/common_base_demo_dir/sub";
    CHECK(platform::make_dirs(demo_dir));  // 递归创建；已存在也返回 true

    const std::string demo_path = "/tmp/common_base_demo.txt";
    platform::remove_file(demo_path);      // 清理上次运行的残留
    if (std::FILE* f = platform::fopen_utf8(demo_path, "w")) {
        std::fputs("hello", f);
        std::fclose(f);
    }
    CHECK(platform::file_exists(demo_path));
    CHECK(platform::remove_file(demo_path));
    CHECK(!platform::file_exists(demo_path));
    CHECK(platform::parent_dir(demo_path) == "/tmp");
    CHECK(!platform::normalize_path(demo_path).empty());

    // -----------------------------------------------------------------------
    // 5. 平台：时钟与线程信息
    // -----------------------------------------------------------------------
    std::cout << "=== 5. 平台：时钟与线程 ===\n";
    CHECK(platform::wall_ms() > 0);        // Unix 毫秒时间戳
    CHECK(platform::steady_ms() >= 0);     // 单调时钟
    char buf[32] = {0};
    platform::format_local_time(platform::wall_ms(), buf, sizeof(buf));
    CHECK(std::strlen(buf) >= 19);         // "YYYY-MM-DD HH:MM:SS.mmm"
    CHECK(platform::current_thread_id() != 0);
    CHECK(platform::cpu_count() >= 1);

    std::cout << "########## common::base 示例 " << (failed == 0 ? "ALL PASS" : "FAILED")
              << " ##########\n";
    return failed == 0 ? 0 : 1;
}

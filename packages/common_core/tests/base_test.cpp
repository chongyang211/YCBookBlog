// yc.base — Status / Errc / platform 单元测试
#include "base/platform.h"
#include "base/status.h"

#include <cstdio>
#include <cstring>
#include <string>

#include "yc_test.h"

YC_TEST(base, status_default_is_ok) {
  const common::Status s;
  YC_EXPECT_TRUE(s.ok());
  YC_EXPECT_TRUE(s.code() == common::Errc::kOk);
  YC_EXPECT_STREQ(s.ToString(), "kOk");
}

YC_TEST(base, make_error_carries_code_and_message) {
  const common::Status err = common::MakeError(common::Errc::kNotFound, "file %s missing", "a.txt");
  YC_EXPECT_FALSE(err.ok());
  YC_EXPECT_TRUE(err.code() == common::Errc::kNotFound);
  YC_EXPECT_TRUE(err.message().find("a.txt") != std::string::npos);
  YC_EXPECT_TRUE(err.ToString().rfind("kNotFound", 0) == 0);
}

YC_TEST(base, errc_values_match_c_abi) {
  YC_EXPECT_EQ(static_cast<int32_t>(common::Errc::kOk), 0);
  YC_EXPECT_EQ(static_cast<int32_t>(common::Errc::kInvalidArg), -1);
  YC_EXPECT_EQ(static_cast<int32_t>(common::Errc::kBusy), -9);
  YC_EXPECT_EQ(static_cast<int32_t>(common::Errc::kNetwork), -12);
  YC_EXPECT_STREQ(common::ErrcName(common::Errc::kNotFound), "kNotFound");
}

YC_TEST(base, platform_file_ops) {
  const std::string path = "/tmp/common_base_test_" + std::to_string(common::platform::wall_ms()) + ".txt";
  common::platform::remove_file(path);
  std::FILE* f = common::platform::fopen_utf8(path, "w");
  YC_EXPECT_TRUE(f != nullptr);
  if (f) {
    std::fputs("hello", f);
    std::fclose(f);
  }
  YC_EXPECT_TRUE(common::platform::file_exists(path));
  YC_EXPECT_STREQ(common::platform::parent_dir(path), "/tmp");
  YC_EXPECT_TRUE(common::platform::remove_file(path));
  YC_EXPECT_FALSE(common::platform::file_exists(path));
}

YC_TEST(base, platform_time_and_cpu) {
  YC_EXPECT_GT(common::platform::wall_ms(), 0);
  YC_EXPECT_GE(common::platform::steady_ms(), 0);
  char buf[32] = {0};
  common::platform::format_local_time(common::platform::wall_ms(), buf, sizeof(buf));
  YC_EXPECT_GE(std::strlen(buf), 19);
  YC_EXPECT_NE(common::platform::current_thread_id(), 0u);
  YC_EXPECT_GE(common::platform::cpu_count(), 1);
}

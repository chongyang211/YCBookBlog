// yc.kv — KvStore 读写 / 覆盖 / 遍历 / 边界单元测试
#include "base/platform.h"
#include "base/status.h"
#include "kv/kv_store.h"

#include <memory>
#include <string>

#include "yc_test.h"

YC_TEST(kv, open_and_duplicate_open) {
  const std::string dir = "/tmp/common_kv_test_" + std::to_string(common::platform::wall_ms());
  std::unique_ptr<common::KvStore> kv;
  YC_EXPECT_TRUE(common::KvStore::Open(dir, &kv).ok());
  std::unique_ptr<common::KvStore> dup;
  YC_EXPECT_TRUE(common::KvStore::Open(dir, &dup).code() == common::Errc::kState);
}

YC_TEST(kv, put_get_remove_overwrite) {
  const std::string dir = "/tmp/common_kv_test_" + std::to_string(common::platform::wall_ms());
  std::unique_ptr<common::KvStore> kv;
  YC_ASSERT_TRUE(common::KvStore::Open(dir, &kv).ok());
  YC_EXPECT_TRUE(kv->Put("a", "1").ok());
  YC_EXPECT_TRUE(kv->Put("b", "2").ok());
  std::string out;
  YC_EXPECT_TRUE(kv->Get("a", &out).ok());
  YC_EXPECT_EQ(out, "1");
  YC_EXPECT_TRUE(kv->Contains("b"));
  YC_EXPECT_EQ(kv->Count(), 2);
  YC_EXPECT_TRUE(kv->Get("missing", &out).code() == common::Errc::kNotFound);

  YC_EXPECT_TRUE(kv->Put("a", "1x").ok());  // 同键覆盖
  YC_EXPECT_TRUE(kv->Get("a", &out).ok());
  YC_EXPECT_EQ(out, "1x");
  YC_EXPECT_TRUE(kv->Remove("a").ok());
  YC_EXPECT_TRUE(kv->Get("a", &out).code() == common::Errc::kNotFound);
  YC_EXPECT_TRUE(kv->Remove("a").code() == common::Errc::kNotFound);
  YC_EXPECT_EQ(kv->Count(), 1);
}

YC_TEST(kv, foreach_prefix_and_early_stop) {
  const std::string dir = "/tmp/common_kv_test_" + std::to_string(common::platform::wall_ms());
  std::unique_ptr<common::KvStore> kv;
  YC_ASSERT_TRUE(common::KvStore::Open(dir, &kv).ok());
  kv->Put("a:1", "1");
  kv->Put("a:2", "2");
  kv->Put("b:1", "3");
  int visited = 0;
  kv->ForEach("a:", [&](const std::string& key, const std::string&) {
    ++visited;
    YC_EXPECT_TRUE(key.rfind("a:", 0) == 0);
    return true;
  });
  YC_EXPECT_EQ(visited, 2);
  int early = 0;
  kv->ForEach("a:", [&](const std::string&, const std::string&) {
    ++early;
    return false;
  });
  YC_EXPECT_EQ(early, 1);
}

YC_TEST(kv, key_size_boundaries_and_close) {
  const std::string dir = "/tmp/common_kv_test_" + std::to_string(common::platform::wall_ms());
  std::unique_ptr<common::KvStore> kv;
  YC_ASSERT_TRUE(common::KvStore::Open(dir, &kv).ok());
  YC_EXPECT_TRUE(kv->Put("", "v").code() == common::Errc::kInvalidArg);
  const std::string long_key(common::KvStore::kMaxKeySize + 1, 'k');
  YC_EXPECT_TRUE(kv->Put(long_key, "v").code() == common::Errc::kInvalidArg);
  YC_EXPECT_TRUE(kv->Put(std::string(common::KvStore::kMaxKeySize, 'k'), "ok").ok());
  YC_EXPECT_TRUE(kv->Compact().ok());
  YC_EXPECT_TRUE(kv->Sync().ok());
  YC_EXPECT_TRUE(kv->Close().ok());
  YC_EXPECT_TRUE(kv->Close().ok());  // 幂等
}

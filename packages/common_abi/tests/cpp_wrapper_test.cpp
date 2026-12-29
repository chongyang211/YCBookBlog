// yc_common.hpp（C++ 包装）测试：RAII、std::function 适配、Status
#include <yc/yc_common.hpp>

#include <atomic>
#include <filesystem>
#include <fstream>
#include <string>

#include "test_util.h"
#include "yc_test.h"

YC_TEST(cpp, status_and_codec_helpers) {
  yc::Status ok;
  YC_EXPECT_TRUE(ok.ok());
  yc::Status bad(YC_E_NOT_FOUND);
  YC_EXPECT_FALSE(bad.ok());
  YC_EXPECT_STREQ(bad.name(), "YC_E_NOT_FOUND");
  YC_EXPECT_EQ(yc::base64_encode("hello").value_or(""), std::string("aGVsbG8="));
  YC_EXPECT_EQ(yc::base64_decode("aGVsbG8=").value_or(""), std::string("hello"));
  YC_EXPECT_EQ(yc::hex_encode("\x01\xab").value_or(""), std::string("01ab"));
  YC_EXPECT_FALSE(yc::hex_decode("zz").has_value());
  YC_EXPECT_EQ(yc::hash_hex(YC_HASH_SHA256, "abc"),
               std::string("ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad"));
}

YC_TEST(cpp, executor_manual_and_drop_on_destroy) {
  std::atomic<int> ran{0};
  std::atomic<int> alive{0};
  {
    yc::Executor ex(YC_EXECUTOR_MANUAL);
    YC_ASSERT_TRUE(ex.status().ok());
    YC_EXPECT_TRUE(ex.post([&] { ran++; }).ok());
    struct Probe {
      std::atomic<int>* a;
      explicit Probe(std::atomic<int>* p) : a(p) { (*a)++; }
      Probe(const Probe& o) : a(o.a) { (*a)++; }
      ~Probe() { (*a)--; }
    };
    Probe p(&alive);
    YC_EXPECT_TRUE(ex.post_delayed(60000, [p] { (void)p; }).ok());
    YC_EXPECT_EQ(ex.run_pending(), 1);
    ex.reset(false);  // 未执行的延时任务被丢弃，闭包析构
  }
  YC_EXPECT_EQ(ran.load(), 1);
  YC_EXPECT_EQ(alive.load(), 0);
}

YC_TEST(cpp, bus_subscribe_publish_unsubscribe) {
  yc::Bus bus;
  YC_ASSERT_TRUE(bus.status().ok());
  std::string got;
  const uint64_t id = bus.subscribe("ui.*", [&](std::string_view topic, std::string_view payload) {
    got = std::string(topic) + "=" + std::string(payload);
  });
  YC_ASSERT_TRUE(id != 0);
  YC_EXPECT_EQ(bus.publish("ui.theme", "dark"), 1);
  YC_EXPECT_EQ(got, std::string("ui.theme=dark"));
  YC_EXPECT_TRUE(bus.unsubscribe(id).ok());
  YC_EXPECT_EQ(bus.publish("ui.theme", "light"), 0);
  YC_EXPECT_EQ(bus.subscribe("bad..pattern", [](std::string_view, std::string_view) {}), 0u);
}

YC_TEST(cpp, kv_raii_and_scan) {
  yc_test::TempDir dir;
  {
    yc::Kv kv(dir.path());
    YC_ASSERT_TRUE(kv.is_open());
    YC_EXPECT_TRUE(kv.put("p.1", "a").ok());
    YC_EXPECT_TRUE(kv.put("p.2", "b").ok());
    YC_EXPECT_TRUE(kv.put("q", "c").ok());
    yc::Kv again(dir.path());
    YC_EXPECT_EQ(again.status().code(), YC_E_STATE);
    YC_EXPECT_FALSE(again.is_open());
  }
  yc::Kv kv(dir.path());
  YC_ASSERT_TRUE(kv.status().ok());
  YC_EXPECT_EQ(kv.get("p.2").value_or(""), std::string("b"));
  YC_EXPECT_FALSE(kv.get("none").has_value());
  const auto items = kv.scan("p.");
  YC_ASSERT_EQ(items.size(), size_t(2));
  YC_EXPECT_EQ(items[0].first, std::string("p.1"));
  yc::Kv moved(std::move(kv));
  YC_EXPECT_FALSE(kv.is_open());
  YC_EXPECT_EQ(moved.count(), 3);
}

YC_TEST(cpp, media_info_and_lrc_wrappers) {
  if (yc_has_feature("media") != 1) return;
  yc::Lrc lrc("[ar:A]\n[00:01.00]one\n[00:02.00]two\n");
  YC_ASSERT_TRUE(lrc.status().ok());
  YC_EXPECT_EQ(lrc.count(), size_t(2));
  YC_EXPECT_EQ(lrc.index_at(1500), 0);
  YC_EXPECT_EQ(lrc.index_at(2500), 1);
  YC_EXPECT_EQ(lrc.tag("ar").value_or(""), std::string("A"));
  YC_EXPECT_FALSE(lrc.tag("ti").has_value());
  const auto line = lrc.at(1);
  YC_ASSERT_TRUE(line.has_value());
  YC_EXPECT_EQ(std::string(line->text), std::string("two"));
  YC_EXPECT_FALSE(lrc.at(9).has_value());
  yc::Lrc bad("no lyrics");
  YC_EXPECT_EQ(bad.status().code(), YC_E_FORMAT);
  YC_EXPECT_FALSE(static_cast<bool>(bad));

  yc_test::TempDir dir;
  const std::string path = (std::filesystem::path(dir.path()) / "x.mp3").string();
  {
    std::ofstream f(path, std::ios::binary);
    const std::string id3 = std::string("ID3\x03", 4) + std::string(6, '\0');  // 空标签
    f.write(id3.data(), static_cast<std::streamsize>(id3.size()));
  }
  yc::MediaInfo missing("/nonexistent/x.mp3");
  YC_EXPECT_EQ(missing.status().code(), YC_E_NOT_FOUND);
  YC_EXPECT_FALSE(static_cast<bool>(missing));
  YC_EXPECT_EQ(missing.title(), std::string());
  yc::MediaInfo info(path, false);
  YC_ASSERT_TRUE(info.status().ok());
  YC_EXPECT_EQ(info.format(), YC_MEDIA_MP3);
  YC_EXPECT_TRUE(info.title().empty());
  yc::MediaInfo moved(std::move(info));
  YC_EXPECT_FALSE(static_cast<bool>(info));
  YC_EXPECT_EQ(moved.format(), YC_MEDIA_MP3);
}

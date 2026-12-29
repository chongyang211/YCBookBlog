// common::media — 媒体信息与 LRC 歌词示例（可直接运行）
//
// 演示：
//   1. 按文件头嗅探格式（不依赖扩展名）
//   2. 读取标签、时长、采样率与封面
//   3. 解析 LRC 歌词并按播放进度定位歌词行
//
// 编译运行（在 common 目录下）：
//   cmake -S . -B build -DCOMMON_WITH_JSON=OFF -DCOMMON_WITH_NETWORK=OFF && cmake --build build -j
//   ./build/examples/common_example_media [媒体文件路径]
//
// 不带参数时只用内存中的文件头与内置 LRC 文本演示，不需要任何媒体文件。

#include "media/media.h"

#include <cstdio>
#include <cstring>
#include <string>

namespace {

int g_failed = 0;

void CHECK(bool cond, const char* what) {
    if (!cond) {
        std::printf("[FAIL] %s\n", what);
        ++g_failed;
    }
}

void DemoSniff() {
    using common::media::Format;
    using common::media::Sniff;
    // 文件头夹具（十六进制转义与后续字母分开写，避免 \x18f 这类被吞成一个转义）
    const unsigned char mp3[] = {'I', 'D', '3', 4, 0, 0, 0, 0, 0, 0};
    const unsigned char flac[] = {'f', 'L', 'a', 'C', 0, 0, 0, 0x22};
    const unsigned char mp4[] = {0, 0, 0, 0x18, 'f', 't', 'y', 'p', 'i', 's', 'o', 'm', 0, 0, 2, 0};
    const unsigned char m4a[] = {0, 0, 0, 0x18, 'f', 't', 'y', 'p', 'M', '4', 'A', ' ', 0, 0, 2, 0};
    const unsigned char webm[] = {0x1A, 0x45, 0xDF, 0xA3, 1, 0, 0, 0, 0, 0, 0, 0x1F, 'w', 'e', 'b', 'm'};
    const unsigned char aac[] = {0xFF, 0xF1, 0x50, 0x80, 0, 0x1F, 0xFC};
    const unsigned char ogg_opus[] = {'O', 'g', 'g', 'S', 0, 2, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1, 19, 'O', 'p', 'u', 's', 'H', 'e', 'a', 'd'};
    const unsigned char avi[] = {'R', 'I', 'F', 'F', 0, 0, 0, 0, 'A', 'V', 'I', ' '};
    CHECK(Sniff(mp3, sizeof(mp3)) == Format::kMp3, "sniff ID3 → mp3");
    CHECK(Sniff(flac, sizeof(flac)) == Format::kFlac, "sniff fLaC → flac");
    CHECK(Sniff(mp4, sizeof(mp4)) == Format::kMp4, "sniff isom → mp4");
    CHECK(Sniff(m4a, sizeof(m4a)) == Format::kM4a, "sniff M4A → m4a");
    CHECK(Sniff(webm, sizeof(webm)) == Format::kWebm, "sniff EBML webm → webm");
    CHECK(Sniff(aac, sizeof(aac)) == Format::kAac, "sniff ADTS → aac");
    CHECK(Sniff(ogg_opus, sizeof(ogg_opus)) == Format::kOpus, "sniff OpusHead → opus");
    CHECK(Sniff(avi, sizeof(avi)) == Format::kAvi, "sniff RIFF/AVI → avi");
    CHECK(Sniff(nullptr, 0) == Format::kUnknown, "sniff empty → unknown");
    CHECK(common::media::IsVideo(Format::kMp4), "mp4 is video");
    CHECK(!common::media::IsVideo(Format::kFlac), "flac is not video");
}

void DemoLrc() {
    const std::string text =
        "[ti:演示歌曲]\n[ar:某歌手]\n[offset:+100]\n"
        "[00:01.00][00:05.00]第一句\n[00:01.00]Line one\n[00:03.50]第二句\n";
    common::media::Lrc lrc;
    const common::Status st = common::media::Lrc::Parse(text, &lrc);
    CHECK(st.ok(), "parse lrc");
    if (!st.ok()) return;
    CHECK(lrc.line_count() == 3, "lrc has 3 timed lines (multi-stamp line counts twice)");
    CHECK(lrc.lines()[0].time_ms == 900, "offset shifts first line to 900ms");
    CHECK(lrc.lines()[0].translation == "Line one", "same-stamp line becomes translation");
    CHECK(lrc.IndexAt(0) == -1, "before first line → -1");
    CHECK(lrc.IndexAt(3200) == 0, "3200ms still in first line");
    CHECK(lrc.IndexAt(3500) == 1, "3500ms → second line");
    CHECK(lrc.tag("ti") != nullptr && *lrc.tag("ti") == "演示歌曲", "tag ti");
    CHECK(lrc.tag("AR") != nullptr && *lrc.tag("AR") == "某歌手", "tag lookup is case-insensitive");
}

void DemoFile(const char* path) {
    using common::media::Format;
    const Format f = common::media::ProbeFile(path);
    std::printf("probe: %s → %s\n", path, common::media::FormatName(f));
    common::media::MediaInfo info;
    const common::Status st = common::media::ReadMediaInfo(path, /*with_cover=*/true, &info);
    if (!st.ok()) {
        std::printf("read info: %s\n", st.ToString().c_str());
        return;
    }
    std::printf("title=%s artist=%s album=%s\n", info.title.c_str(), info.artist.c_str(), info.album.c_str());
    std::printf("duration=%lldms bitrate=%dkbps rate=%d channels=%d\n", static_cast<long long>(info.duration_ms),
                info.bitrate_kbps, info.sample_rate, info.channels);
    std::printf("cover=%zu bytes (%s)\n", info.cover.size(), info.cover_mime.c_str());
    CHECK(info.format == f, "ReadMediaInfo agrees with ProbeFile");
}

}  // namespace

int main(int argc, char** argv) {
    DemoSniff();
    DemoLrc();
    if (argc > 1) DemoFile(argv[1]);

    if (g_failed == 0) {
        std::printf("ALL PASS\n");
        return 0;
    }
    std::printf("%d check(s) failed\n", g_failed);
    return 1;
}

// 测试入口：把多个 QtTest 用例类串在同一个可执行文件里（避免每个文件各带一个 QTEST_MAIN）。
// PlayerService 内部会创建 QMediaPlayer / QAudioOutput，所以这里用 QApplication + offscreen 平台。
#include <QApplication>
#include <QTest>

#include <cstdlib>

int run_queueLogic(int argc, char** argv);
int run_lyricsParser(int argc, char** argv);
int run_repository(int argc, char** argv);
int run_playerService(int argc, char** argv);

int main(int argc, char** argv) {
    if (!getenv("QT_QPA_PLATFORM")) qputenv("QT_QPA_PLATFORM", "offscreen");
    QApplication app(argc, argv);
    QCoreApplication::setApplicationName("miniplayer_tests");

    int rc = 0;
    rc |= run_queueLogic(argc, argv);
    rc |= run_lyricsParser(argc, argv);
    rc |= run_repository(argc, argv);
    rc |= run_playerService(argc, argv);
    return rc;
}

#include "service/LyricsParser.h"
#include "testRegistry.h"

#include <QTest>

using namespace mp;

class TestLyricsParser : public QObject {
    Q_OBJECT

private slots:
    void Test_Parse_SortsAndParsesFractions() {
        const auto doc = LyricsParser::parse(QStringLiteral(
            "[ti:歌名]\n"
            "[00:20.50]第二句\n"
            "[00:10.25]第一句\n"
            "[01:05]第三句\n"));
        QCOMPARE(doc.lines.size(), 3);
        QCOMPARE(doc.lines[0].timeMs, 10250);
        QCOMPARE(doc.lines[1].timeMs, 20500);
        QCOMPARE(doc.lines[2].timeMs, 65000);
        QCOMPARE(doc.meta.value(QStringLiteral("ti")), QStringLiteral("歌名"));
    }

    void Test_Parse_MultipleTimestampsExpand() {
        const auto doc = LyricsParser::parse(QStringLiteral("[00:01.00][00:03.00]重复\n"));
        QCOMPARE(doc.lines.size(), 2);
        QCOMPARE(doc.lines[0].timeMs, 1000);
        QCOMPARE(doc.lines[1].timeMs, 3000);
        QCOMPARE(doc.lines[0].text, QStringLiteral("重复"));
    }

    void Test_Parse_OffsetIsFoldedIntoLines() {
        // [offset:+500] 表示整体提前 500ms；yc 路径把它折算进 timeMs，offsetMs 必须为 0 以免二次偏移
        const auto doc = LyricsParser::parse(QStringLiteral("[offset:+500]\n[00:10.00]一句\n"));
        QCOMPARE(doc.lines.size(), 1);
        QCOMPARE(doc.lines[0].timeMs, 9500);
        QCOMPARE(doc.offsetMs, 0);
    }

    void Test_Parse_EmptyOrNoTimestamp_ReturnsEmpty() {
        QVERIFY(LyricsParser::parse(QString()).lines.isEmpty());
        QVERIFY(LyricsParser::parse(QStringLiteral("just text\n[ti:x]\n")).lines.isEmpty());
    }

    void Test_Parse_SameTimestampSecondLineBecomesTranslation() {
        const auto doc = LyricsParser::parse(QStringLiteral(
            "[00:01.00]hello\n"
            "[00:01.00]你好\n"));
        // yc_lrc 把同一时间戳的下一行合并为译文，只生成一行
        QCOMPARE(doc.lines.size(), 1);
        QCOMPARE(doc.lines[0].text, QStringLiteral("hello"));
        QCOMPARE(doc.lines[0].translation, QStringLiteral("你好"));
    }

    void Test_FindLineIndex_BinarySearch() {
        QVector<LyricLine> lines{ { 1000, QStringLiteral("a"), QString() },
                                  { 2000, QStringLiteral("b"), QString() },
                                  { 3000, QStringLiteral("c"), QString() } };
        QCOMPARE(LyricsParser::findLineIndex(lines, 0), -1);
        QCOMPARE(LyricsParser::findLineIndex(lines, 999), -1);
        QCOMPARE(LyricsParser::findLineIndex(lines, 1000), 0);
        QCOMPARE(LyricsParser::findLineIndex(lines, 2500), 1);
        QCOMPARE(LyricsParser::findLineIndex(lines, 9999), 2);
        QCOMPARE(LyricsParser::findLineIndex({}, 10), -1);
    }
};

MP_TEST_ENTRY(TestLyricsParser, run_lyricsParser)
#include "tst_lyricsParser.moc"

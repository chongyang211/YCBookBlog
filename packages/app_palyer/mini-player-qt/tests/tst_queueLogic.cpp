#include "service/QueueLogic.h"
#include "testRegistry.h"

#include <QTest>

using namespace mp;

class TestQueueLogic : public QObject {
    Q_OBJECT

    static MediaItem mk(const QString& id) {
        MediaItem m;
        m.id = id;
        m.filePath = QStringLiteral("/tmp/") + id + QStringLiteral(".mp3");
        m.title = id;
        return m;
    }

private slots:
    void Test_Next_Order_WrapsAround() {
        QCOMPARE(QueueLogic::pickNextIndex(3, 0, LoopMode::Order, false), 1);
        QCOMPARE(QueueLogic::pickNextIndex(3, 2, LoopMode::Order, false), 0);
        QCOMPARE(QueueLogic::pickNextIndex(3, 2, LoopMode::Order, true), 0);   // 自动切歌也是列表循环
    }

    void Test_Next_Single_StaysOnlyOnAuto() {
        QCOMPARE(QueueLogic::pickNextIndex(3, 1, LoopMode::Single, true), 1);  // 播完重播本曲
        QCOMPARE(QueueLogic::pickNextIndex(3, 1, LoopMode::Single, false), 2); // 手动下一首照常推进
    }

    void Test_Next_Random_NeverPicksCurrent() {
        bool sawOther = false;
        for (int i = 0; i < 50; ++i) {
            const int n = QueueLogic::pickNextIndex(2, 0, LoopMode::Random, false);
            QVERIFY(n == 1);
            sawOther = true;
        }
        QVERIFY(sawOther);
        QCOMPARE(QueueLogic::pickNextIndex(1, 0, LoopMode::Random, false), 0);
    }

    void Test_Next_InvalidInput_ReturnsMinusOne() {
        QCOMPARE(QueueLogic::pickNextIndex(0, -1, LoopMode::Order, false), -1);
        QCOMPARE(QueueLogic::pickNextIndex(3, 3, LoopMode::Order, false), -1);
        QCOMPARE(QueueLogic::pickPrevIndex(3, -1), -1);
    }

    void Test_Prev_WrapsAround() {
        QCOMPARE(QueueLogic::pickPrevIndex(3, 0), 2);
        QCOMPARE(QueueLogic::pickPrevIndex(3, 2), 1);
    }

    void Test_AfterRemove_BeforeCurrent_ShiftsCurrent() {
        QCOMPARE(QueueLogic::pickAfterRemove(3, 0, 2), 1);
    }

    void Test_AfterRemove_AfterCurrent_KeepsCurrent() {
        QCOMPARE(QueueLogic::pickAfterRemove(3, 2, 0), 0);
    }

    void Test_AfterRemove_CurrentTakesFollowing() {
        QCOMPARE(QueueLogic::pickAfterRemove(3, 1, 1), 1);   // 取原位置上的下一首
        QCOMPARE(QueueLogic::pickAfterRemove(3, 2, 2), 1);   // 已是末尾则取新的末尾
        QCOMPARE(QueueLogic::pickAfterRemove(1, 0, 0), -1);  // 队列空了
    }

    void Test_Moved_ReordersAndIgnoresBadRange() {
        QVector<MediaItem> q{ mk("a"), mk("b"), mk("c") };
        QCOMPARE(QueueLogic::moved(q, 2, 0)[0].id, QStringLiteral("c"));
        QCOMPARE(QueueLogic::moved(q, 0, 2)[2].id, QStringLiteral("a"));
        QCOMPARE(QueueLogic::moved(q, 0, 9).size(), 3);      // 越界原样返回
        QCOMPARE(QueueLogic::indexOf(q, "b"), 1);
        QCOMPARE(QueueLogic::indexOf(q, "zz"), -1);
    }
};

MP_TEST_ENTRY(TestQueueLogic, run_queueLogic)
#include "tst_queueLogic.moc"

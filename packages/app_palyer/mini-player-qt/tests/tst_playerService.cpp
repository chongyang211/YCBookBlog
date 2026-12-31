#include "service/PlayerService.h"
#include "data/DbManager.h"
#include "data/MediaRepository.h"
#include "testRegistry.h"

#include <QTest>
#include "testDb.h"
#include <QFile>
#include <QSignalSpy>
#include <QJsonArray>
#include <QJsonObject>
#include <QJsonDocument>

using namespace mp;

class TestPlayerService : public QObject {
    Q_OBJECT

    MediaRepository m_repo;
    QStringList m_existing;   // 真实存在的空文件（存在但不可解码）

    static MediaItem mk(const QString& id) {
        MediaItem m;
        m.id = id;
        m.filePath = QStringLiteral("/nonexistent/") + id + QStringLiteral(".mp3");
        m.title = id;
        m.durationMs = 100000;
        return m;
    }

    MediaItem existing(const QString& id) {
        MediaItem m = mk(id);
        m.filePath = sharedTestDbDir().path() + QStringLiteral("/") + id + QStringLiteral(".mp3");
        QFile f(m.filePath);
        if (!f.open(QIODevice::WriteOnly)) return MediaItem();
        f.write("not really audio");
        f.close();
        m_existing << m.filePath;
        return m;
    }

private slots:
    void initTestCase() {
        QVERIFY(sharedTestDbDir().isValid());
        QVERIFY(initTestDb());
        QVERIFY(m_repo.clearAll());
    }

    void cleanup() { QVERIFY(m_repo.clearAll()); }

    void cleanupTestCase() {
        for (const QString& p : m_existing) QFile::remove(p);
    }

    void Test_LoadQueue_SetsCurrentAndPersists() {
        m_repo.clearAll();
        PlayerService p(&m_repo);
        p.setAutoSkipOnError(false);
        QSignalSpy currentSpy(&p, &PlayerService::currentChanged);
        QSignalSpy queueSpy(&p, &PlayerService::queueChanged);

        p.loadQueue({ mk("a"), mk("b"), mk("c") }, 1, false);
        QCOMPARE(p.queue().size(), 3);
        QCOMPARE(p.current().id, QStringLiteral("b"));
        QCOMPARE(p.currentIndex(), 1);
        QCOMPARE(currentSpy.size(), 1);
        QVERIFY(queueSpy.size() >= 1);

        // 队列与当前下标落库
        const QString saved = m_repo.getSetting(QStringLiteral("queue"));
        QVERIFY(saved.contains(QStringLiteral("\"b\"")));
        QVERIFY(saved.contains(QStringLiteral("\"index\":1")));
        QCOMPARE(m_repo.getSetting(QStringLiteral("lastMediaId")), QStringLiteral("b"));
    }

    void Test_LoadQueue_EmptyQueue_DoesNothing() {
        PlayerService p(&m_repo);
        p.loadQueue({});
        QVERIFY(p.queue().isEmpty());
        QVERIFY(!p.current().isValid());
    }

    void Test_LoadQueue_MissingFile_EmitsErrorAndStops() {
        PlayerService p(&m_repo);
        p.setAutoSkipOnError(false);
        QSignalSpy errSpy(&p, &PlayerService::errorOccurred);
        p.loadQueue({ mk("x"), mk("y") }, 0, true);
        QCOMPARE(errSpy.size(), 1);
        QCOMPARE(p.state(), PlaybackState::Error);
        QCOMPARE(p.current().id, QStringLiteral("x"));   // 没有自动跳
    }

    // FR-6：文件不存在分支必须 stop + 清 source，不留旧内容继续出声
    void Test_MissingFile_StopsAndClearsEngine() {
        PlayerService p(&m_repo);
        p.setAutoSkipOnError(false);
        const MediaItem a = existing(QStringLiteral("cma"));
        p.loadQueue({ a }, 0, false);
        QVERIFY(!p.mediaPlayer()->source().isEmpty());

        QSignalSpy errSpy(&p, &PlayerService::errorOccurred);
        p.loadQueue({ mk(QStringLiteral("gone")) }, 0, false);
        QCOMPARE(errSpy.size(), 1);
        QCOMPARE(p.mediaPlayer()->source(), QUrl());
        QCOMPARE(p.mediaPlayer()->playbackState(), QMediaPlayer::StoppedState);
    }

    // FR-8：带断点的挂起 seek 连接在新曲装载前被清理（快速切歌不串台、不崩溃）
    void Test_RapidSwitch_PendingSeekCleanedOnNextLoad() {
        PlayerService p(&m_repo);
        p.setAutoSkipOnError(false);
        const MediaItem a = existing(QStringLiteral("rsa"));
        const MediaItem b = existing(QStringLiteral("rsb"));
        QVERIFY(m_repo.upsertBatch({ a, b }));   // restoreLastSession 经 getById 还原，须先落库
        m_repo.recordPlay(b.id, 12345);   // 给 b 造一个断点

        // 队列 [a, b]，恢复到 b（带断点 seek → 挂起连接）
        QJsonArray ids;
        ids.append(a.id);
        ids.append(b.id);
        QJsonObject obj;
        obj.insert(QStringLiteral("ids"), ids);
        obj.insert(QStringLiteral("index"), 1);
        QVERIFY(m_repo.setSetting(QStringLiteral("queue"),
                QString::fromUtf8(QJsonDocument(obj).toJson())));
        QVERIFY(p.restoreLastSession());
        QCOMPARE(p.current().id, b.id);

        // 立刻连切到 a：新装载必须先清理旧 seek 连接
        p.next(false);
        QCOMPARE(p.current().id, a.id);
        QCOMPARE(p.mediaPlayer()->source(), QUrl::fromLocalFile(a.filePath));
    }

    void Test_LoadQueue_MissingFile_AutoSkipsThenStops() {
        PlayerService p(&m_repo);
        p.setAutoSkipOnError(true, 0);
        QSignalSpy errSpy(&p, &PlayerService::errorOccurred);
        QSignalSpy stateSpy(&p, &PlayerService::stateChanged);
        Q_UNUSED(stateSpy)
        p.loadQueue({ mk("x"), mk("y"), mk("z") }, 0, true);
        // 三首都不存在：每首报一次错并自动推进，整队试完后给一条汇总提示并停下，不会无限跳
        QTRY_COMPARE(errSpy.size(), 4);
        QTest::qWait(150);
        QCOMPARE(errSpy.size(), 4);
        QVERIFY(errSpy.last().first().toString().contains(QStringLiteral("已停止")));
        QCOMPARE(p.state(), PlaybackState::Error);
    }

    void Test_PlayNext_InsertsAfterCurrent() {
        PlayerService p(&m_repo);
        p.setAutoSkipOnError(false);
        p.loadQueue({ mk("a"), mk("b"), mk("c") }, 0, false);
        p.playNext(mk("n"));
        QCOMPARE(p.queue().size(), 4);
        QCOMPARE(p.queue()[1].id, QStringLiteral("n"));
        // 同一首紧邻当前曲时不重复插入
        p.playNext(mk("n"));
        QCOMPARE(p.queue().size(), 4);
    }

    void Test_PlayNext_EmptyQueue_PlaysIt() {
        PlayerService p(&m_repo);
        p.setAutoSkipOnError(false);
        p.playNext(mk("solo"));
        QCOMPARE(p.queue().size(), 1);
        QCOMPARE(p.current().id, QStringLiteral("solo"));
    }

    void Test_AppendToQueue_AddsAtEnd() {
        PlayerService p(&m_repo);
        p.setAutoSkipOnError(false);
        p.loadQueue({ mk("a") }, 0, false);
        p.appendToQueue(mk("b"));
        QCOMPARE(p.queue().size(), 2);
        QCOMPARE(p.queue()[1].id, QStringLiteral("b"));
    }

    void Test_MoveQueueItem_ReordersAndKeepsCurrent() {
        PlayerService p(&m_repo);
        p.setAutoSkipOnError(false);
        p.loadQueue({ mk("a"), mk("b"), mk("c"), mk("d") }, 2, false);
        p.moveQueueItem(3, 0);
        QCOMPARE(p.queue()[0].id, QStringLiteral("d"));
        QCOMPARE(p.currentIndex(), 3);
        QCOMPARE(p.current().id, QStringLiteral("c"));
        // 越界 / 原地移动：不变
        p.moveQueueItem(0, 9);
        p.moveQueueItem(1, 1);
        QCOMPARE(p.queue().size(), 4);
    }

    void Test_RemoveFromQueue_NotCurrent_KeepsPlaying() {
        PlayerService p(&m_repo);
        p.setAutoSkipOnError(false);
        p.loadQueue({ mk("a"), mk("b"), mk("c") }, 1, false);
        p.removeFromQueue("a");
        QCOMPARE(p.queue().size(), 2);
        QCOMPARE(p.current().id, QStringLiteral("b"));
        QCOMPARE(p.currentIndex(), 0);
    }

    void Test_RemoveFromQueue_Current_PlaysFollowing() {
        PlayerService p(&m_repo);
        p.setAutoSkipOnError(false);
        p.loadQueue({ mk("a"), mk("b"), mk("c") }, 1, false);
        QSignalSpy currentSpy(&p, &PlayerService::currentChanged);
        p.removeFromQueue("b");
        QCOMPARE(p.queue().size(), 2);
        QCOMPARE(p.current().id, QStringLiteral("c"));   // 取原位置上的下一首
        QCOMPARE(currentSpy.size(), 1);
        // 移除末尾的当前曲：落到新的末尾
        p.removeFromQueue("c");
        QCOMPARE(p.current().id, QStringLiteral("a"));
        QCOMPARE(currentSpy.size(), 2);
        // 移除最后一首：队列清空
        p.removeFromQueue("a");
        QVERIFY(p.queue().isEmpty());
        QVERIFY(!p.current().isValid());
        QCOMPARE(currentSpy.size(), 3);
    }

    void Test_JumpTo_StartsRequestedTrack() {
        PlayerService p(&m_repo);
        p.setAutoSkipOnError(false);
        p.loadQueue({ mk("a"), mk("b"), mk("c") }, 0, false);
        p.jumpTo("c");
        QCOMPARE(p.current().id, QStringLiteral("c"));
        QCOMPARE(p.currentIndex(), 2);
        p.jumpTo("zz");   // 不存在：无变化
        QCOMPARE(p.current().id, QStringLiteral("c"));
    }

    void Test_RestoreLastSession_RebuildsQueue() {
        m_repo.clearAll();
        {
            PlayerService p(&m_repo);
            p.setAutoSkipOnError(false);
            // 队列成员必须先在曲库里（真实场景下来自媒体库列表），恢复时按 id 回查
            const QVector<MediaItem> items{ existing("r1"), existing("r2"), mk("gone") };
            QVERIFY(m_repo.upsertBatch(items));
            p.loadQueue(items, 1, false);
            QVERIFY(m_repo.recordPlay("r2", 42000));
        }
        PlayerService q(&m_repo);
        q.setAutoSkipOnError(false);
        QVERIFY(q.restoreLastSession());
        QCOMPARE(q.queue().size(), 2);                     // 不存在的 "gone" 被剔除
        QCOMPARE(q.current().id, QStringLiteral("r2"));
        QCOMPARE(q.currentIndex(), 1);
        QCOMPARE(q.positionMs(), 42000);
        QCOMPARE(q.state(), PlaybackState::Loading);
    }

    void Test_RestoreLastSession_RespectsSetting() {
        m_repo.clearAll();
        QVERIFY(m_repo.setSetting(QStringLiteral("restoreOnStart"), QStringLiteral("0")));
        PlayerService q(&m_repo);
        QVERIFY(!q.restoreLastSession());
        QVERIFY(m_repo.setSetting(QStringLiteral("restoreOnStart"), QStringLiteral("1")));
    }

    void Test_RestoreLastSession_NoSavedQueue_ReturnsFalse() {
        m_repo.clearAll();
        PlayerService q(&m_repo);
        QVERIFY(!q.restoreLastSession());
        QVERIFY(m_repo.setSetting(QStringLiteral("queue"), QStringLiteral("not json")));
        QVERIFY(!q.restoreLastSession());
    }

    void Test_Persist_LoopModeAndRate() {
        m_repo.clearAll();
        {
            PlayerService p(&m_repo);
            p.setLoopMode(LoopMode::Random);
            p.setPlaybackRate(1.5);
        }
        PlayerService q(&m_repo);
        QCOMPARE(q.loopMode(), LoopMode::Random);
        QCOMPARE(q.playbackRate(), 1.5);
    }

    void Test_SetPlaybackRate_Clamped() {
        PlayerService p(&m_repo);
        p.setPlaybackRate(10.0);
        QCOMPARE(p.playbackRate(), 4.0);
        p.setPlaybackRate(0.01);
        QCOMPARE(p.playbackRate(), 0.25);
    }

    void Test_SetLyricsText_EmitsAndReturns() {
        PlayerService p(&m_repo);
        QSignalSpy spy(&p, &PlayerService::lyricsChanged);
        p.setLyricsText(QStringLiteral("[00:01.00]x"));
        QCOMPARE(p.lyricsText(), QStringLiteral("[00:01.00]x"));
        QCOMPARE(spy.size(), 1);
    }
};

MP_TEST_ENTRY(TestPlayerService, run_playerService)
#include "tst_playerService.moc"

#include "data/DbManager.h"
#include "data/MediaRepository.h"
#include "testRegistry.h"

#include <QTest>
#include "testDb.h"

using namespace mp;

class TestRepository : public QObject {
    Q_OBJECT

    MediaRepository m_repo;

    static MediaItem mk(const QString& id, const QString& title, MediaType type = MediaType::Audio) {
        MediaItem m;
        m.id = id;
        m.type = type;
        m.filePath = QStringLiteral("/music/") + id + QStringLiteral(".mp3");
        m.title = title;
        m.artist = QStringLiteral("艺人");
        m.album = QStringLiteral("专辑");
        m.durationMs = 180000;
        m.addedAt = 1;
        return m;
    }

private slots:
    void initTestCase() {
        QVERIFY(sharedTestDbDir().isValid());
        QVERIFY(initTestDb());
        QVERIFY(DbManager::instance().isOpen());
        QVERIFY(m_repo.clearAll());
    }

    void cleanup() { QVERIFY(m_repo.clearAll()); }   // 每个用例从空库开始

    void Test_Upsert_And_List() {
        QVERIFY(m_repo.upsertBatch({ mk("a", "A"), mk("b", "B"), mk("v", "V", MediaType::Video) }));
        QCOMPARE(m_repo.listAll().size(), 3);
        QCOMPARE(m_repo.listByType(MediaType::Audio).size(), 2);
        QCOMPARE(m_repo.listByType(MediaType::Video).size(), 1);
        QCOMPARE(m_repo.getById("a").title, QStringLiteral("A"));
        QVERIFY(!m_repo.getById("nope").isValid());
    }

    void Test_Upsert_IsIdempotent() {
        QVERIFY(m_repo.upsertBatch({ mk("a", "A") }));
        QVERIFY(m_repo.upsertBatch({ mk("a", "A2") }));
        QCOMPARE(m_repo.listAll().size(), 1);
        QCOMPARE(m_repo.getById("a").title, QStringLiteral("A2"));
    }

    void Test_MetadataUpsert_KeepsExistingNonEmpty() {
        QVERIFY(m_repo.upsertBatch({ mk("a", "A") }));
        QVERIFY(m_repo.upsertMetadata("a", QString(), QString(), QStringLiteral("新专辑"), 200000));
        const MediaItem m = m_repo.getById("a");
        QCOMPARE(m.title, QStringLiteral("A"));          // 空值不覆盖
        QCOMPARE(m.album, QStringLiteral("新专辑"));
        QCOMPARE(m.durationMs, 200000);
        QVERIFY(m_repo.upsertMetadata("a", QString(), QString(), QString(), 0));
        QCOMPARE(m_repo.getById("a").durationMs, 200000); // 时长 0 不覆盖
    }

    void Test_Search() {
        QVERIFY(m_repo.upsertBatch({ mk("a", "Hello"), mk("b", "World") }));
        QCOMPARE(m_repo.search(QStringLiteral("ell")).size(), 1);
        QVERIFY(m_repo.search(QStringLiteral("   ")).isEmpty());
    }

    void Test_Favorite_Toggle() {
        QVERIFY(m_repo.upsertBatch({ mk("a", "A") }));
        QVERIFY(!m_repo.isFavorite("a"));
        QVERIFY(m_repo.toggleFavorite("a"));
        QVERIFY(m_repo.isFavorite("a"));
        QCOMPARE(m_repo.listFavorites().size(), 1);
        QVERIFY(m_repo.toggleFavorite("a"));
        QVERIFY(!m_repo.isFavorite("a"));
        QVERIFY(m_repo.listFavorites().isEmpty());
    }

    void Test_History_And_LastPosition() {
        QVERIFY(m_repo.upsertBatch({ mk("a", "A") }));
        QCOMPARE(m_repo.lastPosition("a"), 0);
        QVERIFY(m_repo.recordPlay("a", 5000));
        QVERIFY(m_repo.recordPlay("a", 9000));
        QCOMPARE(m_repo.lastPosition("a"), 9000);
        QCOMPARE(m_repo.listHistory().size(), 1);   // 每首只出现一次
    }

    void Test_Settings_RoundTrip() {
        QCOMPARE(m_repo.getSetting("k", "def"), QStringLiteral("def"));
        QVERIFY(m_repo.setSetting("k", "v1"));
        QCOMPARE(m_repo.getSetting("k"), QStringLiteral("v1"));
        QVERIFY(m_repo.setSetting("k", "v2"));
        QCOMPARE(m_repo.getSetting("k"), QStringLiteral("v2"));
    }

    void Test_RemoveById_Cascades() {
        QVERIFY(m_repo.upsertBatch({ mk("a", "A") }));
        QVERIFY(m_repo.toggleFavorite("a"));
        QVERIFY(m_repo.recordPlay("a", 1));
        QVERIFY(m_repo.removeById("a"));
        QVERIFY(!m_repo.getById("a").isValid());
        QVERIFY(m_repo.listFavorites().isEmpty());
        QVERIFY(m_repo.listHistory().isEmpty());
    }

    void Test_ClearAll() {
        QVERIFY(m_repo.upsertBatch({ mk("a", "A") }));
        QVERIFY(m_repo.toggleFavorite("a"));
        QVERIFY(m_repo.setSetting("k", "v"));
        QVERIFY(m_repo.clearAll());
        QVERIFY(m_repo.listAll().isEmpty());
        QVERIFY(m_repo.listFavorites().isEmpty());
        QCOMPARE(m_repo.getSetting("k", "gone"), QStringLiteral("gone"));
    }
};

MP_TEST_ENTRY(TestRepository, run_repository)
#include "tst_repository.moc"

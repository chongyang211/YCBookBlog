#include "MediaRepository.h"
#include "DbManager.h"

#include <QSqlQuery>
#include <QSqlError>
#include <QDateTime>
#include <QUuid>
#include <QDebug>
#include <QFileInfo>

namespace mp {

namespace {

MediaItem rowToItem(QSqlQuery& q) {
    MediaItem m;
    m.id          = q.value(0).toString();
    m.type        = mediaTypeFromString(q.value(1).toString());
    m.filePath    = q.value(2).toString();
    m.title       = q.value(3).toString();
    m.artist      = q.value(4).toString();
    m.album       = q.value(5).toString();
    m.durationMs  = q.value(6).toLongLong();
    m.sizeBytes   = q.value(7).toLongLong();
    m.coverPath   = q.value(8).toString();
    m.addedAt     = q.value(9).toLongLong();
    m.exists      = QFileInfo::exists(m.filePath);
    return m;
}

constexpr const char* kSelectCols =
    "id, type, file_path, title, artist, album, duration_ms, size_bytes, cover_path, added_at";
// JOIN 查询必须带表前缀：favorite.play_record 等表也有 added_at / id 列，裸列名会报 ambiguous column
constexpr const char* kSelectColsQualified =
    "m.id, m.type, m.file_path, m.title, m.artist, m.album, m.duration_ms, m.size_bytes, m.cover_path, m.added_at";

} // namespace

MediaRepository::MediaRepository(QObject* parent) : QObject(parent) {}

/* ====================== media CRUD ====================== */

bool MediaRepository::upsertBatch(const QVector<MediaItem>& items) {
    if (items.isEmpty()) return true;
    QSqlDatabase db = DbManager::instance().database();
    if (!db.transaction()) return false;

    QSqlQuery q(db);
    q.prepare(QStringLiteral(
        "INSERT INTO media (id, type, file_path, title, artist, album,"
        "  duration_ms, size_bytes, cover_path, added_at) "
        "VALUES (:id, :type, :path, :title, :artist, :album,"
        "  :dur, :size, :cover, :added) "
        "ON CONFLICT(id) DO UPDATE SET "
        "  title=excluded.title, artist=excluded.artist, album=excluded.album,"
        "  duration_ms=excluded.duration_ms, size_bytes=excluded.size_bytes,"
        "  cover_path=excluded.cover_path"));

    for (const auto& m : items) {
        q.bindValue(":id",     m.id);
        q.bindValue(":type",   QString::fromLatin1(toString(m.type)));
        q.bindValue(":path",   m.filePath);
        q.bindValue(":title",  m.title);
        q.bindValue(":artist", m.artist);
        q.bindValue(":album",  m.album);
        q.bindValue(":dur",    m.durationMs);
        q.bindValue(":size",   m.sizeBytes);
        q.bindValue(":cover",  m.coverPath);
        q.bindValue(":added",  m.addedAt);
        if (!q.exec()) {
            qWarning() << "[Repo] upsert 失败:" << q.lastError().text() << " path:" << m.filePath;
            db.rollback();
            return false;
        }
    }
    return db.commit();
}

bool MediaRepository::upsertMetadata(const QString& id, const QString& title, const QString& artist,
                                     const QString& album, qint64 durationMs) {
    QSqlQuery q(DbManager::instance().database());
    q.prepare(QStringLiteral(
        "UPDATE media SET title = COALESCE(NULLIF(:title, ''), title),"
        "                 artist = COALESCE(NULLIF(:artist, ''), artist),"
        "                 album  = COALESCE(NULLIF(:album, ''), album),"
        "                 duration_ms = CASE WHEN :dur > 0 THEN :dur ELSE duration_ms END "
        "WHERE id = :id"));
    q.bindValue(":title",  title);
    q.bindValue(":artist", artist);
    q.bindValue(":album",  album);
    q.bindValue(":dur",    durationMs);
    q.bindValue(":id",     id);
    if (!q.exec()) {
        qWarning() << "[Repo] 更新元数据失败:" << q.lastError().text();
        return false;
    }
    return true;
}

QVector<MediaItem> MediaRepository::listAll() {
    QVector<MediaItem> out;
    QSqlQuery q(DbManager::instance().database());
    q.prepare(QStringLiteral("SELECT %1 FROM media ORDER BY added_at DESC")
                  .arg(QString::fromLatin1(kSelectCols)));
    if (!q.exec()) { qWarning() << q.lastError().text(); return out; }
    while (q.next()) out.push_back(rowToItem(q));
    return out;
}

QVector<MediaItem> MediaRepository::listByType(MediaType type) {
    QVector<MediaItem> out;
    QSqlQuery q(DbManager::instance().database());
    q.prepare(QStringLiteral("SELECT %1 FROM media WHERE type = :t ORDER BY added_at DESC")
                  .arg(QString::fromLatin1(kSelectCols)));
    q.bindValue(":t", QString::fromLatin1(toString(type)));
    if (!q.exec()) { qWarning() << q.lastError().text(); return out; }
    while (q.next()) out.push_back(rowToItem(q));
    return out;
}

MediaItem MediaRepository::getById(const QString& id) {
    QSqlQuery q(DbManager::instance().database());
    q.prepare(QStringLiteral("SELECT %1 FROM media WHERE id = :id")
                  .arg(QString::fromLatin1(kSelectCols)));
    q.bindValue(":id", id);
    if (!q.exec() || !q.next()) return {};
    return rowToItem(q);
}

bool MediaRepository::removeById(const QString& id) {
    QSqlDatabase db = DbManager::instance().database();
    if (!db.transaction()) return false;
    for (const char* table : {"media", "favorite", "play_record"}) {
        QSqlQuery q(db);
        const QString col = (QByteArray(table) == "media") ? QStringLiteral("id")
                                                           : QStringLiteral("media_id");
        q.prepare(QStringLiteral("DELETE FROM %1 WHERE %2 = :id").arg(table, col));
        q.bindValue(":id", id);
        if (!q.exec()) { db.rollback(); return false; }
    }
    return db.commit();
}

QVector<MediaItem> MediaRepository::search(const QString& keyword) {
    QVector<MediaItem> out;
    if (keyword.trimmed().isEmpty()) return out;
    QSqlQuery q(DbManager::instance().database());
    q.prepare(QStringLiteral(
        "SELECT %1 FROM media "
        "WHERE title LIKE :kw OR artist LIKE :kw OR album LIKE :kw OR file_path LIKE :kw "
        "ORDER BY added_at DESC").arg(QString::fromLatin1(kSelectCols)));
    q.bindValue(":kw", QStringLiteral("%%%1%%").arg(keyword.trimmed()));
    if (!q.exec()) { qWarning() << q.lastError().text(); return out; }
    while (q.next()) out.push_back(rowToItem(q));
    return out;
}

/* ====================== favorite ====================== */

bool MediaRepository::toggleFavorite(const QString& id) {
    QSqlQuery q(DbManager::instance().database());
    q.prepare(QStringLiteral("SELECT 1 FROM favorite WHERE media_id = :id"));
    q.bindValue(":id", id);
    if (!q.exec()) return false;
    const bool exists = q.next();

    QSqlQuery q2(DbManager::instance().database());
    if (exists) {
        q2.prepare(QStringLiteral("DELETE FROM favorite WHERE media_id = :id"));
        q2.bindValue(":id", id);
        return q2.exec();
    } else {
        q2.prepare(QStringLiteral("INSERT INTO favorite (media_id, added_at) VALUES (:id, :t)"));
        q2.bindValue(":id", id);
        q2.bindValue(":t", QDateTime::currentSecsSinceEpoch());
        return q2.exec();
    }
}

bool MediaRepository::isFavorite(const QString& id) {
    QSqlQuery q(DbManager::instance().database());
    q.prepare(QStringLiteral("SELECT 1 FROM favorite WHERE media_id = :id"));
    q.bindValue(":id", id);
    return q.exec() && q.next();
}

QVector<MediaItem> MediaRepository::listFavorites() {
    QVector<MediaItem> out;
    QSqlQuery q(DbManager::instance().database());
    q.prepare(QStringLiteral(
        "SELECT %1 FROM media m "
        "JOIN favorite f ON f.media_id = m.id "
        "ORDER BY f.added_at DESC").arg(QString::fromLatin1(kSelectColsQualified)));
    if (!q.exec()) { qWarning() << q.lastError().text(); return out; }
    while (q.next()) out.push_back(rowToItem(q));
    return out;
}

/* ====================== play record / 断点续播 ====================== */

bool MediaRepository::recordPlay(const QString& id, qint64 positionMs) {
    QSqlQuery q(DbManager::instance().database());
    q.prepare(QStringLiteral(
        "INSERT INTO play_record (id, media_id, position_ms, played_at) "
        "VALUES (:rid, :mid, :pos, :t)"));
    q.bindValue(":rid", QUuid::createUuid().toString(QUuid::WithoutBraces));
    q.bindValue(":mid", id);
    q.bindValue(":pos", positionMs);
    q.bindValue(":t",   QDateTime::currentSecsSinceEpoch());
    if (!q.exec()) return false;
    return true;
}

qint64 MediaRepository::lastPosition(const QString& id) {
    QSqlQuery q(DbManager::instance().database());
    q.prepare(QStringLiteral(
        "SELECT position_ms FROM play_record WHERE media_id = :id "
        "ORDER BY played_at DESC, rowid DESC LIMIT 1"));   // played_at 只到秒，同一秒内按插入顺序
    q.bindValue(":id", id);
    if (!q.exec() || !q.next()) return 0;
    return q.value(0).toLongLong();
}

QVector<MediaItem> MediaRepository::listHistory(int limit) {
    QVector<MediaItem> out;
    QSqlQuery q(DbManager::instance().database());
    // 每个 media_id 只取最近一次（SQL 窗口 or 子查询）
    q.prepare(QStringLiteral(
        "SELECT %1 FROM media m "
        "JOIN (SELECT media_id, MAX(played_at) AS pt FROM play_record GROUP BY media_id) p "
        "  ON p.media_id = m.id "
        "ORDER BY p.pt DESC LIMIT :lim").arg(QString::fromLatin1(kSelectColsQualified)));
    q.bindValue(":lim", limit);
    if (!q.exec()) { qWarning() << q.lastError().text(); return out; }
    while (q.next()) out.push_back(rowToItem(q));
    return out;
}

bool MediaRepository::trimHistory(int keepLast) {
    QSqlQuery q(DbManager::instance().database());
    q.prepare(QStringLiteral(
        "DELETE FROM play_record WHERE id IN ("
        "  SELECT id FROM play_record ORDER BY played_at DESC"
        "  LIMIT -1 OFFSET :keep)"));
    q.bindValue(":keep", keepLast);
    return q.exec();
}

/* ====================== KV settings ====================== */

bool MediaRepository::setSetting(const QString& key, const QString& value) {
    QSqlQuery q(DbManager::instance().database());
    q.prepare(QStringLiteral(
        "INSERT INTO settings (k, v) VALUES (:k, :v) "
        "ON CONFLICT(k) DO UPDATE SET v = excluded.v"));
    q.bindValue(":k", key);
    q.bindValue(":v", value);
    return q.exec();
}

QString MediaRepository::getSetting(const QString& key, const QString& def) {
    QSqlQuery q(DbManager::instance().database());
    q.prepare(QStringLiteral("SELECT v FROM settings WHERE k = :k"));
    q.bindValue(":k", key);
    if (!q.exec() || !q.next()) return def;
    return q.value(0).toString();
}

bool MediaRepository::clearAll() {
    QSqlDatabase db = DbManager::instance().database();
    if (!db.transaction()) return false;
    QSqlQuery q(db);
    for (const char* t : {"media", "play_record", "favorite", "settings"}) {
        if (!q.exec(QStringLiteral("DELETE FROM %1").arg(t))) {
            db.rollback();
            return false;
        }
    }
    return db.commit();
}

} // namespace mp

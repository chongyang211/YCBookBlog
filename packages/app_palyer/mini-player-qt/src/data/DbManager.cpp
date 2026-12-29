#include "DbManager.h"

#include <QSqlQuery>
#include <QSqlError>
#include <QFileInfo>
#include <QDebug>

namespace mp {

DbManager& DbManager::instance() {
    static DbManager inst;
    return inst;
}

DbManager::DbManager() = default;

bool DbManager::init(const QString& dbFilePath) {
    if (m_opened) return true;

    m_path = dbFilePath;
    QSqlDatabase db;
    if (QSqlDatabase::contains()) {
        db = QSqlDatabase::database();
    } else {
        db = QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"));
    }
    db.setDatabaseName(dbFilePath);
    if (!db.open()) {
        qCritical() << "[DbManager] 打开数据库失败:" << db.lastError().text();
        return false;
    }

    m_opened = true;
    if (!applyPragmas())   qWarning() << "[DbManager] 应用 pragma 失败";
    if (!createTables())   qWarning() << "[DbManager] 建表失败";
    qInfo() << "[DbManager] 已打开数据库:" << dbFilePath;
    return true;
}

QSqlDatabase DbManager::database() const {
    return QSqlDatabase::database();
}

bool DbManager::isOpen() const { return m_opened && database().isOpen(); }

bool DbManager::applyPragmas() {
    QSqlQuery q(database());
    // WAL：写日志旁路——"写入时不阻塞读"（§06 的关键 pragma）
    if (!q.exec(QStringLiteral("PRAGMA journal_mode = WAL"))) return false;
    if (!q.exec(QStringLiteral("PRAGMA synchronous = NORMAL"))) return false;
    if (!q.exec(QStringLiteral("PRAGMA foreign_keys = ON"))) return false;
    return true;
}

bool DbManager::createTables() {
    const QStringList ddl = {
        // 媒体主表
        QStringLiteral(
            "CREATE TABLE IF NOT EXISTS media ("
            "  id TEXT PRIMARY KEY,"
            "  type TEXT NOT NULL,"
            "  file_path TEXT NOT NULL UNIQUE,"
            "  title TEXT,"
            "  artist TEXT,"
            "  album TEXT,"
            "  duration_ms INTEGER DEFAULT 0,"
            "  size_bytes  INTEGER DEFAULT 0,"
            "  cover_path  TEXT,"
            "  added_at INTEGER NOT NULL"
            ")"),
        QStringLiteral("CREATE INDEX IF NOT EXISTS idx_media_type ON media(type)"),
        QStringLiteral("CREATE INDEX IF NOT EXISTS idx_media_added ON media(added_at)"),

        // 播放历史（append-only，§06 Step 6.5）
        QStringLiteral(
            "CREATE TABLE IF NOT EXISTS play_record ("
            "  id TEXT PRIMARY KEY,"
            "  media_id TEXT NOT NULL,"
            "  position_ms INTEGER NOT NULL,"
            "  played_at   INTEGER NOT NULL"
            ")"),
        QStringLiteral("CREATE INDEX IF NOT EXISTS idx_play_media ON play_record(media_id)"),
        QStringLiteral("CREATE INDEX IF NOT EXISTS idx_play_time  ON play_record(played_at)"),

        // 收藏
        QStringLiteral(
            "CREATE TABLE IF NOT EXISTS favorite ("
            "  media_id TEXT PRIMARY KEY,"
            "  added_at INTEGER NOT NULL"
            ")"),

        // 全局 KV 设置
        QStringLiteral(
            "CREATE TABLE IF NOT EXISTS settings ("
            "  k TEXT PRIMARY KEY,"
            "  v TEXT NOT NULL"
            ")"),
    };

    QSqlQuery q(database());
    for (const QString& sql : ddl) {
        if (!q.exec(sql)) {
            qCritical() << "[DbManager] 建表失败:" << q.lastError().text() << "\n  SQL:" << sql;
            return false;
        }
    }
    return true;
}

} // namespace mp

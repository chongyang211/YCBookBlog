#include "MediaScanner.h"

#include <QDirIterator>
#include <QFileInfo>
#include <QCryptographicHash>
#include <QDateTime>
#include <QDebug>

namespace mp {

const QStringList& MediaScanner::audioExts() {
    static const QStringList L = { ".mp3", ".flac", ".m4a", ".aac", ".ogg", ".wav", ".opus" };
    return L;
}
const QStringList& MediaScanner::videoExts() {
    static const QStringList L = { ".mp4", ".mkv", ".mov", ".webm", ".m4v", ".avi" };
    return L;
}

QString MediaScanner::stableId(const QString& path, qint64 size, qint64 mtime) {
    const QByteArray input = (path + QString::number(size) + QString::number(mtime)).toUtf8();
    const QByteArray hash  = QCryptographicHash::hash(input, QCryptographicHash::Sha1);
    return QString::fromLatin1(hash.toHex().left(16));   // 16 字节足够唯一
}

MediaScanner::MediaScanner(QObject* parent) : QObject(parent) {}

static MediaType detectType(const QString& suffix) {
    const QString s = QStringLiteral(".") + suffix.toLower();
    if (MediaScanner::audioExts().contains(s)) return MediaType::Audio;
    if (MediaScanner::videoExts().contains(s)) return MediaType::Video;
    return MediaType::Audio;  // 不认识的扩展名已经在调用处过滤
}

MediaItem MediaScanner::itemFromFile(const QString& absolutePath) {
    MediaItem m;
    QFileInfo fi(absolutePath);
    if (!fi.exists() || !fi.isFile()) return m;

    const QString suffix = fi.suffix().toLower();
    const QString suffixDot = QStringLiteral(".") + suffix;
    if (!audioExts().contains(suffixDot) && !videoExts().contains(suffixDot)) {
        return m;
    }

    const qint64 mtime = fi.lastModified().toSecsSinceEpoch();
    m.id          = stableId(absolutePath, fi.size(), mtime);
    m.type        = detectType(suffix);
    m.filePath    = absolutePath;
    m.title       = fi.completeBaseName();
    m.artist      = QStringLiteral("Unknown");
    m.album       = QStringLiteral("Unknown");
    m.sizeBytes   = fi.size();
    m.addedAt     = QDateTime::currentSecsSinceEpoch();
    m.exists      = true;
    return m;
}

void MediaScanner::cancel() { m_cancelled.storeRelaxed(1); }

void MediaScanner::scanDirectories(const QStringList& roots) {
    m_cancelled.storeRelaxed(0);
    emit started(roots.size());

    // 组装名称过滤器（供 QDirIterator）
    QStringList namedFilters;
    namedFilters.reserve(audioExts().size() + videoExts().size());
    for (const QString& e : audioExts()) namedFilters << QStringLiteral("*%1").arg(e);
    for (const QString& e : videoExts()) namedFilters << QStringLiteral("*%1").arg(e);

    QVector<MediaItem> batch;
    batch.reserve(64);
    int totalFound = 0;
    int seen = 0;

    constexpr int kBatchSize = 32;

    for (const QString& root : roots) {
        if (!QFileInfo(root).isDir()) continue;
        QDirIterator it(root, namedFilters,
                        QDir::Files | QDir::Readable | QDir::NoDotAndDotDot,
                        QDirIterator::Subdirectories | QDirIterator::FollowSymlinks);
        while (it.hasNext()) {
            if (m_cancelled.loadRelaxed()) {
                if (!batch.isEmpty()) emit batchFound(batch);
                emit finished(totalFound);
                return;
            }
            it.next();
            const QString absPath = it.filePath();
            const MediaItem m = itemFromFile(absPath);
            if (m.isValid()) {
                batch.push_back(m);
                ++totalFound;
            }
            ++seen;
            if (batch.size() >= kBatchSize) {
                emit batchFound(batch);
                batch.clear();
                emit progress(totalFound, seen);
            }
        }
    }
    if (!batch.isEmpty()) emit batchFound(batch);
    emit progress(totalFound, seen);
    emit finished(totalFound);
}

} // namespace mp

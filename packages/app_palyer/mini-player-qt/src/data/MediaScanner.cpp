#include "MediaScanner.h"

#include <QDirIterator>
#include <QFileInfo>
#include <QCryptographicHash>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QStandardPaths>

#if MINIPLAYER_WITH_YC_COMMON
#include <yc/yc_common.hpp>
#endif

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
    applyTags(m);
    return m;
}

void MediaScanner::applyTags(MediaItem& m) {
#if MINIPLAYER_WITH_YC_COMMON
    // 标签 / 时长 / 封面由 yc_media 读取：不依赖平台后端，三端结果一致
    const QByteArray path = m.filePath.toUtf8();
    yc::MediaInfo info(std::string(path.constData(), static_cast<size_t>(path.size())), true);
    if (!info) return;

    const QString title  = QString::fromStdString(info.title()).trimmed();
    const QString artist = QString::fromStdString(info.artist()).trimmed();
    const QString album  = QString::fromStdString(info.album()).trimmed();
    if (!title.isEmpty())  m.title  = title;
    if (!artist.isEmpty()) m.artist = artist;
    if (!album.isEmpty())  m.album  = album;
    if (info.duration_ms() > 0) m.durationMs = info.duration_ms();

    const std::string cover = info.cover();
    if (cover.empty()) return;
    QString ext = QStringLiteral("jpg");
    if (info.cover_mime() == "image/png") ext = QStringLiteral("png");
    const QString dir = QStandardPaths::writableLocation(QStandardPaths::CacheLocation)
                        + QStringLiteral("/covers");
    QDir().mkpath(dir);
    const QString coverPath = dir + QLatin1Char('/') + m.id + QLatin1Char('.') + ext;
    QFile f(coverPath);
    if (f.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        f.write(cover.data(), static_cast<qint64>(cover.size()));
        m.coverPath = coverPath;
    }
#else
    Q_UNUSED(m)
#endif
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

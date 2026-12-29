#include "platform/linux/MprisAdapter.h"
#include "platform/linux/MprisAdaptors.h"

#include <QDBusConnection>
#include <QCoreApplication>
#include <QDBusError>
#include <QDBusMessage>
#include <QDBusObjectPath>
#include <QDBusMetaType>
#include <QDebug>
#include <QFileInfo>
#include <QTimer>
#include <QUrl>

namespace mp {

namespace {
constexpr const char* kPlayerIface = "org.mpris.MediaPlayer2.Player";
constexpr const char* kObjectPath  = "/org/mpris/MediaPlayer2";
const QString kServiceName = QStringLiteral("org.mpris.MediaPlayer2.MiniPlayer");
} // namespace

/* ====================== MprisAdapter ====================== */

MprisAdapter::MprisAdapter(QObject* parent)
    : SystemMediaAdapter(parent), m_serviceName(kServiceName) {
    m_root = new MprisRootAdaptor(this);
    m_playerAdaptor = new MprisPlayerAdaptor(this);
    if (!registerOnBus()) {
        qWarning() << "[MPRIS] register failed:" << QDBusConnection::sessionBus().lastError().message();
    }
}

MprisAdapter::~MprisAdapter() {
    QDBusConnection::sessionBus().unregisterObject(QLatin1String(kObjectPath));
    QDBusConnection::sessionBus().unregisterService(m_serviceName);
}

bool MprisAdapter::registerOnBus() {
    QDBusConnection bus = QDBusConnection::sessionBus();
    if (!bus.isConnected()) return false;
    // 同名服务已存在（另一个实例）时退化为带后缀的名字，避免注册失败
    QString name = m_serviceName;
    for (int i = 1; !bus.registerService(name); ++i) {
        name = m_serviceName + QStringLiteral(".instance%1").arg(i);
        if (i > 64) return false;
    }
    m_serviceName = name;
    return bus.registerObject(QLatin1String(kObjectPath), this);
}

/* ---------- 状态发布 ---------- */

void MprisAdapter::setMetadata(const MediaItem& item) {
    m_item = item;
    if (item.durationMs > 0) m_durationMs = item.durationMs;
    notifyProperties(QLatin1String(kPlayerIface), {
        { QStringLiteral("Metadata"),    metadata() },
        { QStringLiteral("CanGoNext"),   canGoNext() },
        { QStringLiteral("CanGoPrevious"), canGoPrevious() },
    });
}

void MprisAdapter::setPlaybackState(PlaybackState s) {
    m_state = s;
    notifyProperties(QLatin1String(kPlayerIface), {
        { QStringLiteral("PlaybackStatus"), playbackStatus() },
        { QStringLiteral("CanPlay"),        canPlay() },
        { QStringLiteral("CanPause"),       canPause() },
        { QStringLiteral("Rate"),           rate() },
    });
}

void MprisAdapter::setPosition(qint64 positionMs, qint64 durationMs) {
    m_positionMs = positionMs;
    if (durationMs > 0) m_durationMs = durationMs;
    // Position 属性按 MPRIS 规范不广播，调用方主动读取；这里无需发信号
}

QString MprisAdapter::playbackStatus() const {
    switch (m_state) {
        case PlaybackState::Playing:
        case PlaybackState::Loading:  return QStringLiteral("Playing");
        case PlaybackState::Paused:
        case PlaybackState::Ended:    return QStringLiteral("Paused");
        case PlaybackState::Idle:
        case PlaybackState::Error:
        default:                      return QStringLiteral("Stopped");
    }
}

QVariantMap MprisAdapter::metadata() const {
    QVariantMap md;
    if (!m_item.isValid()) return md;
    md.insert(QStringLiteral("mpris:trackid"), QVariant::fromValue(currentTrackId()));
    md.insert(QStringLiteral("mpris:length"), m_durationMs * 1000);
    md.insert(QStringLiteral("xesam:title"), m_item.title);
    if (!m_item.artist.isEmpty() && m_item.artist != QLatin1String("Unknown"))
        md.insert(QStringLiteral("xesam:artist"), QStringList{ m_item.artist });
    if (!m_item.album.isEmpty() && m_item.album != QLatin1String("Unknown"))
        md.insert(QStringLiteral("xesam:album"), m_item.album);
    if (!m_item.coverPath.isEmpty() && QFileInfo::exists(m_item.coverPath))
        md.insert(QStringLiteral("mpris:artUrl"), QUrl::fromLocalFile(m_item.coverPath).toString());
    md.insert(QStringLiteral("mpris:url"), QUrl::fromLocalFile(m_item.filePath).toString());
    return md;
}

QString MprisAdapter::loopStatus() const { return QStringLiteral("Playlist"); }
double MprisAdapter::rate() const { return 1.0; }
double MprisAdapter::volume() const { return 1.0; }

bool MprisAdapter::canGoNext() const { return m_item.isValid(); }
bool MprisAdapter::canGoPrevious() const { return m_item.isValid(); }
bool MprisAdapter::canPlay() const { return m_item.isValid(); }
bool MprisAdapter::canPause() const { return m_state == PlaybackState::Playing; }
bool MprisAdapter::canSeek() const { return m_durationMs > 0; }

qint64 MprisAdapter::positionUs() const { return m_positionMs * 1000; }

QDBusObjectPath MprisAdapter::currentTrackId() const {
    const QString id = m_item.id.isEmpty() ? QStringLiteral("none") : m_item.id;
    return QDBusObjectPath(QStringLiteral("/dev/miniplayer/track/%1").arg(id));
}

void MprisAdapter::notifyProperties(const QString& interface, const QVariantMap& changed) {
    QDBusMessage msg = QDBusMessage::createSignal(QLatin1String(kObjectPath),
                                                  QStringLiteral("org.freedesktop.DBus.Properties"),
                                                  QStringLiteral("PropertiesChanged"));
    msg << interface << QVariant::fromValue(changed) << QStringList{};   // interface, changed, invalidated
    QDBusConnection::sessionBus().send(msg);
}

/* ---------- 命令 ---------- */

void MprisAdapter::Raise() { emit raiseRequested(); }

void MprisAdapter::Quit() { QCoreApplication::quit(); }

void MprisAdapter::Play() { emit playRequested(); }
void MprisAdapter::Pause() { emit pauseRequested(); }
void MprisAdapter::Stop() { emit pauseRequested(); }

void MprisAdapter::PlayPause() {
    if (m_state == PlaybackState::Playing) emit pauseRequested();
    else                                   emit playRequested();
}

void MprisAdapter::Next() { emit nextRequested(); }
void MprisAdapter::Previous() { emit previousRequested(); }

void MprisAdapter::Seek(qint64 offsetUs) {
    if (!m_item.isValid()) return;
    const qint64 target = qBound<qint64>(0, m_positionMs + offsetUs / 1000, m_durationMs);
    emit seekRequested(target);
}

void MprisAdapter::SetPosition(const QDBusObjectPath& trackId, qint64 positionUs) {
    // trackid 不是当前曲时按规范忽略
    if (trackId.path() != currentTrackId().path()) return;
    const qint64 target = qBound<qint64>(0, positionUs / 1000, m_durationMs);
    emit seekRequested(target);
}

SystemMediaAdapter* createMprisAdapter(QObject* parent) {
    return new MprisAdapter(parent);
}

} // namespace mp

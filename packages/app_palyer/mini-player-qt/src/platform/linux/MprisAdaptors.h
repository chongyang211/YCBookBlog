// MPRIS D-Bus 适配器：把 MprisAdapter 的状态以 D-Bus 属性/方法暴露出去。
// 对应 MPRIS 规范的两个接口，由 QtDBus 在运行时生成 introspection XML。
// 两个类都只做转发，业务判断在 MprisAdapter。
#pragma once

#include <QDBusAbstractAdaptor>
#include <QDBusObjectPath>
#include <QStringList>
#include <QVariantMap>

#include "platform/linux/MprisAdapter.h"

namespace mp {

class MprisRootAdaptor : public QDBusAbstractAdaptor {
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "org.mpris.MediaPlayer2")
    Q_PROPERTY(bool CanQuit READ canQuit)
    Q_PROPERTY(bool CanRaise READ canRaise)
    Q_PROPERTY(bool HasTrackList READ hasTrackList)
    Q_PROPERTY(QString Identity READ identity)
    Q_PROPERTY(QString DesktopEntry READ desktopEntry)
    Q_PROPERTY(QStringList SupportedUriSchemes READ supportedUriSchemes)
    Q_PROPERTY(QStringList SupportedMimeTypes READ supportedMimeTypes)
public:
    explicit MprisRootAdaptor(MprisAdapter* parent)
        : QDBusAbstractAdaptor(parent), m_adapter(parent) {}

    bool canQuit() const { return true; }
    bool canRaise() const { return true; }
    bool hasTrackList() const { return true; }
    QString identity() const { return QStringLiteral("MiniPlayer"); }
    QString desktopEntry() const { return QStringLiteral("MiniPlayer"); }
    QStringList supportedUriSchemes() const { return { QStringLiteral("file") }; }
    QStringList supportedMimeTypes() const {
        return { QStringLiteral("audio/mpeg"), QStringLiteral("audio/flac"), QStringLiteral("audio/x-m4a"),
                 QStringLiteral("audio/ogg"), QStringLiteral("audio/wav"), QStringLiteral("video/mp4") };
    }

public slots:
    void Raise() { emit m_adapter->raiseRequested(); }
    void Quit() { m_adapter->Quit(); }

private:
    MprisAdapter* m_adapter;
};

class MprisPlayerAdaptor : public QDBusAbstractAdaptor {
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "org.mpris.MediaPlayer2.Player")
    Q_PROPERTY(QString PlaybackStatus READ playbackStatus)
    Q_PROPERTY(QString LoopStatus READ loopStatus)
    Q_PROPERTY(bool Shuffle READ shuffle)
    Q_PROPERTY(QVariantMap Metadata READ metadata)
    Q_PROPERTY(double Volume READ volume)
    Q_PROPERTY(qint64 Position READ position)
    Q_PROPERTY(double MinimumRate READ minimumRate)
    Q_PROPERTY(double MaximumRate READ maximumRate)
    Q_PROPERTY(double Rate READ rate)
    Q_PROPERTY(bool CanControl READ canControl)
    Q_PROPERTY(bool CanGoNext READ canGoNext)
    Q_PROPERTY(bool CanGoPrevious READ canGoPrevious)
    Q_PROPERTY(bool CanPlay READ canPlay)
    Q_PROPERTY(bool CanPause READ canPause)
    Q_PROPERTY(bool CanSeek READ canSeek)
public:
    explicit MprisPlayerAdaptor(MprisAdapter* parent)
        : QDBusAbstractAdaptor(parent), m_adapter(parent) {}

    QString playbackStatus() const { return m_adapter->playbackStatus(); }
    QString loopStatus() const { return m_adapter->loopStatus(); }
    bool shuffle() const { return false; }
    QVariantMap metadata() const { return m_adapter->metadata(); }
    double volume() const { return m_adapter->volume(); }
    qint64 position() const { return m_adapter->positionUs(); }
    double minimumRate() const { return 0.25; }
    double maximumRate() const { return 4.0; }
    double rate() const { return m_adapter->rate(); }
    bool canControl() const { return true; }
    bool canGoNext() const { return m_adapter->canGoNext(); }
    bool canGoPrevious() const { return m_adapter->canGoPrevious(); }
    bool canPlay() const { return m_adapter->canPlay(); }
    bool canPause() const { return m_adapter->canPause(); }
    bool canSeek() const { return m_adapter->canSeek(); }

public slots:
    void Play() { m_adapter->Play(); }
    void Pause() { m_adapter->Pause(); }
    void PlayPause() { m_adapter->PlayPause(); }
    void Stop() { m_adapter->Stop(); }
    void Next() { m_adapter->Next(); }
    void Previous() { m_adapter->Previous(); }
    void Seek(qint64 offsetUs) { m_adapter->Seek(offsetUs); }
    void SetPosition(const QDBusObjectPath& trackId, qint64 positionUs) {
        m_adapter->SetPosition(trackId, positionUs);
    }

private:
    MprisAdapter* m_adapter;
};

} // namespace mp

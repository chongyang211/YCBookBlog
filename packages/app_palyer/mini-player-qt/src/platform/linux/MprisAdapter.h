// MprisAdapter：Linux 系统媒体控制（MPRIS D-Bus 接口）。
// 对应书中 §09 阶段⑤ Linux 平台特化。依赖 Qt6::DBus，仅在 Linux 构建时编入主程序。
//
//   服务名  org.mpris.MediaPlayer2.MiniPlayer
//   对象路径 /org/mpris/MediaPlayer2
//     ├─ org.mpris.MediaPlayer2          （根接口：Identity / CanQuit / Raise ...）
//     └─ org.mpris.MediaPlayer2.Player   （PlaybackStatus / Metadata / Position ...）
//
// 桌面环境（GNOME / KDE）与浏览器扩展、媒体键守护进程都通过它读取状态并下发命令。
#pragma once

#include <QVariantMap>
#include "platform/SystemMediaAdapter.h"

class QDBusObjectPath;

namespace mp {

class MprisRootAdaptor;
class MprisPlayerAdaptor;

class MprisAdapter : public SystemMediaAdapter {
    Q_OBJECT
public:
    explicit MprisAdapter(QObject* parent = nullptr);
    ~MprisAdapter() override;

    void setMetadata(const MediaItem& item) override;
    void setPlaybackState(PlaybackState s) override;
    void setPosition(qint64 positionMs, qint64 durationMs) override;

    // ---- 供 Player adaptor 读取的状态（MPRIS 语义）----
    QString playbackStatus() const;
    QVariantMap metadata() const;
    QString loopStatus() const;
    double rate() const;
    double volume() const;
    bool canGoNext() const;
    bool canGoPrevious() const;
    bool canPlay() const;
    bool canPause() const;
    bool canSeek() const;
    qint64 positionUs() const;

    // ---- 供 adaptor 校验 SetPosition 的 trackid ----
    QDBusObjectPath currentTrackId() const;

    // ---- 属性变更广播（PropertiesChanged）----
    void notifyProperties(const QString& interface, const QVariantMap& changed);

signals:
    /** 桌面请求把窗口带到前台（Raise） */
    void raiseRequested();

public slots:
    // ---- org.mpris.MediaPlayer2 ----
    void Raise();
    void Quit();

    // ---- org.mpris.MediaPlayer2.Player ----
    void Play();
    void Pause();
    void PlayPause();
    void Stop();
    void Next();
    void Previous();
    void Seek(qint64 offsetUs);
    void SetPosition(const QDBusObjectPath& trackId, qint64 positionUs);

private:
    bool registerOnBus();

    MprisRootAdaptor*   m_root = nullptr;
    MprisPlayerAdaptor* m_playerAdaptor = nullptr;

    MediaItem     m_item;
    PlaybackState m_state = PlaybackState::Idle;
    qint64 m_positionMs = 0;
    qint64 m_durationMs = 0;
    QString m_serviceName;
};

SystemMediaAdapter* createMprisAdapter(QObject* parent);

} // namespace mp

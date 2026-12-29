// SystemMediaAdapter：三端系统媒体控制的统一抽象。
// 对应书中 §09 阶段⑤⭐⭐ Step 9.1。
//
// Linux  → MprisAdapter (D-Bus MPRIS)       src/platform/linux/
// macOS  → MacNowPlayingAdapter (Obj-C++)   src/platform/macos/
// Windows→ SmtcAdapter (WinRT，仅 MSVC)     src/platform/windows/ ；mingw 降级 Stub
//
// 平台实现只编进主程序（不进 miniplayer_lib），由 main.cpp 通过 setFactory() 注入；
// 未注入或当前平台无实现时走 StubAdapter，上层代码无需感知切换。
#pragma once

#include <QObject>
#include <functional>
#include "types/MediaItem.h"

namespace mp {

class SystemMediaAdapter : public QObject {
    Q_OBJECT
public:
    /** 工厂函数：返回的对象 parent 必须是传入的 parent，由 Qt 对象树管理生命周期 */
    using Factory = std::function<SystemMediaAdapter*(QObject* parent)>;

    static SystemMediaAdapter* create(QObject* parent = nullptr);
    static void setFactory(const Factory& factory);

    virtual ~SystemMediaAdapter() = default;
    virtual void setMetadata(const MediaItem& item) = 0;
    virtual void setPlaybackState(PlaybackState s) = 0;
    virtual void setPosition(qint64 positionMs, qint64 durationMs) = 0;

signals:
    void playRequested();
    void pauseRequested();
    void nextRequested();
    void previousRequested();
    void seekRequested(qint64 positionMs);
    /** 桌面环境请求把窗口带到前台（MPRIS Raise 等；不是所有平台都会触发） */
    void raiseRequested();

protected:
    explicit SystemMediaAdapter(QObject* parent = nullptr) : QObject(parent) {}
};

} // namespace mp

// MacNowPlayingAdapter：macOS 系统媒体控制（控制中心 / 锁屏 / 媒体键）。
// 实现：MPNowPlayingInfoCenter 发布元数据与播放状态，MPRemoteCommandCenter 接收系统命令。
// 对应书中 §09 阶段⑤ macOS 平台特化。实现在 .mm（Objective-C++），本头文件保持纯 C++。
#pragma once

#include "platform/SystemMediaAdapter.h"

namespace mp {

class MacNowPlayingAdapter : public SystemMediaAdapter {
    Q_OBJECT
public:
    explicit MacNowPlayingAdapter(QObject* parent = nullptr);
    ~MacNowPlayingAdapter() override;

    void setMetadata(const MediaItem& item) override;
    void setPlaybackState(PlaybackState s) override;
    void setPosition(qint64 positionMs, qint64 durationMs) override;

private:
    void publish();   // 把当前快照推给 MPNowPlayingInfoCenter

    void* m_impl = nullptr;   // ObjC 目标对象与命令句柄，定义在 .mm 中
    MediaItem     m_item;
    PlaybackState m_state = PlaybackState::Idle;
    qint64 m_positionMs = 0;
    qint64 m_durationMs = 0;
};

SystemMediaAdapter* createMacNowPlayingAdapter(QObject* parent);

} // namespace mp

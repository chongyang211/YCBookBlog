// SmtcAdapter：Windows 系统媒体控制（SMTC，System Media Transport Controls）。
// 对应书中 §09 阶段⑤ Windows 平台特化。
//
// 依赖 C++/WinRT（仅 MSVC 可编译）；mingw 构建时 createSmtcAdapter() 返回 StubAdapter。
// ⚠ 本实现未在 Windows 环境运行验证（设计文档 R3），只保证按 WinRT 接口规范编写并通过编译开关隔离。
#pragma once

#include "platform/SystemMediaAdapter.h"

namespace mp {

class SmtcAdapter : public SystemMediaAdapter {
    Q_OBJECT
public:
    // hwnd：主窗口句柄。SMTC 通过 ISystemMediaTransportControlsInterop::GetForWindow 绑定到窗口
    explicit SmtcAdapter(void* hwnd, QObject* parent = nullptr);
    ~SmtcAdapter() override;

    void setMetadata(const MediaItem& item) override;
    void setPlaybackState(PlaybackState s) override;
    void setPosition(qint64 positionMs, qint64 durationMs) override;

    // 系统按钮回调（WinRT 在后台线程触发；内部转到 Qt 主线程后发射信号）
    void onSystemButton(int button);

private:
    void publishMetadata();
    void publishTimeline();

    void* m_impl = nullptr;   // winrt::Windows::Media::SystemMediaTransportControls
    void* m_token = nullptr;  // 事件注销令牌
    MediaItem     m_item;
    PlaybackState m_state = PlaybackState::Idle;
    qint64 m_positionMs = 0;
    qint64 m_durationMs = 0;
};

/** parent 必须是一个 QWidget（取其 HWND）；无法取得 HWND 时返回 StubAdapter */
SystemMediaAdapter* createSmtcAdapter(QObject* parent);

} // namespace mp
